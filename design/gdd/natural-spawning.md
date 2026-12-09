# Natural Spawning

Status: **Implemented v1**  
Owner: game-designer / gameplay-programmer  
Reference: `Docs/MINECRAFT_REFERENCE_MAP.md` §12, `minecraft_src/net/minecraft/world/level/NaturalSpawner.java`

## Overview

Natural spawning maintains the hostile population around the player without scripted encounters.
Every two seconds the spawner evaluates one active category, selects a small group, chooses a
loaded surface column, and spawns weighted mob types within global, category, and local caps.
The system never uses predicted terrain, global `FMath::Rand`, or an unbounded actor search.

## Player Fantasy

The world should feel inhabited and dangerous beyond the current room. Returning to an unlit
forest at night should feel like the dark has been filling the space while the player was away,
without obvious spawn bursts, conga lines, or mobs appearing inside walls.

## Detailed Rules

### Categories and caps

- Every mob definition belongs to an `EMobSpawnCategory`.
- The current hostile ecology uses `Monster` only.
- A spawn is allowed only if all three caps pass:
  1. total tracked mobs `< MaxMobCap`;
  2. category tracked mobs `< Category.MaxMobs`;
  3. category mobs within the player local radius `< Category.LocalCap`.
- Caps count living tracked mobs only. Dead or destroyed actors are removed first.

### Spawn cycle

- Cadence: every `SpawnInterval` seconds (default 2 s).
- Attempts per cycle: `round(Category.SpawnAttemptsPerCycle × WeatherSpawnMultiplier)`, clamped
  to `[0, 32]`.
- Each attempt validates an independent column in the distance band and selects one mob type.
- `bSoloSpawnDistribution` (default on) forces group size `[1, 1]` and a fresh random
  angle/distance for each spawn, so mobs appear solo all around the player instead of in packs.
- If groups are explicitly re-enabled, extra members use independent validated columns when solo
  distribution is on, or a jittered column within 4 blocks of the anchor when it is off.
- If a member position fails, that member is skipped; the rest of the group continues.

### Deterministic random stream

- One `FRandomStream` is initialized per spawn cycle.
- Seed inputs: world seed, authoritative simulation tick, cycle index, player index.
- The stream drives angle, distance, group size, mob type, yaw, and group jitter.
- No natural-spawn decision uses `FMath::Rand`, `FMath::FRand`, or `FRandomStream` global state.

### Placement rules

A candidate column is accepted only when:

1. the voxel column is streamed and readable through `GetVoxelAt`;
2. the floor block is spawnable (`IsSpawnableFloorBlock`);
3. two air blocks exist above the floor;
4. calculated light is within `[Category.MinLightLevel, Category.MaxLightLevel]` (default 0–6);
5. horizontal distance from the player is within `[MinSpawnDistance, MaxSpawnDistance]`;
6. the local cap still has room;
7. the scanned height is within 24 blocks of the generated terrain height (rejects columns that
   scan down to bedrock);
8. a real `ECC_WorldStatic` floor trace exists at the surface (rejects chunks whose procedural
   collision is not built yet);
9. the chunk has both `EntityTicking` and `CollisionActive` domains.

Non-spawnable floors: air, leaves, torch, glass, fence, fence door, door, bedrock, water.

### Type selection

- Category `TypeWeights` is a weighted table. Zero or negative weights are ignored.
- A category with no positive weight falls back to the Rock Elemental.
- The selected type is resolved through `MobClasses`/`DT_Mobs`; missing classes fall back to the
  base `AMobCharacter` initialized with the selected type.

### Despawn

- Mobs beyond `DespawnDistance` (default 128 blocks) are destroyed immediately.
- Natural mobs farther than `SoftDespawnDistance` (default 32 blocks) with no target accumulate
  `NoActionTime`; after `SoftDespawnTime` (default 30 s) plus `EntityId % 20` seconds of
  deterministic jitter, they despawn without loot or XP.
- `bPersistent` POI/boss/Angel mobs never soft-despawn; the flag is stored in the entity record.
- Dead mobs are removed from tracking before caps are evaluated.

## Formulas

```text
Attempts = clamp(round(SpawnAttemptsPerCycle * WeatherSpawnMultiplier), 0, 32)

GroupSize = RandUniform(GroupSizeMin, GroupSizeMax)  // default [1, 1]

Seed = Hash(WorldSeed, SimulationTick, CycleIndex, PlayerIndex)

LocalRadiusUU = LocalCapRadiusBlocks * BlockScale
LocalCount = count(CategoryMobs where Dist2D(Mob, Player) <= LocalRadiusUU)

CanSpawn = TotalMobs < MaxMobCap
        AND CategoryMobs < Category.MaxMobs
        AND LocalCount < Category.LocalCap
```

