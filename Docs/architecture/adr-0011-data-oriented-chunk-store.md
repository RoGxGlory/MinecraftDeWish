# ADR-0011: Paletted voxel sections and asynchronous chunk pipeline

## Status
Proposed

## Date
2026-11-10

Revised: 2026-12-07

## Context

### Problem Statement

The current voxel world keeps canonical block data in `AChunkActor`, with one actor and two
`UProceduralMeshComponent` instances per chunk. Generation is still synchronous in
`AWorldGenerator::ProcessGenerationQueue()`, while the disconnected completion path launches
meshing through `Async(EAsyncExecution::Thread)` and captures an `AChunkActor*`. This exposes
actor-owned buffers to worker threads and does not provide safe cancellation, immutable
neighbour reads, or stale-result rejection.

The flat `TArray<uint8>` representation also scales linearly with world height and repeatedly
scans vertical columns. It cannot meet the memory and frame-time targets for a 192-block world.

Minecraft 26.3 provides production-proven invariants for 16-cubed paletted sections, cached
section counters, incremental heightmaps, staged generation, positional random streams,
radius-one meshing reads, face occlusion, and voxel collision traversal. This decision adopts
those invariants while replacing Java object ownership with immutable native C++ snapshots,
`UE::Tasks`, cooperative cancellation, greedy meshing, and budgeted Game Thread publication.

### Constraints

- Unreal Engine 5.8; exact task API usage must be verified against the installed engine source.
- C++ owns storage, generation, meshing, persistence, collision queries, and scheduling.
- No per-block `UObject`, heap-allocated position object, or worker access to a `UObject`.
- Existing block break/place, raycasts, torch lighting, crack overlay, and save data must remain
  functional throughout an incremental migration.
- Generated writes remain reproducible and player writes remain durable, per ADR-0002.
- Existing v1 chunk files must remain readable during the persistence migration.
- Terrain is single-player today, but worker ownership must not preclude later replication.

### Requirements

- Store voxel data in 16 x 16 x 16 `FVoxelSection` values with uniform, local-palette, and
  direct storage modes.
- Preserve exact non-straddling 64-bit packing and Minecraft block-palette thresholds.
- Cache section content counters and update heightmaps incrementally on mutation.
- Use the explicit lifecycle `Queued -> Generating -> Meshing -> Uploading -> Active`.
- Run generation and meshing only over plain private data or immutable snapshots.
- Support cooperative cancellation, stale-result rejection, request coalescing, and separate
  priorities for player edits and terrain streaming.
- Invalidate adjacent sections whenever an edit touches local coordinate 0 or 15.
- Merge greedy faces only when all rendering attributes, including vertex AO and light, match.
- Keep direct voxel collision queries authoritative and limit Chaos collision representation to
  active chunks near physical entities.
- Keep Game Thread uploads under a configurable frame budget, initially 2 ms per frame.

## Decision

### 1. Block-state representation

Use a stable `uint16` block-state ID rather than a `uint8` block ID plus sparse metadata:

```cpp
using FBlockStateId = uint16;

struct FBlockStateRuntimeData
{
    uint16 MaterialId = 0;
    uint16 CollisionShapeId = 0;
    uint8 LightEmission = 0;
    uint8 RenderFlags = 0;
    uint8 FaceOcclusionMask[6] = {};
};
```

The ID identifies all state that affects rendering, collision, lighting, or persistence,
including orientation and variant. Hot loops resolve properties through an immutable dense
runtime table; they do not scan a DataTable or compare `FName` values.

### 2. `FVoxelSection` storage

Each section contains exactly 4,096 entries. Local coordinates map to a linear index using:

```text
Index = (Y << 8) | (Z << 4) | X
```

The storage modes are:

```cpp
enum class EVoxelStorageMode : uint8
{
    Uniform,
    LocalPalette,
    Direct
};

struct FVoxelSectionStorage
{
    EVoxelStorageMode Mode = EVoxelStorageMode::Uniform;
    uint8 BitsPerEntry = 0;
    FBlockStateId UniformValue = 0;
    TArray<FBlockStateId> Palette;
    TArray<uint64> PackedWords;
};

struct FVoxelSection
{
    FVoxelSectionStorage Storage;
    uint16 NonAirCount = 0;
    uint16 SolidCount = 0;
    uint16 FluidCount = 0;
    uint16 RandomTickCount = 0;
    uint16 EmissiveCount = 0;
    TStaticArray<uint16, 256> HeightRelevantMask;
    uint32 DataRevision = 0;
    uint32 LightingRevision = 0;
};
```

