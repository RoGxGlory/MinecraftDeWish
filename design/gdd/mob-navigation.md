# Mob Navigation

Status: **Implemented v1**  
Owner: gameplay-programmer / ai-programmer  
Reference: `Docs/MINECRAFT_REFERENCE_MAP.md` §11,
`minecraft_src/net/minecraft/world/level/pathfinder/PathFinder.java`,
`WalkNodeEvaluator.java`

## Overview

Mob navigation replaces direct-to-target movement with a bounded voxel A* search. It routes
humanoid mobs around walls, up one-block steps, down drops, and through caves while keeping a
hard cap on search work. Search is pure and query-driven, so it can be tested without a world
and later moved to a worker with an immutable voxel snapshot.

## Player Fantasy

Mobs should feel like they inhabit the world instead of sliding into geometry. A zombie should
come around the corner of a structure, a skeleton should keep a firing lane, and a spider should
take a path that matches its body rather than walking through a wall.

## Detailed Rules

### Node model

- A node is the solid floor voxel a character stands on.
- The character occupies the two air voxels above that floor.
- A node is walkable only when the floor is supported and both head cells are air.
- Non-walkable floors: air, leaves, torch, fence, fence door, door, water.
- Glass, bedrock, ores, wood, and normal terrain are walkable.

### Search

- A* with Euclidean horizontal heuristic plus a vertical penalty.
- Cardinal moves cost `1.0`; diagonals cost `1.414`.
- Step up adds `0.5`; drop adds `0.2`.
- Max step up: 1 voxel. Max drop: 3 voxels.
- Diagonal movement is rejected when either orthogonal side cell is blocked, preventing corner
  cutting through walls.
- Search is bounded by `MaxVisitedNodes`, `MaxPathCost`, and `MaxSearchRadius`.
- If the goal is not reached, the search returns a partial path to the node closest to the goal.
- The goal is considered reached within `TargetReachRange` Manhattan distance.

### Runtime integration

- Chase builds a path to the target's feet.
- Repath triggers when:
  - the current path is empty;
  - the repath timer expires (0.45 s);
  - the target moved more than 2 blocks horizontally.
- The mob follows waypoints in order and advances a waypoint within 0.35 blocks.
- A step-up waypoint triggers `Jump()` when grounded.
- If horizontal velocity stays below 10 cm/s for 0.8 s while grounded, the path is discarded and
  a repath is requested.
- If no path can be built, the mob falls back to direct movement and the legacy obstacle hop.
- Idle, attack, flee, explode, and wander states clear the chase path.

## Formulas

```text
Heuristic(A, B) = sqrt((Bx-Ax)^2 + (By-Ay)^2) + 0.5 * |Bz-Az|

Cost(Cardinal) = 1.0
Cost(Diagonal) = 1.414
Cost(StepUp)   = Cost + 0.5
Cost(Drop)     = Cost + 0.2

G(Next) = G(Current) + Cost(Move)
F(Next) = G(Next) + Heuristic(Next, Target)

Path accepted when G <= MaxPathCost
Search stops when VisitedNodes >= MaxVisitedNodes
```

Default runtime budget: 256 visited nodes, path cost 96, search radius 48 voxels, fall 3,
step-up 1, target reach 1.

## Edge Cases

- **Start column unloaded:** no path; direct fallback.
- **Target feet in air or inside a block:** no valid target floor; direct fallback.
- **Target unreachable:** partial path to closest reachable node, then fallback.
- **Budget exhausted:** partial path is still used; the next repath retries from the new position.
- **Wall corner:** diagonal is refused; path routes through a cardinal cell or goes around.
- **Drop over three blocks:** not traversable.
- **Step higher than one block:** not traversable; direct fallback may jump only one block.
- **Mob stuck:** path is cleared and rebuilt after 0.8 s.
- **Player jumps or climbs:** target floor is recomputed from the current feet position.
- **Chunk unloads during search:** query fails, that branch is skipped.
- **Path empty after reaching last waypoint:** direct fallback closes the final gap.

## Dependencies

- `AWorldGenerator`: voxel query and block scale.
- `AMobCharacter`: chase state, movement input, jump, capsule height.
- `FVoxelPathfinder`: pure A* implementation.
- `design/gdd/natural-spawning.md`: mob population and detection ranges.
- Future immutable navigation snapshot for worker execution.

## Tuning Knobs

| Knob | Default | Notes |
| --- | ---: | --- |
| `MaxVisitedNodes` | 256 | Per mob path request |
| `MaxPathCost` | 96 | Approx. 96 cardinal steps |
| `MaxSearchRadius` | 48 | Horizontal bound from start |
| `MaxFallDistance` | 3 | Drops beyond are refused |
| `MaxStepHeight` | 1 | One-block step-up |
| `TargetReachRange` | 1 | Manhattan reach |
| Repath interval | 0.45 s | Lower is more responsive, more expensive |
| Stuck timeout | 0.8 s | Grounded low-velocity threshold 10 cm/s |

## Divergences From Minecraft

- Search is Game Thread-only in v1; Minecraft schedules pathfinding per tick budget.
- No path cache, node-type costs, water/lava avoidance, door interaction, or partial-path reuse
  across requests yet.
- No spider-specific climbing node evaluator yet; wall climbing remains a behavior overlay.
- No worker snapshot/revision validation yet.
- Wander remains direct movement; chase is the first migrated behavior.

## Acceptance Criteria

1. Straight corridors produce a complete path from start to target reach.
2. Walls force a detour instead of a straight-line collision.
3. One-block steps are traversable; four-block drops are not.
4. Diagonal corner cutting is refused.
5. A small visited budget still returns a bounded partial path.
6. Chase repaths when the target moves more than two blocks.
7. A stuck mob clears its path and retries.
8. `MinecraftDeWish.Navigation.*` covers corridor, detour, step-up, drop limit, corners, and
   visited budget.
