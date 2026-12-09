# Minecraft Reference Map

Status: **Active reference catalog**  
Created: 2026-12-07  
Local reference: `minecraft_src/net/minecraft/`  
Migration plan: `Docs/architecture/minecraft-reference-porting-plan.md`

## Purpose

Minecraft 26.3 is the production-proven behavioral reference for systems in MinecraftDeWish
that have a Minecraft equivalent. The goal is not feature parity or a Java-to-C++ translation.
The goal is to retain proven algorithms, invariants, scheduling rules, and edge-case handling,
then express them independently as data-oriented Unreal Engine 5.8 C++.

The project keeps its own creative identity. Weeping Angels, attention management, powered
observation, Baubles, post-apocalyptic POIs, and the three-phase progression remain governed by
the project GDDs. Minecraft is authoritative only as a technical and behavioral reference where
the project has not deliberately chosen a different rule.

## Porting Rules

For every mapped system:

1. Inspect the listed source and its direct dependencies before drafting implementation.
2. Extract observable rules, invariants, failure handling, and deterministic ordering.
3. Add tests that characterize those rules independently of the Java implementation.
4. Document intentional differences required by the MinecraftDeWish GDD.
5. Use compact value types and stable IDs in hot paths; never allocate one `UObject` per voxel,
   item stack operation, scheduled tick, sensor result, or path node.
6. Workers operate on immutable snapshots or private outputs and never touch `UObject`s.
7. Apply authoritative mutations on the Game Thread in a stable order.
8. Profile the result against project budgets before declaring the port complete.

Do not copy Java source text verbatim. Algorithms and behavior must be independently expressed
using Unreal conventions and the project's architecture.

## Current Architectural Gap

Minecraft runs world mutation through an authoritative server thread but already distributes
chunk generation, lighting, loading, parsing, encoding, and I/O across specialized executors.
MinecraftDeWish currently has many independent Unreal ticks and timers and only one explicit
background task, which captures `AChunkActor*` unsafely. The target is therefore not arbitrary
parallel Actor ticking. It is deterministic authority plus parallel pure computation:

```text
Game Thread authority
  -> immutable snapshots
  -> UE::Tasks worker domains
  -> versioned command/result buffers
  -> deterministic Game Thread validation and publication
```

See ADR-0020 for the threading decision.

## System Map

### 1. Simulation clock, scheduled work, and budgets

| Item | Reference |
| --- | --- |
| Main fixed-step loop | `server/MinecraftServer.java` |
| World tick phases | `server/level/ServerLevel.java` |
| Chunk-scoped scheduled ticks | `world/ticks/LevelTicks.java`, `LevelChunkTicks.java`, `ScheduledTick.java` |
| Tick ordering and priorities | `world/ticks/TickPriority.java`, `ScheduledTick.java` |
| Rules controlling simulation | `world/level/gamerules/GameRules.java` |

Proven behavior to retain:

- Fixed authoritative simulation cadence separate from rendering.
- Explicit ordered phases instead of unrelated object timers.
- Chunk-partitioned scheduled work with a global due-time index.
- Stable intra-tick priority and insertion ordering.
- Per-tick processing caps and carry-over rather than unbounded work.
- Scheduled work executes only in simulation-active chunks.

Current project gap:

- `AWorldGenerator`, vitals, day/night, spawner, mobs, pickups, projectiles, and debris use
  independent ticks or timers.
- Per-mob timers tend to align and can produce periodic spikes.
- No common simulation tick, domain ordering, or work budget exists.

Target:

- A 20 Hz authoritative simulation subsystem with data-driven cadence.
- Domain queues for blocks, entities, AI, spawning, world time, and persistence.
- Stable command ordering and metrics for deferred work.

### 2. Chunk residency, tickets, and simulation distance

| Item | Reference |
| --- | --- |
| Player and simulation tickets | `server/level/DistanceManager.java` |
| Chunk lifecycle and task priority | `server/level/ChunkMap.java`, `ChunkHolder.java` |
| Loading/ticking/entity-ticking status | `server/level/FullChunkStatus.java`, `ChunkLevel.java` |
| Chunk source coordination | `server/level/ServerChunkCache.java` |