`Uniform` stores one ID and allocates no packed-word array. The first different value converts
the section to a four-bit local palette. Local-palette thresholds match Minecraft block-state
storage:

| Distinct values | Bits per entry | Palette form |
| ---: | ---: | --- |
| 1 | 0 | Uniform |
| 2-16 | 4 | Linear local palette |
| 17-32 | 5 | Hashed local palette |
| 33-64 | 6 | Hashed local palette |
| 65-128 | 7 | Hashed local palette |
| 129-256 | 8 | Hashed local palette |
| 257+ | Registry-dependent | Direct global IDs |

Packing uses whole entries per 64-bit word:

```text
ValuesPerWord = floor(64 / BitsPerEntry)
WordIndex     = Index / ValuesPerWord
BitOffset     = (Index mod ValuesPerWord) * BitsPerEntry
```

Entries never straddle words; unused high bits remain unused. Moving to a larger configuration
re-encodes all 4,096 entries and publishes the new storage only when complete. Hot mutations do
not shrink storage. Downward compaction occurs during save, cold-snapshot creation, or a
low-priority maintenance task when its measured benefit justifies the copy.

### 3. Mutation-time counters and heightmaps

`SetBlock` obtains the previous state, returns early if unchanged, updates the storage, then
decrements old-state counters and increments new-state counters. Full recount is reserved for
load validation and recovery.

The chunk heightmap stores the first available Y coordinate; the highest occupied coordinate is
therefore `Height - 1`. A write below the current top does not scan. A relevant block placed at
or above the first available coordinate sets the height to `Y + 1`. Removing the current top
searches downward only until the next relevant block.

Each section keeps one 16-bit vertical occupancy mask for each local X/Z column. The downward
search skips empty column segments and uses a highest-set-bit operation inside a non-empty
section, avoiding routine full-height scans.

### 4. Canonical data and immutable snapshots

```cpp
struct FChunkData
{
    FChunkCoord Coord;
    TArray<FVoxelSection> Sections;
    TStaticArray<uint16, 256> SurfaceHeight;
    uint64 GenerationEpoch = 0;
    uint32 DataRevision = 0;
    bool bModified = false;
};

struct FChunkSnapshot
{
    FChunkCoord Coord;
    uint64 GenerationEpoch = 0;
    uint32 DataRevision = 0;
    TArray<FVoxelSectionSnapshot> Sections;
};
```

The Game Thread owns mutable published chunks. Generation and loading construct unpublished
`FChunkData` results. Meshing and lighting consume immutable, thread-safe snapshots. A mutation
uses section-level copy-on-write if a worker still shares the previous section representation.

Worker inputs and outputs are plain data. A worker must never capture or dereference
`AChunkActor`, `UWorld`, a component, or any other `UObject`. Every result records the generation
epoch and input revisions. The Game Thread discards a result if the chunk is no longer wanted or
any recorded version differs from the currently published version.

### 5. Lifecycle and ownership

```text
Absent
  -> Queued
  -> Generating
  -> Meshing
  -> Uploading
  -> Active

Active -- block edit --> Meshing -> Uploading -> Active
Any work state -- cancellation --> Cancelled
Any worker stage -- error --> Failed -- retry policy --> Queued
Active -- leaves retention range --> Unloading -> Absent
```

During an edit remesh, the previous mesh remains active until the replacement is successfully
uploaded. A state transition is accepted only when its expected current state, generation
epoch, and relevant revisions still match.

The chunk work record owns task handles, cancellation state, priority, and result queues. Tasks
may hold a thread-safe reference to this plain record, but never to the world actor.

### 6. Task scheduling and cancellation

Use separate logical queues:

1. `EditRemesh`: player block edits and their boundary/light invalidations.
2. `NearPlayer`: visible chunks and collision required near physical entities.
3. `StreamingGeneration`: background terrain entering range.
4. `Maintenance`: compaction, cold-cache work, and persistence.

Priority combines queue class, squared player distance, request age, visibility, collision need,
and coalesced edit count. Duplicate work for the same section and target revision is merged.

Cancellation is cooperative. Leaving retention range sets an atomic cancellation flag and
increments the generation epoch. Workers check cancellation between generation stages, between
sections, between greedy-meshing sweeps, before large allocations, and before publishing a
result. `UE::Tasks` implementation details must be confirmed against UE 5.8 before code is
written; no assumption is made that already-running work can be pre-empted.

### 7. Staged deterministic generation

`Generating` contains internal stages:

```text
LoadSaveDelta -> BaseTerrain -> Surface -> Caves -> Ores -> Features
              -> Heightmaps -> LightingSeed -> PublishGeneratedData
```

Each stage declares its required central status, neighbour status, read radius, and write
radius. Features crossing chunk boundaries have one deterministic owner and may write only in
their declared radius.

Random streams are isolated by stable derivation:

```text
StreamSeed = Hash(WorldSeed, ChunkCoord, StageId, FeatureId)
```

Output must be independent of task scheduling order and worker count.

### 8. Meshing snapshot, culling, and boundary invalidation

A section mesh job receives an immutable logical 3 x 3 x 3 neighbourhood, matching Minecraft's
radius-one render-region reads. This supplies stable face, corner AO, and light data without a
cross-chunk race. A missing neighbour is provisionally treated as air; publishing that neighbour
invalidates both shared boundary sections.

Face visibility follows this order:

1. A fully occluding neighbour face hides the source face.
2. A state-pair `SkipRendering` rule hides equivalent internal faces.
3. An empty neighbour occlusion face exposes the source face.
4. Partial shapes expose only the portion of the source face not covered by the neighbour.

Full cubes use fast flags. Partial shapes use precomputed face masks and a bounded pair cache.

Every edit invalidates its own section. It also invalidates the adjacent section for every local
axis coordinate equal to 0 or 15, including vertical section boundaries. Repeated invalidations
are coalesced by target revision.

Greedy meshing sweeps all six directions. Faces merge only when their complete key is identical:

```cpp
struct FGreedyFaceKey
{
    FBlockStateId BlockStateId;
    uint16 MaterialId;
    uint16 UVTileId;
    uint8 Direction;
    uint8 RenderLayer;
    uint8 Rotation;
    uint8 TintIndex;
    uint8 AO[4];
    uint8 BlockLight[4];
    uint8 SkyLight[4];
};
```

This prevents texture bleeding, stretched shadowing, light leaks, and opaque/translucent merges.
ADR-0015 remains the detailed rendering decision and must be updated to use this full key rather
than only block type, texture, and direction.

### 9. Incremental lighting

Light propagation uses separate decrease and increase queues. Removing a light source or an
occluder first propagates decreases while recording cells that still have an alternate source;
those cells then seed the increase queue. Queue entries use compact coordinates and section IDs,
not allocated position objects. A light change crossing a boundary invalidates the neighbouring
section mesh when its vertex-light values change.

### 10. Collision

Gameplay collision, placement, and raycasts query `FChunkData` directly. AABB traversal uses
half-open bounds, a small epsilon at integer boundaries, cached chunk/section lookup, a fast full
cube path, and precomputed partial collision shapes. Raycasts use deterministic grid DDA with
biased endpoints to avoid double-hitting boundary planes and handle negative coordinates.

Chaos geometry is a proximity-limited acceleration/presentation layer, not gameplay authority.
The preferred final representation is greedy boxes per ADR-0013. During migration, any remaining
triangle-mesh cooking is restricted to active chunks near physical entities, performed off the
Game Thread where supported, and published only if its input revision remains current.

### 11. Game Thread upload

`Uploading` is limited to GPU-buffer publication, scene-proxy swap, application of already-cooked
collision, and temporary view synchronization. Edit results are drained before streaming results.
Uploads are limited by both elapsed time and byte count; the initial time budget is 2 ms per
frame. Deferred results remain prioritized without blocking the Game Thread.

