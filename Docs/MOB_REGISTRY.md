# Hostile Mob Registry — MinecraftDeWish

This document defines hostile creature statistics, artificial intelligence state machines, special traits, loot tables, and Patrix PBR entity textures.

All hostile stats are seeded into the shared GAS `UCharacterAttributeSet` (ADR-0023). Health, armor, attack power, stamina, and movement speed are runtime GAS attributes; the values below are the `FMobDefinition` defaults. Damage and healing are instant `UGameplayEffect`s, and armor uses the zero-toughness Minecraft mitigation formula. Non-lethal hits apply knockback and record the attacker as the mob's target, so mobs retaliate.

---

## Item drops are block proxies

There is **no item registry yet**: every pickup in the game is a block ID. Loot tables
therefore borrow the nearest block as a stand-in, which is a known design debt, not a
feature. The table below records what the code actually drops today.

| Mob | Intended drop | Actual drop (block ID) | Status |
|---|---|---|---|
| Zombie | Rotten flesh | `BlockID 1` (Dirt) | Placeholder |
| Zombie (rare) | Iron | `BlockID 7` (Iron Ore) | Placeholder |
| Skeleton | Bone, Arrow | `BlockID 1` (Dirt) | Placeholder |
| Spider | String, Spider Eye | `BlockID 17` (Leaves) | Placeholder — Spider Eye has no block at all |

---

## Natural spawning

The four classic hostile types (Zombie, Skeleton, Spider, Creeper) are
`EMobSpawnCategory::Monster`. The Weeping Angel is a separate horror predator with its own
component and is not part of this generic Monster table. Default category rules live in
`design/gdd/natural-spawning.md`:

| Knob | Default |
|---|---:|
| Global cap | 20 |
| Category cap | 20 |
| Local cap | 12 within 64 blocks |
| Attempts per 2 s cycle | 6 |
| Group size | 1 (solo distribution) |
| Despawn | 128 blocks hard; 32 blocks + 30 s idle soft |
| Light band | 0–6 |
| Weights | Zombie 40, Skeleton 25, Spider 20, Creeper 15 |

Natural spawning is deterministic from world seed, simulation tick, cycle index, and player
index. Angels and POI-specific populations are not part of this table.

---

## Mob Roster

### 1. Zombie (`EMobType::Zombie`)
The classic undead melee aggressor.
- **Health**: 20.0 HP (10 hearts)
- **Armor**: 2.0 points (GAS)
- **Attack Damage**: 3.0 HP (1.5 hearts)
- **Movement Speed**: 230.0 cm/s
- **Detection Range**: 16.0 meters (1600 cm)
- **Attack Range**: 1.5 meters (150 cm)
- **Attack Cooldown**: 1.0 second
- **Patrix PBR Textures**:
  - Base Color: `/Game/Patrix_Texture_Pack/textures/entity/zombie/zombie.zombie`
  - Normal Map: `/Game/Patrix_Texture_Pack/textures/entity/zombie/zombie_n.zombie_n`
  - Specular Map: `/Game/Patrix_Texture_Pack/textures/entity/zombie/zombie_s.zombie_s`
- **Special Behaviors**:
  - `bBurnsInSunlight = true`: under open sky during daytime, a GAS burning DOT deals 1 HP/s; the effect is removed in shade, rain, or at night.
- **Loot Table** (block proxies — see the note above):
  - `BlockID 1` (Dirt) stands in for Rotten Flesh: 1–2 items (100% chance)
  - `BlockID 7` (Iron Ore): 1 item (5% rare chance)
- **Experience Drop**: 5 XP

---

### 2. Skeleton (`EMobType::Skeleton`)
Ranged undead marksman.
- **Health**: 20.0 HP (10 hearts)
- **Armor**: 0.0 points (GAS)
- **Attack Damage**: 4.0 HP (2.0 hearts)
- **Movement Speed**: 250.0 cm/s
- **Detection Range**: 40.0 meters (4000 cm)
- **Attack Range**: 15.0 meters (1500 cm)
- **Attack Cooldown**: 2.0 seconds
- **Patrix PBR Textures**:
  - Base Color: `/Game/Patrix_Texture_Pack/textures/entity/skeleton/skeleton.skeleton`
  - Normal Map: `/Game/Patrix_Texture_Pack/textures/entity/skeleton/skeleton_n.skeleton_n`
  - Specular Map: `/Game/Patrix_Texture_Pack/textures/entity/skeleton/skeleton_s.skeleton_s`
- **Special Behaviors**:
  - `bBurnsInSunlight = true`: Ignites in daylight when exposed to sky.
- **Loot Table** (block proxies — see the note above):
  - `BlockID 1` (Dirt) stands in for Bone / Arrow: 1–2 items (100% chance)
- **Experience Drop**: 5 XP

---