Proven behavior to retain:

- Render/load distance is distinct from block-tick and entity-tick distance.
- Tickets, not incidental Actor existence, determine chunk residency and simulation status.
- Chunk task priority follows player proximity and holder level.
- Entity simulation occurs only in entity-ticking chunks.

Current project status (v1, 2026-12-08):

- Implemented: `FChunkTicketManager` with explicit `Loaded`, `Visible`, `BlockTicking`,
  `EntityTicking`, and `CollisionActive` flags; player tickets; domain queries; spawn/AI/Angel
  gates.
- Still missing: POI/persistence/spawn tickets wired to systems, chunk task priority, and full
  Actor-to-record activation transitions.
- Mobs remain Actors with timers until explicitly destroyed by the spawner.

Target:

- `Loaded`, `Visible`, `BlockTicking`, `EntityTicking`, and `CollisionActive` flags derived from
  explicit tickets.
- Near entities use Actors; distant persistent entities become plain records.

### 3. Voxel storage, generation, heightmaps, and meshing

| Item | Reference |
| --- | --- |
| Paletted storage | `world/level/chunk/PalettedContainer.java`, `Strategy.java` |
| Packed words | `util/SimpleBitStorage.java`, `ZeroBitStorage.java` |
| Section counters | `world/level/chunk/LevelChunkSection.java` |
| Heightmaps | `world/level/levelgen/Heightmap.java` |
| Generation dependency graph | `world/level/chunk/status/ChunkPyramid.java` |
| Generation scheduling | `server/level/ChunkGenerationTask.java` |
| Meshing snapshots | `client/renderer/chunk/RenderSectionRegion.java`, `SectionCompiler.java` |
| Section visibility | `client/renderer/chunk/VisGraph.java` |

Decision and target are defined by ADR-0011 and `design/gdd/voxel-chunk-pipeline.md`.

### 4. Block states, registries, and tags

| Item | Reference |
| --- | --- |
| Stable registries | `core/Registry.java`, `core/MappedRegistry.java`, `core/registries/Registries.java` |
| Block/state identity | `world/level/block/Block.java`, `world/level/block/state/BlockState.java` |
| State definitions | `world/level/block/state/StateDefinition.java` |
| Tags | `tags/TagKey.java`, `tags/BlockTags.java`, `tags/ItemTags.java` |

Proven behavior to retain:

- Stable IDs address runtime data; tags express categories and capabilities.
- Block state includes all properties that affect behavior, rendering, collision, and save data.
- Hot paths use dense lookup rather than repeated table scans or string comparisons.
- Unknown registry entries fail validation instead of silently becoming air.

Current project gap:

- Blocks and items are frequently represented by `uint8` magic IDs.
- Metadata is sparse and detached from block identity.
- Mining, tools, drops, crafting, and spawning duplicate category rules.
- Items are often represented by nearby block IDs.

Target:

- Stable `FBlockStateId` and `FItemId` registries.
- Compiled tag bitsets for tool suitability, solidity, light behavior, spawn surfaces, danger,
  fuel, crafting ingredients, and loot categories.

### 5. Neighbour updates, scheduled block ticks, and fluids

| Item | Reference |
| --- | --- |
| Scheduled ticks | `world/ticks/LevelTicks.java` |
| Neighbour propagation | `world/level/redstone/CollectingNeighborUpdater.java` |
| Block update contract | `world/level/block/Block.java`, `LevelAccessor.java` |
| Fluids | `world/level/material/FluidState.java`, `FlowingFluid.java` |

Proven behavior to retain:

- Mutations enqueue bounded neighbour work rather than recurse without limit.
- Duplicate scheduled ticks are coalesced.
- Updates preserve deterministic trigger time, priority, and insertion order.
- Unloaded chunks retain scheduled work without simulating it.

