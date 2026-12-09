# ADR-0022: Entity records and chunk activation

## Status
Accepted

## Date
2026-12-08

## References
- `Docs/MINECRAFT_REFERENCE_MAP.md` §7
- `Docs/architecture/minecraft-gap-register.md` §4
- `Docs/architecture/adr-0020-deterministic-multicore-simulation.md`
- `Docs/architecture/adr-0021-weeping-angel-component.md`
- `Source/MinecraftDeWish/Public/World/EntityRecordSubsystem.h`

## Context

Mobs currently exist only as `AMobCharacter` actors with weak-pointer tracking. The spawner
destroys far actors, chunk unload does not preserve a placeable entity, and a mob that leaves a
simulated chunk has no durable identity. Minecraft's persistent entity sections solve this by
keeping a record per entity and activating an entity object only when its section is loaded and
simulated.

The chunk-domain package now exposes `EntityTicking`, so the world can distinguish:

- an actor that should run AI, movement, combat, and animation;
- a record that should exist only as data;
- a loaded/visible chunk that should not simulate entities at all.

## Decision

1. **Every `AMobCharacter` owns a stable `uint64 EntityId`.** The id is assigned by
   `UEntityRecordSubsystem` and is never derived from an Actor pointer or asset path.
2. **Every mob has an `FEntityRecord`.** The record stores id, mob type, location, yaw, health,
   alive/persistent flags. It is plain value data, not a UObject.
3. **Actors are a simulation representation.** `EntityTicking` chunks own active Actors.
   Leaving `EntityTicking` captures the record and destroys the Actor. Re-entering reactivates it.
4. **Activation is deferred and preserves state.** `SpawnActorDeferred` assigns the record id and
   saved type/health before `FinishSpawning`, then `InitializeMob` restores the definition and
   health. A record is never replaced by a fresh random identity.
5. **Death removes the record; deactivation keeps it.** `HandleDeath` calls `RemoveRecord`.
   `DeactivateActor` captures and removes only the active mapping.
6. **Records persist in a versioned binary file.**
   `SaveGames/World_<seed>/Entities.dat` stores magic, version, next id, and records. Loading
   merges existing live-actor records with file records; the live Actor wins for an id it owns.
7. **The activation pass is bounded.** Every 0.5 s, invalid active mappings are removed, actors
   outside `EntityTicking` are deactivated, and at most 8 records are reactivated.
8. **Storage is a world subsystem.** `UEntityRecordSubsystem` owns records and active mappings
   on the Game Thread. It is not a replication authority.

## Consequences

### Positive

- Stable identity across chunk unload/reload and save/load.
- Distant mobs no longer consume Actor, AI, animation, or collision resources.
- Chunk domains now have a concrete consumer.
- Angel nests, convergence, and POI populations can be expressed as records before they become
  Actors.
- Death and deactivation have distinct, testable semantics.

### Negative

- A record currently stores only the minimum transform/health/type fields; AI memories, inventory,
  effects, and target intent are not persisted yet.
- The activation pass scans the record map linearly and writes a synchronous binary file.
- A record can be reactivated in a simulated chunk that is not near the player; per-POI activation
  policy will refine this.
- `Entities.dat` is not yet atomically replaced or asynchronously encoded.

### Risks

- **Record/actor drift**: active actors must update their record before save or deactivation.
  Mitigation: `RefreshAllActiveRecords` runs before save; deactivation captures first.
- **Duplicate identity**: deferred activation assigns the id before BeginPlay. Mitigation:
  `bEntityIdAssigned` and `RegisterActiveActor` path; tests pin id preservation.
- **Record leaks**: a destroyed non-death actor keeps its record. This is intentional for
  persistence, but explicit cleanup must call `RemoveRecord`.
- **Save compatibility**: the file is versioned from day one; schema changes require a new version
  and migration.
- **Activation spikes**: budget 8 per 0.5 s. Profile with many records before raising.

## Validation

- `MinecraftDeWish.Entities.RecordIdentity` verifies id assignment, record updates, removal,
  active mapping, and pre-assigned id preservation.
- `MinecraftDeWish.Entities.RecordPersistence` round-trips a record through the versioned
  `Entities.dat` file and verifies the next id.
- Full automation suite passes after the change (**41/41 at the time**; **51/51** after ADR-0025 and the later combat/spawn work).
- Save/load path is versioned and bounded; a world-level save/reload test remains to be added.
- Runtime PIE validation of a mob walking out of `EntityTicking`, disappearing, and returning as
  the same record remains pending.
