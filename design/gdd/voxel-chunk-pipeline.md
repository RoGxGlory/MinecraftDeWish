# Voxel Chunk Pipeline

Status: **Draft**  
Architecture: `Docs/architecture/adr-0011-data-oriented-chunk-store.md`  
Implementation reference: `Docs/SYSTEMS_REFERENCE.md` sections 1 and 2

## 1. Overview

The voxel chunk pipeline streams deterministic terrain around the player, preserves runtime
edits, and updates visible geometry, lighting, and local collision without interrupting play.
World data is divided into 16 x 16 x 16 sections. A chunk progresses through `Queued`,
`Generating`, `Meshing`, `Uploading`, and `Active`; player edits re-enter the mesh pipeline at a
higher priority while the previous visual representation remains available.

## 2. Player Fantasy

The world should feel continuous, immediate, and dependable. Terrain appears before the player
reaches it, placed and broken blocks respond without a visible ghost delay, caves and chunk
borders contain no holes, and returning to an edited location restores exactly what the player
changed. Technical streaming boundaries should not be perceptible during normal play.

## 3. Detailed Rules

### Chunk lifecycle

1. A chunk entering the streaming range becomes `Queued`.
2. `Generating` loads durable edits and deterministically produces missing terrain data.
3. `Meshing` builds section geometry from stable data including neighbouring sections.
4. `Uploading` publishes completed rendering and nearby collision data within a frame budget.
5. `Active` means the chunk has published world data and a usable visual representation.
6. Leaving the retention range cancels unfinished work. Late results are ignored.
7. Failure does not publish partial data; recoverable failures may be requeued.

### Player edits

- A successful block break or placement changes canonical voxel data immediately.
- The affected section receives critical remesh priority.
- The previous mesh remains visible until its replacement is ready.
- An edit at local X, Y, or Z coordinate 0 or 15 also invalidates the adjacent section on that
  axis.
- Multiple edits targeting the same section before remeshing completes are combined into one
  result for the latest revision.
- Player edits are durable; reproducible generation writes are not player edits.

### Visibility and meshing

- Faces completely covered by an occluding neighbour are not rendered.
- Internal faces suppressed by a block-state pair rule are not rendered.
- Partial block shapes expose only uncovered face regions.
- Missing neighbour data may produce a temporary boundary face. Both sides are remeshed when the
  neighbour becomes available.
- Greedy meshing merges only coplanar faces with identical block state, material, UV tile,
  orientation, render layer, tint, and four-vertex AO and light values.
- Transparent, cutout, and opaque surfaces never merge across render layers.

### Height, light, and collision

- Surface height changes immediately when a relevant block is placed above the current surface.
- Removing the current surface finds the next relevant block below without rescanning an entire
  world column in the normal case.
- Light removal propagates decreases before alternate sources propagate increases.
- Placement, targeting, and gameplay collision query voxel data directly.
- Chaos collision exists only around physical entities and must not determine persistent world
  state.

### Determinism and persistence

- Given the same world seed, generator settings, coordinates, and durable edits, generated voxel
  data is identical regardless of task order or worker count.
- Unloading a chunk never deletes player edits.
- Invalid or incompatible save data fails validation rather than silently changing unknown data
  into air.

## 4. Formulas

### Section index

```text
SectionIndex(X, Y, Z) = (Y << 8) | (Z << 4) | X
```

where each local coordinate is an integer in `[0, 15]`.

### Packed palette address

```text
ValuesPerWord = floor(64 / BitsPerEntry)
WordIndex     = floor(SectionIndex / ValuesPerWord)
BitOffset     = (SectionIndex mod ValuesPerWord) * BitsPerEntry
```

No packed entry crosses a 64-bit word boundary.

### Streaming priority

The exact weights are tuning data, but ordering follows:

```text
Priority = ClassBase + AgeBonus + VisibilityBonus + CollisionBonus - DistanceWeight * DistanceSquared
```

`ClassBase(EditRemesh)` must exceed the maximum possible background-generation score so a player
edit cannot queue behind terrain streaming.

### Heightmap

```text
HighestOccupiedY = FirstAvailableY - 1
```