Current project gap:

- No general scheduled block-update system exists.
- Explosions and edits trigger immediate broad work and remeshing.
- Fluids are not a current project requirement and remain deferred unless a GDD approves them.

### 6. Lighting

| Item | Reference |
| --- | --- |
| Light orchestration | `world/level/lighting/LightEngine.java` |
| Block light | `world/level/lighting/BlockLightEngine.java` |
| Sky light | `world/level/lighting/SkyLightEngine.java` |
| Threaded light work | `server/level/ThreadedLevelLightEngine.java` |

Proven behavior to retain:

- Separate decrease and increase propagation queues.
- Incremental boundary propagation.
- Section/chunk readiness dependencies before publication.
- Light values are cached world data, not repeated scans for sky and torches.

Current project gap:

- Mob spawning and sunlight exposure scan vertical columns.
- Torch checks scan an 11-cubed neighbourhood.
- Light is not an incrementally propagated voxel field.

Target:

- Cached sky/block light per section, updated incrementally on workers over snapshots.
- Game Thread publication validates section revisions.

### 7. Entity lifecycle, activation, and persistence

| Item | Reference |
| --- | --- |
| Entity lifecycle | `world/entity/Entity.java` |
| Living entity rules | `world/entity/LivingEntity.java` |
| Mob lifecycle/despawn | `world/entity/Mob.java` |
| Tick activation | `server/level/ServerLevel.java`, `DistanceManager.java` |
| Entity storage | `world/level/entity/PersistentEntitySectionManager.java` |

Proven behavior to retain:

- Stable entity identity independent of Actor pointers.
- Separate persistence-required entities from naturally despawnable entities.
- Entity simulation is gated by chunk activation.
- Unloaded entities persist as records rather than active runtime objects.

Current project status (v1, 2026-12-08):

- Implemented: stable mob records, `Actor <-> Record` activation/deactivation, death removal,
  deferred activation with preserved health/type, versioned `Entities.dat` persistence,
  Minecraft-style soft despawn for natural mobs, and `bPersistent` round-trip for POI/boss/Angel
  records.
- Still missing: section spatial index, AI memory/inventory/effects in records, “moved while
  away” simulation, async record I/O, and non-mob entity records.

Target:

- `FEntityId`, persistent records, and explicit `Record <-> Actor` activation.
- Only active nearby entities own Unreal AI, animation, movement, and collision components.

### 8. Attributes, effects, damage, and health

| Item | Reference |
| --- | --- |
| Attributes | `world/entity/ai/attributes/AttributeMap.java`, `AttributeInstance.java` |
| Effects | `world/effect/MobEffectInstance.java` |
| Damage context | `world/damagesource/DamageSource.java`, `DamageTypes.java` |
| Combat rules | `world/entity/LivingEntity.java` |

Proven behavior to retain:

- Base values plus stable additive/multiplicative modifiers.
- Typed damage context including source, attacker, direct entity, and damage category.
- Effects have duration, amplifier, stacking/update rules, and persistence policy.
- One authoritative damage pipeline feeds reactions, death, loot, and XP.

Current project status (v1, 2026-12-08):

- Implemented: shared `UCharacterAttributeSet` for the player and every enemy; GAS-owned health,
  stamina, armor, attack power, and move speed; instant damage/healing `UGameplayEffect`s with
  `Data.Damage` / `Data.Healing` SetByCaller tags; periodic burning/poison; Minecraft armor
  mitigation; player melee with sweep/LOS/tool damage/knockback; mob retaliation and mutual
  knockback; timed player respawn. Player GAS is created by the existing `UPlayerVitalSystem`
  without Blueprint reparenting (ADR-0023).
- Still missing: typed damage context, generic status effects with amplifier/immunity/stacking,
  one cross-actor death pipeline, gameplay cue paths, attribute/effect persistence, and GAS
  prediction/PlayerState ownership for multiplayer.
- Weather aggression now composes with the GAS `MoveSpeed` attribute instead of overwriting the
  movement component directly.

