# Game Design Document — MinecraftDeWish

> **⚠ OBSOLETE — DO NOT USE AS DESIGN REFERENCE (audit 2026-11-09).**
> This document describes the v0.1 **sandbox-only** build. It predates biomes, the
> atmosphere pass, physical block debris, block rotation and, most importantly, the
> game's actual premise: a **post-apocalyptic Minecraft-like horror survival** game
> built around the Weeping Angels.
>
> It also does not match the code in several places (controls, collision classes,
> item drops). See the audit in `production/audits/2026-11-09-docs-audit.md`.
>
> The replacement lives in `design/gdd/game-concept.md` and `design/gdd/<system>.md`.
> Until that exists, treat this file as a **historical mechanics inventory**, not as
> the game's design.

---

## 1. Core Philosophy & Player Loop

**MinecraftDeWish** recreates the classic Minecraft sandbox survival experience with an enhanced equipment model (Baubles system), full PBR graphics (Patrix texture pack), and modular Unreal Engine 5 C++ architecture.

```
       ┌───────────────────────────────┐
       │   Explore & Generate World    │
       └──────────────┬────────────────┘
                      │
                      ▼
       ┌───────────────────────────────┐
       │  Mine Resources & Gather XP   │
       └──────────────┬────────────────┘
                      │
                      ▼
       ┌───────────────────────────────┐
       │ Craft Tools & Smelt Ores      │
       └──────────────┬────────────────┘
                      │
                      ▼
       ┌───────────────────────────────┐
       │ Equip Baubles & Upgrade Tiers │
       └──────────────┬────────────────┘
                      │
                      ▼
       ┌───────────────────────────────┐
       │ Survive Night & Hostile Mobs  │
       └──────────────┬────────────────┘
                      │
                      └───────► (Loop)
```

---

## 2. World & Environment Systems

### 2.1 Coordinate Conventions & Voxel Scaling
- **Voxel Size**: 100 Unreal Units (UU) = 1.0 meter = 1 block.
- **Chunk Dimensions**: 16 × 16 × 64 blocks ($1600 \times 1600 \times 6400$ UU).
- **Chunk Indexing**: 2D grid coordinates $(ChunkX, ChunkY)$, with $Z$ ranging from $0$ (bedrock floor) to $63$ (sky).

### 2.2 Day / Night Cycle
- **Cycle Duration**: 20 minutes real-time (1200 seconds).
  - **Day (0.00 – 0.50)**: 10 minutes. Sun angle traverses from eastern horizon ($0^\circ$) to zenith ($90^\circ$) to western horizon ($180^\circ$). Hostile mobs exposed to sunlight burn.
  - **Night (0.50 – 1.00)**: 10 minutes. Moonlight conditions; hostile mobs spawn in unlit areas.
- **Directional Light Coupling**: `UDayNightCycleSystem` smoothly rotates the sun actor Pitch based on `TimeOfDay`.

---

## 3. Block Interaction & Mining Mechanics

### 3.1 Dual Collision Mesh
- **Solid Blocks**: Spawn on section 0 with `ECollisionEnabled::QueryAndPhysics`.
- **Non-Solid Blocks**: Spawn on section 1 with `ECollisionEnabled::QueryOnly`, setting `ECC_Pawn` to `ECR_Overlap` and `ECC_WorldStatic` to `ECR_Block`. Players walk through torches without getting snagged, yet line traces hit them accurately.

### 3.2 Block Breaking Formula
$$\text{BreakTime} = \frac{\text{Block Durability}}{\text{Effective Mining Force}}$$

Where $\text{Effective Mining Force}$ is calculated automatically:
- Hands (no tool equipped in Baubles): $1.0\times$ base speed. A 0.5 durability block (Dirt) breaks in exactly **0.5 seconds**.
- Matching Tool equipped in Baubles: Multiplier based on tier (Wood: $2\times$, Stone: $4\times$, Iron: $6\times$, Diamond: $10\times$, Obsidian: $15\times$).
- Wrong Tool: Defaults to Hand speed ($1.0\times$) and does not consume durability.

---

## 4. The Baubles Equipment System

### 4.1 Concept
Tools are kept out of hotbars and housed in dedicated equipment slots:
1. **Pickaxe Slot**: Automatically utilized when mining stone, ores, and masonry.
2. **Shovel Slot**: Automatically utilized when mining dirt, grass, sand, and gravel.
3. **Axe Slot**: Automatically utilized when chopping logs, planks, crafting tables, and wood fences.
4. **Hoe Slot**: Dedicated for agricultural soil tilling.
5. **Sword Slot**: Automatically applied to weapon melee damage.

### 4.2 Auto-Tool Selection
Pointing at a stone block automatically engages the equipped Pickaxe; swinging at dirt seamlessly activates the Shovel.

### 4.3 UI Toggle
Pressing **B** (`IA_Baubles`) opens and closes the dedicated Baubles equipment panel, broadcasting `OnBaublesToggled`.

---

## 5. Crafting & Smelting Interaction

### 5.1 Proximity Interaction
Right-clicking a block within 4 blocks ($400$ UU) initiates interactive subsystems:
- **Crafting Table (Block ID 15)**: Fires `OnCraftingTableOpened` delegate to display the crafting interface.
- **Furnace (Block ID 16)**: Fires `OnFurnaceOpened` delegate to display the smelting interface.

