# Mob AI — Goals, Memory, and Sensors

Status: **Implemented v1**  
Owner: ai-programmer / game-designer  
Reference: `Docs/MINECRAFT_REFERENCE_MAP.md` §9–10,
`minecraft_src/net/minecraft/world/entity/ai/goal/`,
`world/entity/ai/Brain.java`, `world/entity/ai/memory/`

## Overview

Mob decisions use a native priority arbiter instead of ad-hoc state transitions. Perception feeds
an expiring memory bank; valid goals are proposed each decision tick; the highest-priority
interruptible goal wins. Existing behavior functions remain the executors, so combat, chase,
flee, fuse, and wander behavior are unchanged while decision ownership becomes explicit.

## Player Fantasy

Mobs should commit to a plan and then change it for a readable reason: approach, attack, back
off, lose the trail after a few seconds, or return to wandering. They should not flicker between
states every frame or forget the player the instant a pillar blocks sight.

## Detailed Rules

### Decision cadence

- AI decisions run on the existing 10 Hz mob update.
- Sensor refresh is staggered by a per-mob phase offset, default every 0.2 s.
- The goal arbiter evaluates candidates every decision tick.

### Goal candidates

| Goal | Priority | Interruptible | Condition |
| --- | ---: | --- | --- |
| Idle | 0 | yes | always |
| Wander | 10 | yes | no target, wander available or active |
| Chase | 50 | yes | target memory fresh |
| Attack | 80 | yes | target within attack range, non-explosive |
| Flee | 90 | yes | ranged mob, target closer than 400 UU |
| Explode | 100 | no | explosive mob, target within attack range |

- The highest-priority valid candidate wins.
- Equal priority keeps the current goal to prevent oscillation.
- A non-interruptible goal only yields when its own candidate is no longer valid.
- Explode is non-interruptible while the target remains in range.

### Memory

- `TargetActor` memory holds a weak actor reference and expiry time.
- `LastSeenLocation` memory holds a position and expiry time.
- Perception refreshes target memory; losing sight does not clear it immediately.
- Default target memory lifetime: 5 s.
- Expired memories are removed during the sensor refresh.

### Perception

- Primary source: `AMobAIController` perception (sight + hearing).
- Fallback when no AI controller exists: nearest player within detection range.
- Initial sensor phase: `(UniqueID % 11) * 0.01 s` to stagger refresh spikes.
- No shared broadphase yet; each mob still owns its Unreal perception.

### Wander

- Idle duration before Wander becomes eligible: 2 s.
- Wander duration: 4 s.
- On entering Wander, a random horizontal direction is chosen.
- Wander remains direct movement in v1; no navigation path yet.
- After Wander ends, the 2 s cooldown restarts.

### Chase, attack, flee, explode

- Chase uses the voxel A* path and repaths every 0.45 s / 2 blocks.
- Attack uses the existing cooldown and ranged/melee logic.
- Ranged mobs flee when the player is inside 400 UU.
- Creeper selects Explode inside attack range and runs the existing fuse.

## Formulas

```text
SensorPhase = (UniqueID % 11) * 0.01 s
SensorRefresh = SensorTimer >= 0.2 s

TargetMemoryExpiry = Now + 5.0 s

ChosenGoal = max(Priority of valid candidates)
             with ties resolved toward the current goal

WanderEligible = no target AND (WanderAvailable OR WanderActive)
WanderEnds = TimeInGoal >= 4.0 s
```

## Edge Cases

- **Target memory expires during chase:** Chase candidate disappears; arbiter falls back to
  Idle or Wander.
- **Target reacquired:** memory refresh restores Chase/Attack at the next sensor tick.
- **Target enters attack range:** Attack or Explode replaces Chase.
- **Ranged target too close:** Flee outranks Chase and Attack.
- **Creeper fuse active:** Explode is non-interruptible while the target stays in range.
- **No AI controller:** direct nearest-player fallback keeps legacy behavior.
- **Mob dies:** timer is cleared with the actor; memory is destroyed with the component.
- **Wander duration expires:** Wander candidate disappears; arbiter selects Idle.
- **External StartPatrol/ChaseTarget/StartFuse:** memory and wander flags are seeded so the
  arbiter does not immediately override the requested intent.

## Dependencies

- `AMobAIController`: perception.
- `FMobMemoryBank`: target/last-seen memory.
- `FMobGoalScheduler`: priority arbitration.
- `AMobCharacter`: behavior executors and navigation.
- `design/gdd/mob-navigation.md`: chase path.
- Future StateTree tasks: read memories and issue intents without owning decisions.

## Tuning Knobs

| Knob | Default | Range / notes |
| --- | ---: | --- |
| `TargetMemorySeconds` | 5.0 s | 0.5–30 |
| `SensorIntervalSeconds` | 0.2 s | 0.05–2 |
| `WanderCooldownSeconds` | 2.0 s | 0.5–30 |
| `WanderDurationSeconds` | 4.0 s | 0.5–30 |
| Chase priority | 50 | Arbiter code |
| Attack priority | 80 | Arbiter code |
| Flee priority | 90 | Arbiter code |
| Explode priority | 100 | Arbiter code |

## Divergences From Minecraft

- No full Brain activity/schedule system yet; goals are a flat priority list.
- No multi-sensor scan rates beyond one staggered perception refresh.
- No shared spatial broadphase or batched sensor queries.
- No memory-based last-seen path yet; target actor memory drives chase.
- StateTree remains an orchestration layer but the native arbiter owns the current decision.

## Acceptance Criteria

1. Highest-priority valid goal wins.
2. Higher priority interrupts an interruptible goal.
3. Non-interruptible goals hold while valid and yield when invalid.
4. Equal priority does not oscillate.
5. Target memory expires after its configured duration.
6. Sensor refresh is staggered per mob.
7. Ranged mob flee outranks attack when the player is too close.
8. Creeper explode outranks attack and is non-interruptible.
9. `MinecraftDeWish.AI.*` covers priority, interrupts, ties, memory expiry, and target memory.