### 12. Persistence

The current full raw block-array file is retained only as a v1 reader. The replacement format is
versioned and includes chunk coordinates, height, section count, block-state registry version,
per-section mode/bits/palette/words, residual metadata during migration, heightmaps, and validated
length or checksum data. Saved counters are treated as cache data and are verified or rebuilt.
The generator-parameter hash and durable player delta policy remain governed by ADR-0002 and a
dedicated persistence-format ADR.

### Architecture Diagram

```text
Streaming request / player edit
              |
              v
      Priority + coalescing queues
              |
              v
      Plain FChunkWorkRecord
        /                 \
       v                   v
UE::Tasks generation   Immutable 3x3x3 snapshots
       |                   |
       v                   v
Private FChunkData      Mesh/light/collision results
        \                 /
         v               v
      Versioned result queues
              |
      Game Thread validation
              |
       Canonical publication
              |
   Budgeted GPU / Chaos upload
```

### Key Interfaces

The implementation must provide pure or plain-data interfaces equivalent to:

```cpp
FBlockStateId GetBlock(int32 X, int32 Y, int32 Z) const;
FBlockStateId SetBlock(int32 X, int32 Y, int32 Z, FBlockStateId NewState);
void Repack(EVoxelStorageMode TargetMode, uint8 TargetBits);
bool Validate(FString& OutError) const;

FChunkGenerationResult GenerateChunk(const FChunkGenerationInput& Input);
FSectionMeshResult BuildSectionMesh(const FSectionMeshingInput& Input);
bool TryPublishGeneration(FChunkGenerationResult&& Result);
bool TryPublishMesh(FSectionMeshResult&& Result);
void CancelChunkWork(FChunkCoord Coord);
```

Public APIs require documentation and must remain independently testable without a live world or
actor.

## Alternatives Considered

### Alternative 1: Keep flat `TArray<uint8>` chunks

- **Description**: Retain one byte per voxel and only move existing loops to workers.
- **Pros**: Simple indexing and minimal migration work.
- **Cons**: Memory scales directly with height; metadata remains separate; empty and uniform
  sections gain nothing; vertical rescans remain.
- **Rejection Reason**: It does not make a 192-block world affordable and fails the structural
  memory objective.

### Alternative 2: Mutate canonical chunks under locks

- **Description**: Let workers read and write shared `FChunkData` protected by per-chunk locks.
- **Pros**: Fewer snapshots and less explicit publication code.
- **Cons**: Lock ordering across neighbours is error-prone; player edits contend with slow jobs;
  cancellation cannot roll back partial writes; meshing can observe mixed revisions.
- **Rejection Reason**: Immutable inputs and private outputs provide deterministic ownership and
  simpler stale-result handling.

### Alternative 3: Keep actor-owned worker buffers

- **Description**: Continue capturing `AChunkActor*` and writing its pending arrays off-thread.
- **Pros**: Smallest change to the current code.
- **Cons**: `UObject` lifetime and thread affinity are violated; unload races remain; cross-chunk
  reads are not snapshots.
- **Rejection Reason**: Unsafe and incompatible with removing per-chunk actors.

### Alternative 4: Cook collision for every visible chunk

- **Description**: Keep a Chaos triangle mesh wherever terrain is rendered.
- **Pros**: Reuses visual geometry and standard engine queries.
- **Cons**: Expensive cooking, memory, and upload work for distant chunks with no physical use.
- **Rejection Reason**: Direct voxel queries cover gameplay; Chaos is needed only near physical
  entities.

## Consequences

### Positive

- Uniform sections have no packed-word allocation.
- Memory follows section complexity rather than maximum world volume.
- Workers have no `UObject` lifetime or thread-affinity dependency.
- Revisions make cancellation and stale results safe.
- Cached counters, column masks, and heightmaps avoid repeated full scans.
- High-priority edits are isolated from slow terrain generation.
- Radius-one snapshots make border culling, AO, and lighting deterministic.

### Negative