### 5.2 Smelting Burn Rates & Fuel Efficiency
- **Coal / Charcoal**: 80 seconds burn time (8 items smelted per unit).
- **Wood Log**: 15 seconds burn time (1.5 items smelted).
- **Wood Planks**: 10 seconds burn time (1 item smelted).

---

## 6. Combat, Mobs & Player Vitals

### 6.1 Player Health & Regeneration
- **Max Health**: 20.0 HP.
- **Stats model**: GAS `UCharacterAttributeSet` shared with enemies — Health, MaxHealth, Stamina,
  MaxStamina, Armor, AttackPower, MoveSpeed (ADR-0023). Damage and healing are instant
  `UGameplayEffect`s; cached `CurrentHealth`/`CurrentStamina` values are UI mirrors only.
- **Stamina**: 100.0 max, restored at 10.0/s while below maximum.
- **Armor**: 0–20 points, using the zero-toughness Minecraft mitigation formula
  `damage × (1 − min(20, max(armor / 5, armor − damage / 2)) / 25)`.
- **Natural Regen**: 0.25 HP/s (1 HP every 4s) when health is below maximum and alive.
- **Melee**: left click traces up to 3 blocks, hits the first mob in the crosshair with a 0.35 s
  cooldown, applies sword damage (3 unarmed), knocks it back, and makes it retaliate.
- **Damage over time**: burning ticks 1 damage/s and can kill; poison ticks 1 damage/s for 4 s and
  stops at 1 HP. Sunlight burns `bBurnsInSunlight` mobs while they are exposed; spiders poison on
  melee hits.
- **Death**: movement stops, `OnPlayerDied` fires, and the player respawns above the terrain at the
  death column after 3 s with full health/stamina and no active DOTs (XP loss still applies).

### 6.2 Hostile Mob Roster
1. **Rock Elemental**: Slow, heavily armored boulder construct (40 HP, armour 4); melee bruiser, does not burn in daylight, drops Cobblestone / Iron Ore.
2. **Eye Elemental**: Floating eye with eight asynchronously orbiting stones; keeps its distance and fires a telegraphed magenta laser (3 damage every 0.3 s), does not burn, drops Cobblestone / Emerald Ore.
3. **Spider**: Fast low-profile stalker that **climbs vertical walls** to chase the player over 1-block and multi-block obstacles; its bite poisons.
4. **Creeper**: Silent approach; within 3 blocks, activates a 1.5s fuse timer (cancels if player backs away). On detonation, deals high radial damage and carves a 3-block spherical crater into the voxel world.
5. **Weeping Angel**: Invulnerable statue that freezes when observed and moves in darkness when unseen; contact is instant death and it can breach one block every 5 seconds. See `design/gdd/angels.md` and ADR-0021.

The Rock and Eye Elementals replaced the Zombie and Skeleton in the natural-spawn ecology on 2026-12-09; their GDDs are `design/gdd/mob-rock-elemental.md` and `design/gdd/mob-eye-elemental.md`.

All hostile mobs use the shared GAS `UCharacterAttributeSet`, take knockback, retaliate when hit, and wander solo around the player (ADR-0023).

### 6.3 Physical XP Orbs
- Upon mob defeat, physical `AXPOrbPickup` polyhedral green orbs bounce into the world.
- When within 3.5m of the player, they fly towards the player via magnet attraction.
- Touching the player grants XP, advancing levels according to $XP = 7 + (Level \times 3)$.

---

## 7. Inventory, QuickSlots & Item Drop Mechanics

### 7.1 Dynamic QuickSlot Opacity
- Slots in `WB_QuickSlots` dynamically reflect item presence:
  - If slot contains an item: `Opacity = 1.0` and `Visibility = Visible`.
  - If slot is empty: `Opacity = 0.0` and `Visibility = Hidden`.

### 7.2 Contextual Drop Action (`IA_DropItem`)
- **Gameplay Mode**: Pressing `IA_DropItem` (mapped to `Q`) drops exactly 1 item from the currently selected quickslot.
- **Inventory/Container Mode**: When an inventory panel is open (mouse cursor visible, Baubles open, or chest/crate open), pressing `IA_DropItem` drops 1 item from the mouse-hovered slot.
- **3D Physics Launch**: The dropped item (`ABlockItemPickup`) is physically launched with forward velocity ($380\text{ cm/s}$) and upward arc ($170\text{ cm/s}$), landing smoothly **2.5 blocks** (250 cm) in front of the player.
- **Pickup Cooldown**: Dropped items carry a 1.2-second pickup cooldown so the player does not instantly re-absorb them.

---

## 8. Visuals & Patrix PBR Graphics (32×32)

- **Voxel Terrain Shading (`M_Global`)**:
  - `Textures_Array`: High-resolution 32×32 Base Color.
  - `Normals_Array`: 32×32 Tangent-Space Normal mapping for surface depth and lighting cracks.
  - `Specular_Array`: 32×32 LabPBR Specular mapping for Roughness, Metallic, and Emissive glow.
- **High-Res Icons**: Tool and block icons resolved directly from the Patrix texture pack.
