# Hostile Mob Registry — MinecraftDeWish

This document defines hostile creature statistics, artificial intelligence state machines, special traits, loot tables, and visual asset conventions. The Rock and Eye Elementals use PBR static meshes from `/Game/Characters/Mobs/Elementals`; the remaining mobs use the Patrix PBR entity textures.

All hostile stats are seeded into the shared GAS `UCharacterAttributeSet` (ADR-0023). Health, armor, attack power, stamina, and movement speed are runtime GAS attributes; the values below are the `FMobDefinition` defaults. Damage and healing are instant `UGameplayEffect`s, and armor uses the zero-toughness Minecraft mitigation formula. Non-lethal hits apply knockback and record the attacker as the mob's target, so mobs retaliate.

---

## Item drops are block proxies

There is **no item registry yet**: every pickup in the game is a block ID. Loot tables
therefore borrow the nearest block as a stand-in, which is a known design debt, not a
feature. The table below records what the code actually drops today.

| Mob | Intended drop | Actual drop (block ID) | Status |
|---|---|---|---|
| Rock Elemental | Cobblestone shards | `BlockID 3` (Cobblestone) | Placeholder |
| Rock Elemental (rare) | Iron core | `BlockID 7` (Iron Ore) | Placeholder |
| Eye Elemental | Stone shell | `BlockID 3` (Cobblestone) | Placeholder |
| Eye Elemental (rare) | Eye crystal | `BlockID 13` (Emerald Ore) | Placeholder |
| Spider | String, Spider Eye | `BlockID 17` (Leaves) | Placeholder — Spider Eye has no block at all |

---

## Natural spawning

The four classic hostile slots are now filled by two Elemental constructs and the
Spider/Creeper. `RockElemental` replaces the Zombie and `EyeElemental` replaces the
Skeleton; both use static meshes instead of the Patrix skeletal-mesh pipeline. The Weeping
Angel is a separate horror predator with its own component and is not part of this generic
Monster table. Default category rules live in `design/gdd/natural-spawning.md`:

| Knob | Default |
|---|---:|
| Global cap | 20 |
| Category cap | 20 |
| Local cap | 12 within 64 blocks |
| Attempts per 2 s cycle | 6 |
| Group size | 1 (solo distribution) |
| Despawn | 128 blocks hard; 32 blocks + 30 s idle soft |
| Light band | 0–6 |
| Weights | Rock Elemental 40, Eye Elemental 25, Spider 20, Creeper 15 |

Natural spawning is deterministic from world seed, simulation tick, cycle index, and player
index. Angels and POI-specific populations are not part of this table.

---

## Mob Roster

### 1. Rock Elemental (`EMobType::RockElemental`)
Heavy boulder construct, replacement for the Zombie. Slow but armored; it closes distance
and delivers crushing contact hits.

- **C++ class**: `ARockElementalCharacter` (`Source/MinecraftDeWish/Public/RockElementalCharacter.h`)
- **Visual**: `/Game/Characters/Mobs/Elementals/SM_RockElemental` — 30k tris, 4 LODs,
  box collision on the asset; runtime collision is the character capsule.
- **Health**: 40.0 HP (20 hearts)
- **Armor**: 4.0 points (GAS)
- **Attack Damage**: 5.0 HP (2.5 hearts)
- **Movement Speed**: 110.0 cm/s
- **Detection Range**: 16.0 meters (1600 cm)
- **Attack Range**: 1.9 meters (190 cm)
- **Attack Cooldown**: 2.0 seconds
- **Capsule**: Half-Height 100 cm, Radius 55 cm (set by `InitializeMob`)
- **Special Behaviors**:
  - `bBurnsInSunlight = false`: elemental stone does not ignite in daylight.
  - `bUseCustomBehavior = false`: uses the generic goal scheduler for wander, chase and
    contact attacks; no per-frame tick.
  - The inherited skeletal mesh stays hidden; the boulder is a static mesh component aligned
    to the capsule bottom (`RockMesh`).
- **Loot Table** (block proxies — see the note above):
  - `BlockID 3` (Cobblestone): 2–4 items (100% chance)
  - `BlockID 7` (Iron Ore): 1 item (15% rare chance)
- **Experience Drop**: 8 XP

---