### 3. Spider (`EMobType::Spider`)
Agile, low-profile arachnid with wall climbing capabilities.
- **Health**: 16.0 HP (8 hearts)
- **Armor**: 0.0 points (GAS)
- **Attack Damage**: 2.0 HP (1.0 heart)
- **Movement Speed**: 300.0 cm/s (Fast)
- **Detection Range**: 16.0 meters (1600 cm)
- **Attack Range**: 2.0 meters (200 cm)
- **Attack Cooldown**: 0.8 seconds
- **Capsule Dimensions**: Half-Height 50 cm, Radius 60 cm (wide and low)
- **Patrix PBR Textures**:
  - Base Color: `/Game/Patrix_Texture_Pack/textures/entity/spider/spider.spider`
  - Normal Map: `/Game/Patrix_Texture_Pack/textures/entity/spider/spider_n.spider_n`
  - Specular Map: `/Game/Patrix_Texture_Pack/textures/entity/spider/spider_s.spider_s`
- **Special Behaviors**:
  - `bCanClimbWalls = true`: When forward motion is blocked by a voxel wall, immediately adds vertical climbing velocity ($0.7 \times \text{MoveSpeed} = 210$ cm/s) to scale over blocks and pursue the player.
  - `bBurnsInSunlight = false`: Does not burn during daytime.
  - **Poison bite**: melee hits apply a 4 s GAS poison (1 damage/s) that cannot reduce the player below 1 HP.
- **Loot Table** (block proxies — see the note above):
  - `BlockID 17` (Leaves) stands in for String / Web: 1–2 items (100% chance)
  - Spider Eye: intended, but no block or item ID exists yet
- **Experience Drop**: 5 XP

---

### 4. Weeping Angel (`EMobType::WeepingAngel`)

The primary predator. Its rules live in `UWeepingAngelComponent`, attached to
`BP_WeepingAngel`; it does not use the generic mob goal scheduler.

- **Health**: invulnerable until the Source dies (`bInvulnerable`); no loot, no XP.
- **Armor**: 20.0 points (GAS; invulnerability still takes precedence).
- **Movement**: `CanMove = IsDark AND NOT IsObserved`. The GDD's `OR IsNight` formula is
  superseded by its prose and acceptance criteria: a lit room at night still freezes the Angel.
- **Observation**: player FOV 110° total, 25-block range, head/torso line of sight, 0.15 s latch.
- **Contact**: instant kill at 1.5 blocks.
- **Breach**: one adjacent non-bedrock block per 5 s while blocked and unobserved.
- **Hearing**: `OnNoiseEmitted`, `EffectiveNoiseRadius = Loudness - 4 × solid blocks`.
- **Poses**: static pose meshes swap between Idle / Stalk / Attack.
- **Asset**: `Content/Blueprints/Mobs/BP_WeepingAngel.uasset`.
- **Camera observation**: `SetExternallyObserved` is the future powered-camera/operator hook.

---

### 5. Creeper (`EMobType::Creeper`)
Silent ambush stalker that self-detonates near players.
- **Health**: 20.0 HP (10 hearts)
- **Armor**: 0.0 points (GAS)
- **Attack Damage**: Up to 43.0 HP (lethal at ground zero)
- **Movement Speed**: 250.0 cm/s
- **Detection Range**: 16.0 meters (1600 cm)
- **Attack Range**: 3.0 meters (300 cm)
- **Fuse Duration**: 1.5 seconds (`ExplosionFuseTimer`)
- **Patrix PBR Textures**:
  - Base Color: `/Game/Patrix_Texture_Pack/textures/entity/creeper/creeper.creeper`
  - Normal Map: `/Game/Patrix_Texture_Pack/textures/entity/creeper/creeper_n.creeper_n`
  - Specular Map: `/Game/Patrix_Texture_Pack/textures/entity/creeper/creeper_s.creeper_s`
- **Special Behaviors**:
  - `bExplodes = true`: Within 3.0 meters of player, enters `Explode` state and begins hissing fuse.
  - If player flees beyond 6.0 meters, the fuse cancels and the Creeper returns to `Chase`.
  - When fuse expires:
    - Applies heavy radial damage to player ($43.0 \times \text{DamageScale}$).
    - Breaks all voxel blocks in a 3-block radius sphere ($D_x^2 + D_y^2 + D_z^2 \le 9$).
    - Self-destructs and drops 5 XP (no item loot drops).
- **Experience Drop**: 5 XP

---

## AI State Machine Flowchart

```
                 ┌──────────────┐
                 │     Idle     │
                 └──────┬───────┘
                        │
             ┌──────────┴──────────┐
             ▼                     ▼
      ┌─────────────┐       ┌─────────────┐
      │   Wander    │       │    Chase    │◄─────┐
      └──────┬──────┘       └──────┬──────┘      │
             │                     │             │
             └──────────┬──────────┘             │ (Target backs away)
                        │                        │
             ┌──────────┴──────────┐             │
             ▼                     ▼             │
      ┌─────────────┐       ┌─────────────┐      │
      │   Attack    │       │   Explode   ├──────┘
      │  (Melee)    │       │  (Creeper)  │
      └─────────────┘       └──────┬──────┘
                                   │
                                   ▼
                            (Detonation Crater)
```

---

## C++ Texture Helper API

Query mob PBR paths dynamically via Blueprint or C++:

```cpp
FString BaseColor, Normal, Specular;
AMobCharacter::GetMobTexturePaths(EMobType::Zombie, BaseColor, Normal, Specular);
```
