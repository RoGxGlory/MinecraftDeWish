# ADR-0025: Mob persistence and Minecraft-style soft despawn

## Status
Accepted

## Date
2026-12-08

## References
- `minecraft_src/net/minecraft/world/entity/Mob.java` (`checkDespawn`, `removeWhenFarAway`,
  `noActionTime`)
- `minecraft_src/net/minecraft/world/entity/MobCategory.java` (`noDespawnDistance = 32`,
  monster `despawnDistance = 128`)
- `Source/MinecraftDeWish/Public/MobCharacter.h`
- `Source/MinecraftDeWish/Private/MobCharacter.cpp`
- `Source/MinecraftDeWish/Private/World/EntityRecordSubsystem.cpp`
- ADR-0022 (entity records and activation)

## Context

Entity records v1 kept every mob alive forever once spawned; only the spawner's hard distance
removed far actors. Minecraft separates three ideas: immediate despawn beyond the category
distance, soft despawn after a long idle period outside the no-despawn radius, and persistence for
named/POI entities. Without the soft rule, the world accumulates a static zoo of distant mobs and
the population cap fills with entities the player will never meet.

The project also needs a durable persistence flag for POI bosses, nests, and the Weeping Angel,
which must survive chunk unload and save/load even when far from the player.

## Decision

1. **Every mob has `bPersistent`.** `FMobDefinition::bPersistent` seeds it; the Weeping Angel sets
   it true. POIs and named entities can set it through their definition or Blueprint.
2. **Natural mobs soft-despawn.** A mob with `bPersistent == false`, more than
   `SoftDespawnDistance` (3200 cm = 32 blocks) from the player, with no target, accumulates
   `NoActionTime`. Once it exceeds `SoftDespawnTime` (30 s) plus a deterministic per-entity jitter
   of `EntityId % 20` seconds, it is removed with **no loot and no XP**.
3. **Proximity and targets reset the timer.** Within 32 blocks, or with a target in
   `FMobMemoryBank`, `NoActionTime` resets to zero. This matches Minecraft's `noActionTime` reset
   inside `noDespawnDistance`.
4. **The hard despawn stays.** The spawner still removes mobs beyond its 128-block `DespawnDistance`;
   the soft rule is the gradual, AI-aware layer between 32 and 128 blocks.
5. **Records preserve the policy.** `FEntityRecord::bPersistent` is captured from the actor and
   restored on activation, so a persistent POI mob cannot become a natural despawn after a chunk
   reload. No new save field is needed; version 1 already stores the flag.
6. **The decision is deterministic and testable.** `AMobCharacter::ShouldSoftDespawn` is a pure
   static function; `MinecraftDeWish.Mobs.SoftDespawn` covers nearby, idle, persistent, jitter, and
   radius-boundary cases.

## Consequences

### Positive

- Distant natural mobs stop accumulating and free the population cap.
- Persistent POI/boss/Angel entities survive chunk unload and save/load.
- Despawn is deterministic and does not depend on global random state.
- The rule follows `Mob.checkDespawn` without copying Java structure.

### Negative

- The 32-block no-despawn radius is measured in 2D; a mob directly above/below the player is
  treated as nearby. This is acceptable for the current surface-focused spawner.
- A player who walks away from a natural mob for 30+ seconds may return to find it gone. This is
  Minecraft behavior, not a bug.
- Despawn does not yet consider difficulty (peaceful), mob category, or name tags; those are
  explicit future extensions.

### Risks

- **Persistent drift:** `bPersistent` must be captured/restored in every record path. Mitigation:
  `RegisterActor`, `RegisterActiveActor`, `UpdateRecordFromActor`, and `ActivateRecord` all write
  or restore it; the persistence test covers the round-trip.
- **Premature despawn:** a bug in the distance check could remove nearby mobs. Mitigation: the
  pure function and the 32-block exclusive boundary test.
- **Record leak:** natural despawn must remove the record, not only the actor. Mitigation:
  `DespawnNaturally` calls `RemoveRecord` before `Destroy`.

## Validation

- `MinecraftDeWish.Mobs.SoftDespawn`: nearby protection, full idle time, persistent immunity,
  per-entity jitter, and the exclusive radius boundary.
- Full `MinecraftDeWish.*` suite: **51/51 Success** after the change.
- Editor build succeeded with the engine relocated to `F:\Developpement\UE_5.8`.