### 2. Eye Elemental (`EMobType::EyeElemental`)
Floating eyeball surrounded by eight independently orbiting stone clusters. Replacement for
the Skeleton: a long-range artillery caster instead of an arrow shooter.

- **C++ class**: `AEyeElementalCharacter` (`Source/MinecraftDeWish/Public/EyeElementalCharacter.h`)
- **Visuals**: `/Game/Characters/Mobs/Elementals/SM_EyeElemental` (body + eye, 30k tris,
  4 LODs) plus eight `SM_EyeElemental_Stone_A..H` clusters (2 LODs each).
- **Health**: 30.0 HP (15 hearts)
- **Armor**: 2.0 points (GAS)
- **Laser Damage**: 3.0 HP per damage tick, one tick every 0.3 s
- **Movement Speed**: 140.0 cm/s flying drift
- **Detection Range**: 32.0 meters (3200 cm)
- **Laser Range**: 24.0 meters (2400 cm)
- **Attack Cooldown**: 2.6 s recovery after a beam
- **Hover**: body floats 55 cm above the capsule bottom; eye center is 95 cm above the body
  origin; the whole visual root bobs ±6 cm at 0.42 Hz with a slow lateral sway.
- **Stone orbit** (`FEyeStoneOrbitSettings`, one entry per stone):
  - Yaw speeds between −23 and +21 °/s, alternating directions.
  - Vertical bands from −8 to +8 cm and independent bob (4.0–7.0 cm, 0.32–0.74 Hz).
  - Independent tilt wobble (3.0–6.3°, 0.22–0.47 Hz) and phase offsets.
  - Pivots sit at the eye center; stone meshes are offset by the authored 95 cm eye height so
    rotating a pivot orbits the cluster around the eyeball.
- **Laser attack** (server-authoritative):
  1. **Charge** — 1.15 s telegraph; the eye light ramps from 4,500 to 70,000 intensity and
     the body pulses.
  2. **Fire** — 1.35 s beam; a line trace from the eye socket to the player's chest stops the
     beam on the first blocker and applies 3.0 damage every 0.3 s while the target stays
     visible (about 15 damage for a full beam).
  3. **Recovery** — 2.6 s cooldown; losing line of sight during the charge cancels the shot
     and costs a shorter 1.2 s recovery.
- **Beam visuals** (`AEyeElementalBeam`):
  - White-hot core cylinder + magenta translucent plasma sheath
    (`M_EyeLaser_Core`, `M_EyeLaser_Glow`).
  - Muzzle and impact flare spheres, 9,000 / 45,000 intensity pink point lights, and an
    `NS_LightningStatic` impact crackle.
  - Charge/muzzle plasma: the full Fab **RocketThrusterExhaustFX**
    `NS_RocketExhaust_Violet` system, active for the last 55% of the charge and the first
    0.3 s of the shot. It is heavy (~2,300 particles/s plus its light renderer), so it is
    time-boxed. A lightweight `NS_EyeLaserPlasma` variant (NE_EnergyCore, 30 particles/s) is
    kept in `Content/Characters/Mobs/Elementals/VFX` as a fallback.
- **Special Behaviors**:
  - `bBurnsInSunlight = false`, `bUseCustomBehavior = true`, `bIsRanged = true`.
  - Keeps 7–15 m from the player, slowly strafing; drifts toward a target beyond 15 m.
  - The beam actor is cosmetic; damage is owned by the elemental so the visuals cannot
    become an authority hole.
- **Loot Table** (block proxies — see the note above):
  - `BlockID 3` (Cobblestone): 1–2 items (100% chance)
  - `BlockID 13` (Emerald Ore): 1 item (40% chance, stands in for the eye crystal)
- **Experience Drop**: 12 XP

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

The flow below applies to the generic scheduler used by the Rock Elemental, Spider and
Creeper. The Eye Elemental bypasses it (`bUseCustomBehavior = true`) and runs its own
hover / orbit / charge / fire / recovery state machine in `AEyeElementalCharacter`.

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

Query the Patrix skeletal-mob PBR paths dynamically via Blueprint or C++. Elementals are
static-mesh mobs: the helper returns empty strings for them and their materials live on the
static mesh assets.

```cpp
FString BaseColor, Normal, Specular;
AMobCharacter::GetMobTexturePaths(EMobType::Spider, BaseColor, Normal, Specular);
```