Target:

- Shared attribute/vitals model, typed damage events, and data-driven modifiers.
- Combat remains compatible with GAS where the project rules require it.

### 9. AI goals, brains, memories, and activities

| Item | Reference |
| --- | --- |
| Prioritized goals | `world/entity/ai/goal/GoalSelector.java`, `WrappedGoal.java`, `Goal.java` |
| Brain | `world/entity/ai/Brain.java` |
| Memories | `world/entity/ai/memory/MemoryModuleType.java`, `MemorySlot.java` |
| Activities | `world/entity/schedule/Activity.java` |
| Behaviors | `world/entity/ai/behavior/BehaviorControl.java`, `Behavior.java` |

Proven behavior to retain:

- Goals have priorities and exclusive control flags such as move, look, jump, and target.
- Higher-priority interruptible goals replace lower-priority conflicts.
- Running goals have separate start, continue, tick, and stop contracts.
- Memories are registered, typed, optionally expiring, and can be cleared when an activity ends.
- Activities activate only when required memory states are satisfied.

Current project status (v1, 2026-12-07):

- Native priority arbitration, expiring memory, and staggered perception are implemented.
- Chase/attack/flee/explode/wander remain C++ executors; goal selection is explicit.
- Still missing: full Brain activities/schedules, multi-sensor typed rates, shared broadphase,
  last-seen pathing, StateTree task migration, and server-authoritative perception.

Target:

- StateTree remains the UE orchestration and authoring layer.
- Native C++ goal arbitration, memory storage, and activity conditions provide the proven rules.
- StateTree tasks issue intent; movement, attacks, cooldowns, and memory updates remain C++.

### 10. Sensors and perception

| Item | Reference |
| --- | --- |
| Sensor cadence | `world/entity/ai/sensing/Sensor.java` |
| Nearby entities | `NearestLivingEntitySensor.java`, `PlayerSensor.java` |
| Hurt and secondary sensors | files under `world/entity/ai/sensing/` |

Proven behavior to retain:

- Each sensor has its own scan rate.
- Initial scans are randomly staggered to avoid synchronized spikes.
- Sensors publish memories rather than directly choosing behavior.
- Positive perception can be retained briefly to avoid one-frame target flicker.

Current project gap:

- Each active mob owns full Unreal sight and hearing plus an aligned 10 Hz timer.
- Losing one stimulus clears the target without a structured last-seen memory.

Target:

- Shared spatial broadphase and batched snapshot queries on workers.
- Active actors retain Unreal perception only where it provides engine integration value.
- Results publish typed memories with expiry on the Game Thread.

### 11. Navigation and pathfinding

| Item | Reference |
| --- | --- |
| Path search | `world/level/pathfinder/PathFinder.java` |
| Binary heap | `world/level/pathfinder/BinaryHeap.java` |
| Terrain evaluation | `NodeEvaluator.java`, `WalkNodeEvaluator.java`, `PathType.java` |
| Path following | `world/entity/ai/navigation/PathNavigation.java` |

Proven behavior to retain:

- Bounded A* search with terrain penalties and maximum visited-node budgets.
- Return the best partial path when the target is unreachable.
- Cache/reuse a valid path and throttle recomputation.
- Detect stuck movement and per-node timeout.
- Use entity dimensions and movement capabilities during node evaluation.

Current project status (v1, 2026-12-07):

- Implemented: bounded A*, terrain cost, step-up 1, drop 3, partial paths, diagonal corner
  checks, chase repath, waypoint following, and stuck recovery.
- Still missing: worker execution, immutable snapshots/revisions, path cache reuse, spider-specific
  node evaluation, doors/water, per-node timeout, and wander pathing.
- Search is Game Thread-only with 256 visited nodes and a 48-voxel radius.

Target:

- Pathfinding workers consume immutable voxel navigation snapshots.
- Results include input section revisions and are rejected if obsolete.
- Game Thread movement follows accepted paths through Unreal movement components.