Light is the existing 0–15 approximation: sky exposure plus daylight/moonlight, raised to 14 by
a torch within `TorchLightRadius`.

## Edge Cases

- **Unloaded column:** rejected; spawning never falls back to predicted height.
- **Chunk unloads mid-cycle:** `GetVoxelAt` fails, so that candidate is skipped.
- **No positive weights:** Rock Elemental fallback prevents a silent no-spawn category.
- **Missing Blueprint class:** base mob spawns with the selected type definition.
- **Weather multiplier zero:** zero attempts; the cycle index and seed still advance.
- **Cap reached inside a group:** the remaining group members are skipped.
- **Player dead/unpossessed:** no player pawn means no spawn cycle.
- **Local cap already full but global room:** no spawn near that player.
- **Candidate inside a cave:** rejected by the ±24-block predicted-height check; the generic
  spawner targets the generated surface, not cave floors.
- **Collision not ready:** rejected; the spawner waits for a real `ECC_WorldStatic` hit.
- **Mob falls below the surface:** removed when it is more than 20 blocks below the predicted
  terrain height.

## Dependencies

- `AWorldGenerator`: seed, block scale, chunk height, voxel reads, `DT_Mobs` ownership.
- `UDayNightCycleSystem`: day/night state and weather spawn multiplier for light and attempts.
- `AMobCharacter` / `FMobDefinition`: category, stats, initialization.
- `UWorldSimulationSubsystem`: authoritative tick for deterministic seeding.
- `Docs/MOB_REGISTRY.md`: mob types and placeholder drops.

## Tuning Knobs

| Knob | Default | Range / notes |
| --- | ---: | --- |
| `MaxMobCap` | 20 | Global tracked mob cap |
| `SpawnInterval` | 2.0 s | Cadence |
| `MinSpawnDistance` | 24 blocks | Prevents visible pop-in |
| `MaxSpawnDistance` | 128 blocks | Must stay inside streamed range |
| `DespawnDistance` | 128 blocks | Hard removal |
| `SoftDespawnDistance` | 32 blocks | Natural soft-despawn radius |
| `SoftDespawnTime` | 30 s | Idle time before soft despawn |
| `TorchLightRadius` | 5 blocks | Torch safety radius |
| `Category.MaxMobs` | 20 | Monster category cap |
| `Category.LocalCap` | 12 | Per-player local cap |
| `Category.LocalCapRadiusBlocks` | 64 | Local cap area |
| `Category.SpawnAttemptsPerCycle` | 6 | Before weather multiplier |
| `Category.GroupSizeMin/Max` | 1 / 1 | Solo distribution |
| `Category.Min/MaxLightLevel` | 0 / 6 | Darkness band |
| `TypeWeights` | 40/25/20/15 | Rock Elemental / Eye Elemental / Spider / Creeper |

## Divergences From Minecraft

- No biome spawn tables, structure overrides, or persistent/name-tag exceptions yet.
- No soft-despawn timer or mob-age rule yet; only the hard distance applies.
- No local cap per multiple players yet; player index is fixed to 0.
- Angels and horror POI populations are governed by their own GDD and never enter this generic
  Monster table.
- Light and surface validation still use the project’s voxel scans rather than a cached light
  field and heightmap.

## Acceptance Criteria

1. Same world seed, tick, cycle, and player index reproduce the same spawn sequence.
2. No spawn occurs in an unloaded column or on a non-spawnable floor.
3. Global, category, and local caps each block further spawning at their boundary.
4. Group size is always within configured bounds.
5. Weather multiplier changes attempt count without changing cap accounting.
6. A missing mob class falls back to a valid initialized mob, not a null actor.
7. Despawn removes mobs beyond the hard distance before cap evaluation.
8. `MinecraftDeWish.Mob.SpawnConditions` covers defaults, floor classification, caps, weighted
   selection, group bounds, and seed determinism.
9. With `bSoloSpawnDistribution` on, each spawn is a single mob at its own angle/distance; no two
   spawns share an anchor.
10. A natural mob left idle beyond 32 blocks despawns after at least 30 s; a persistent mob does
    not despawn and survives record reload.
11. `MinecraftDeWish.Mobs.SoftDespawn` covers the nearby, idle, persistent, jitter, and boundary
    cases.