- Palette growth occasionally re-encodes all 4,096 entries.
- Section snapshots and copy-on-write add ownership complexity and temporary memory.
- A `uint16[256]` column mask costs 512 bytes per section before container overhead.
- The migration temporarily keeps `AChunkActor` as a view and may duplicate data.
- Save format and block-state registry require coordinated migration.

### Risks

- **Palette corruption**: validate word count, palette indices, and registry IDs on load; fuzz all
  mode transitions.
- **Stale publication**: compare epoch and revisions at the single Game Thread publication point.
- **Cancellation latency**: place checkpoints at bounded work intervals and measure worst-case
  exit time.
- **Visual seams**: use radius-one immutable inputs and remesh both sides when a neighbour arrives.
- **Priority starvation**: age background requests and reserve a bounded share for streaming.
- **Snapshot memory spikes**: use section-level sharing, bounded in-flight jobs, and telemetry.
- **UE 5.8 API drift**: verify task and rendering APIs against installed engine source before
  implementation.

## Performance Implications

- **CPU**: generation, lighting preparation, meshing, and collision preparation leave the Game
  Thread; palette lookup adds a small read cost that must remain within 1.5 times the raw-array
  microbenchmark.
- **Memory**: uniform sections allocate no packed words; target chunk-store RAM remains below
  90 MB at render distance 8 / 64 blocks and below 140 MB after the full 192-block architecture.
- **Load Time**: parallel generation and compact persistence should reduce fill time; initial
  target is under 3 seconds at render distance 8 with no frame above 16 ms attributable to
  chunk publication.
- **Network**: no immediate effect; stable state IDs and section revisions provide a future
  replication boundary.

## Migration Plan

1. Add `FVoxelSection` and exhaustive storage/counter/heightmap tests behind the current chunk
   interface.
2. Introduce stable `FBlockStateId` runtime data and migrate sparse metadata without changing
   visible behaviour.
3. Move canonical data to `FChunkData`; keep `AChunkActor` as a Game Thread-only view and assert
   mirror equality in development builds.
4. Connect generation through `UE::Tasks` using private outputs, epochs, cancellation, and
   versioned Game Thread publication.
5. Replace actor-based meshing inputs with immutable 3 x 3 x 3 section snapshots and prioritized
   section jobs.
6. Add greedy meshing with the complete face key and boundary invalidation.
7. Budget uploads and restrict collision cooking by physical-activity radius.
8. Add the versioned section save format while retaining the v1 reader.
9. Complete ADR-0013 scene-proxy migration and remove per-chunk actors and mirrored arrays.

## Validation Criteria

- All 4,096 local indices round-trip in every storage mode.
- Random mutation sequences match a raw 4,096-entry reference array.
- Transitions `Uniform -> 4 -> 5 -> 6 -> 7 -> 8 -> Direct` preserve every value.
- Serialization round-trips and rejects malformed word counts, palette indices, and IDs.
- Cached counters equal a full recount after randomized edits.
- Heightmaps handle additions, top removals, empty sections, and maximum/minimum world height.
- Edits at every 0/15 boundary invalidate exactly the required adjacent sections.
- No worker task captures or dereferences a `UObject`.
- Cancelled or stale tasks publish zero results in forced unload/edit race tests.
- Fixed seeds produce byte-identical chunk hashes with one worker and multiple workers.
- Greedy output has no missing faces, UV bleeding, AO stretching, or light interpolation across
  unequal vertices.
- AABB and DDA tests cover negative coordinates, exact faces, edges, corners, zero-length rays,
  and epsilon offsets.
- VoxelBench and Unreal Insights compare identical seeds, paths, render distance, and hardware.
- Game Thread upload defaults to at most 2 ms per frame and edit-remesh work starts in the frame
  it is requested.

## Related Decisions

- `Docs/architecture/adr-0002-generated-vs-player-voxel-writes.md`
- `Docs/architecture/adr-0012-off-thread-meshing-pipeline.md` (superseded)
- `Docs/architecture/adr-0013-custom-scene-proxy.md`
- `Docs/architecture/adr-0015-greedy-meshing-baked-ao.md`
- `Docs/architecture/voxel-performance-plan.md`
- `design/gdd/voxel-chunk-pipeline.md`
- `Docs/SYSTEMS_REFERENCE.md`