### 12. Natural spawning, local caps, and despawn

| Item | Reference |
| --- | --- |
| Natural spawning | `world/level/NaturalSpawner.java` |
| Local caps | `world/level/LocalMobCapCalculator.java` |
| Placement registry | `world/entity/SpawnPlacements.java`, `SpawnPlacementTypes.java` |
| Spawn tables | `world/level/biome/MobSpawnSettings.java` |
| Categories | `world/entity/MobCategory.java` |

Proven behavior to retain:

- Global caps scale with eligible chunks and are separated by category.
- Local per-player caps prevent one area consuming the whole population budget.
- Placement rule, heightmap type, reason, collision, obstruction, biome, and structure are all
  validated before spawn.
- Mobs spawn in groups with bounded cluster size and local wandering of candidate positions.
  **Project divergence:** LAMPLIGHTER defaults to solo spawns (group size 1) distributed around
  the player; group spawning remains configurable for future ecology.
- Persistent mobs are excluded from natural-cap and despawn accounting.
- Candidate chunks are selected from simulation-active regions, not arbitrary predicted terrain.

Current project status (v1, 2026-12-08):

- Implemented: category/global/per-player local caps, solo distribution around the player,
  loaded-column surface scan, predicted-height and physical floor validation, weighted type tables,
  deterministic RNG, hard despawn, Minecraft-style soft despawn (32 blocks / 30 s idle), persistent
  POI/boss/Angel records, and runtime AI controller/physics for spawned mobs.
- Still missing: eligible-chunk-scaled global caps, biome/structure tables, placement registry,
  name-tag persistence exceptions, and multi-player local caps.
- Candidate generation is still Game Thread-only; it does not yet consume immutable snapshots.

Target:

- Snapshot-based spawn candidate generation can run off-thread.
- Game Thread performs final revision, collision, cap, and Actor-spawn validation.
- Spawn RNG derives from world seed, simulation tick, chunk, category, and attempt index.
- Caps scale with simulation-active chunks rather than only a fixed global constant.

### 13. Items, stacks, inventory, and containers

| Item | Reference |
| --- | --- |
| Item stacks | `world/item/ItemStack.java` and item components |
| Player inventory | `world/entity/player/Inventory.java` |
| Container contract | `world/Container.java`, `world/SimpleContainer.java` |
| Menus/transactions | `world/inventory/AbstractContainerMenu.java`, `Slot.java` |

Proven behavior to retain:

- Item identity is distinct from block identity.
- A stack owns stable item ID, count, limits, and optional components.
- Containers own state; UI displays state and sends validated intent.
- Slot operations preserve conservation of item counts.
- Change IDs and snapshots support synchronization and rollback-safe validation.

Current project gap:

- Quickslots use static global methods/state and directly locate/update widgets.
- Drops use block proxies because no item registry exists.
- Gameplay and UI ownership are coupled.

Target:

- Plain inventory/container model owned by player or world state.
- UI subscribes through view models/delegates and never owns inventory data.
- Transaction tests prove item conservation across every slot operation.

### 14. Crafting, smelting, and processing

| Item | Reference |
| --- | --- |
| Recipe lookup | `world/item/crafting/RecipeManager.java`, `RecipeMap.java` |
| Ingredients | `world/item/crafting/Ingredient.java` |
| Furnace state | `world/level/block/entity/AbstractFurnaceBlockEntity.java` |
| Recipe cache | `RecipeManager.CachedCheck` |

Proven behavior to retain:

- Recipes are stable data records grouped and indexed by type.
- Matching uses typed inputs and can cache the last successful recipe.
- Furnace state belongs to each furnace, not one global system.
- Fuel, progress, input, output, and recipe state persist independently.
- Inactive furnaces use scheduled/coarse updates rather than per-frame work.

Current project gap:

- `UCraftingSmeltingSystem` owns one global furnace state.
- Fuel and result mappings are hardcoded block IDs.
- Crafting does not consume a general inventory transaction.

Target:

- Data-driven recipe registry and per-block container records.
- Central scheduler advances due processing jobs.

### 15. Loot and experience

| Item | Reference |
| --- | --- |
| Loot tables | `world/level/storage/loot/LootTable.java` |
| Loot context | `LootParams.java`, `LootContext.java` |
| Conditions/functions | directories under `world/level/storage/loot/` |
| Experience orbs | `world/entity/ExperienceOrb.java` |

Proven behavior to retain:

- Loot receives explicit context: source, position, tool, killer, state, and deterministic random.
- Conditions, weighted entries, count ranges, and item functions are data-driven.
- Despawn is distinct from death and yields no death loot.

Current project gap:

- Mob drops are hardcoded block proxies.
- Explosion and tool context do not flow through a unified loot pipeline.

### 16. Save/load and asynchronous I/O

| Item | Reference |
| --- | --- |
| Chunk serialization | `world/level/chunk/storage/SerializableChunkData.java` |
| Region storage | `world/level/chunk/storage/RegionFileStorage.java` |
| Async chunk I/O | `world/level/chunk/storage/IOWorker.java` |
| Global saved data | `world/level/saveddata/SavedData.java`, `world/level/storage/SavedDataStorage.java` |
| Data migration | `util/datafix/DataFixers.java` and schemas |

Proven behavior to retain:

- Copy mutable world state into an immutable serializable snapshot first.
- Encode/compress and write asynchronously.
- Track dirty state and throttle repeated saves.
- Version every persisted schema and validate before publication.
- Use atomic replacement/backup policy so a partial write does not destroy the previous save.

Current project gap and target are detailed in `design/gdd/save-load.md` and ADR-0011. Existing
documentation that still claims startup deletion must be reconciled with ADR-0002 and current
code before implementation.

### 17. Biomes, structures, POIs, and NPC schedules

| Item | Reference |
| --- | --- |
| Biomes and generation settings | `world/level/biome/`, `world/level/levelgen/` |
| Structures and pools | `world/level/levelgen/structure/`, `structure/pools/` |
| POI index | `world/entity/ai/village/poi/PoiManager.java`, `PoiSection.java` |
| NPC brain/schedules | `world/entity/npc/villager/Villager.java`, `world/entity/schedule/` |

Proven behavior to retain:

- Stable registries and weighted tables drive content selection.
- Structures declare deterministic origin and placement constraints.
- POIs use section-local spatial indexes rather than global Actor searches.
- NPC activity schedules feed Brain activities and memories.

Project divergence:

- Authored post-apocalyptic POIs, Weeping Angels, camera operators, and colonists follow the
  project GDD rather than Minecraft content.
- Minecraft indexing, scheduling, ownership, and persistence patterns remain applicable.

### 18. Testing, diagnostics, and parity

| Item | Reference |
| --- | --- |
| Game tests | `gametest/` and `world/level/block/` GameTest usage |
| Profiling scopes | `util/profiling/`, profiler calls throughout server/world code |
| Debug subscriptions | `util/debug/`, server debug subscribers |

Target validation classes:

- Invariant tests: storage, ticks, inventory conservation, caps, path bounds, save schemas.
- Determinism tests: identical world/entity hashes across worker counts and task schedules.
- Differential tests: native optimized implementation versus a simple reference model.
- Race tests: unload, edit, cancellation, and stale publication.
- Performance tests: Unreal Insights plus VoxelBench with fixed seed and camera path.

## Explicit Non-Ports

The following are not automatically imported merely because Minecraft implements them:

- Minecraft rendering architecture, networking protocol, UI toolkit, Java serialization format,
  redstone behavior, fluid simulation, dimensions, enchantments, or feature-complete bestiary.
- Any behavior contradicting `design/gdd/game-concept.md`, especially the Angel observation and
  light mechanics.
- Java object ownership, shared mutable worker access, or Minecraft's client/server class split
  where Unreal provides a better native abstraction.

Each requires an approved GDD or ADR before implementation.