Placing a height-relevant voxel at `Y >= FirstAvailableY` sets `FirstAvailableY = Y + 1`.

### Upload budget

For frame `f`, publication stops when either condition is met:

```text
UploadTime(f) >= MaxUploadMilliseconds
UploadedBytes(f) >= MaxUploadBytes
```

## 5. Edge Cases

- Negative world coordinates use floor division, not truncation toward zero.
- A zero-length ray produces no traversal beyond its initial cell.
- Rays exactly on voxel planes use an epsilon bias to avoid duplicate or skipped cells.
- Equal DDA axis crossings use one documented deterministic tie order.
- Editing a corner voxel can invalidate three adjacent sections; editing an edge can invalidate
  two.
- Removing the only occupied voxel in a column sets its height to the world minimum.
- Empty and fully uniform sections allocate no packed voxel words.
- A palette crossing a capacity threshold preserves every existing voxel.
- A chunk unloaded and re-requested before old work finishes uses a new epoch and rejects the old
  result.
- A newer edit arriving during meshing invalidates the older mesh result.
- A missing neighbour is temporary air for meshing, not permanent evidence that the world is
  empty.
- AO or light differences at a single vertex prevent a greedy merge.
- Collision queries remain valid when no Chaos representation has been cooked.
- Corrupt save lengths, palette indices, or registry IDs are reported and never read out of
  bounds.

## 6. Dependencies

- `Docs/architecture/adr-0002-generated-vs-player-voxel-writes.md`
- `Docs/architecture/adr-0011-data-oriented-chunk-store.md`
- `Docs/architecture/adr-0013-custom-scene-proxy.md`
- `Docs/architecture/adr-0015-greedy-meshing-baked-ao.md`
- `Docs/architecture/voxel-performance-plan.md`
- Block-state registry and runtime property table
- Save/load migration and generator-parameter versioning
- Incremental voxel lighting
- Region rendering and buffer upload system
- VoxelBench and Unreal Insights profiling

## 7. Tuning Knobs

All values must live in validated settings or data assets rather than gameplay literals.

| Setting | Initial value | Valid range | Purpose |
| --- | ---: | ---: | --- |
| `MaxUploadMilliseconds` | 2.0 ms | 0.25-6.0 ms | Game Thread publication budget |
| `MaxUploadBytes` | 2 MiB | 256 KiB-8 MiB | Per-frame GPU upload cap |
| `MaxGenerationTasks` | platform-derived | 1-worker limit | Bounds CPU and snapshot pressure |
| `MaxMeshingTasks` | platform-derived | 1-worker limit | Bounds mesh memory pressure |
| `CollisionActivationRadius` | 2 chunks | 1-5 chunks | Chaos representation around entities |
| `ChunkRetentionMargin` | 1 chunk | 0-4 chunks | Prevents streaming oscillation |
| `CancellationCheckSections` | 1 section | 1-4 sections | Maximum generation cancellation interval |
| `MaintenanceWorkShare` | 5% | 1-20% | Prevents maintenance starvation |

Palette thresholds and section dimensions are storage invariants, not tuning knobs.

## 8. Acceptance Criteria

- All storage modes and palette threshold transitions pass deterministic automation tests.
- Random voxel edits match a flat reference array and cached counters match a full recount.
- Heightmaps pass top-addition, top-removal, empty-column, and section-boundary tests.
- Every local 0/15 edit invalidates the correct neighbouring sections, including corners.
- No generation, lighting, meshing, or collision-preparation worker accesses a `UObject`.
- Cancelling or superseding work publishes no stale data.
- One-worker and multi-worker generation produce byte-identical hashes for fixed seeds.
- Visual tests show no missing border faces, X-ray holes, UV bleeding, stretched AO, or light
  interpolation across unequal face keys.
- Collision tests cover negative coordinates, exact planes, edges, corners, and absent Chaos
  geometry.
- Player edits begin remesh scheduling in the frame they occur.
- Default Game Thread upload time remains at or below 2 ms per frame in the standard VoxelBench
  path.
- Before/after VoxelBench CSVs and Unreal Insights captures use the same seed, camera path,
  render distance, build configuration, and hardware.
