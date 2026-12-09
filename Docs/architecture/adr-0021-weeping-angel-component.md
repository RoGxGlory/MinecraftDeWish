# ADR-0021: Weeping Angel behavior component

## Status
Accepted

## Date
2026-12-08

## References
- `design/gdd/angels.md`
- `Docs/architecture/adr-0009-mob-behavior-architecture.md`
- `Docs/architecture/adr-0019-mob-blueprint-architecture.md`
- `Source/MinecraftDeWish/Public/AI/WeepingAngelComponent.h`
- `Source/MinecraftDeWish/Public/AI/WeepingAngelRules.h`

## Context

The generic mob stack (`AMobCharacter`, `FMobGoalScheduler`, StateTree/perception) models
patrol, chase, melee, ranged, flee, and fuse. The Weeping Angel is not a stronger zombie: its
entire decision model is attention, darkness, invulnerability, contact death, and breaching.
Putting those rules into the generic scheduler would add special cases to every mob and make the
Angel's pose/statue semantics fight the locomotion animation blueprint.

The Angel assets are static pose meshes (`SM_WeepingAngel_Idle`, `MidStride`, `Point`,
`Attack`, etc.), not a skeletal mesh with locomotion clips. A pose swap is both cheaper and more
faithful to a statue that moves only when unobserved.

## Decision

1. **`UWeepingAngelComponent` owns the Angel rules.** It is attached to
   `BP_WeepingAngel`, a direct child of `AMobCharacter`. It owns observation, light gating,
   contact, breaching, hearing, activation, and pose selection.
2. **Generic AI is bypassed.** `FMobDefinition::bUseCustomBehavior` is true for the Angel and
   `AMobCharacter::TickAIStateMachine` returns immediately. The Angel has no AIController and
   uses `CharacterMovement` with `bRunPhysicsWithNoController`.
3. **The movement gate is `IsDark AND NOT IsObserved`.** The GDD formula says
   `(IsDark OR IsNight)`, but its prose and acceptance criteria require a lit room at night to
   freeze the Angel. The implementation follows the acceptance criteria; light already encodes
   night (moonlight is dark).
4. **Observation is latched.** A continuous player view accumulates `ObservationSeconds`; any
   break resets it. `ObservationLatchTime` defaults to 0.15 s. Player FOV is 55° half-angle,
   range 25 blocks, with a head/torso visibility trace. `SetExternallyObserved` is the hook for
   powered cameras with an operator.
5. **Contact is binary.** At 1.5 blocks the player is killed through `UPlayerVitalSystem`, not
   damaged.
6. **Breaching is flat and timed.** While unobserved and blocked, the Angel breaks one adjacent
   non-bedrock voxel every 5 s. It uses `AWorldGenerator::BreakBlockAtVoxel`.
7. **Hearing uses the world noise delegate.** `OnNoiseEmitted` is attenuated by four blocks per
   solid voxel; a heard event sets an investigation target and wakes the Angel.
8. **Pose swapping is data-driven.** Idle/Stalk/Attack pose arrays are soft references on the
   component; `AngelPoseMesh` is a single static mesh component. This avoids a skeletal mesh and
   locomotion ABP that the statue does not need.
9. **Mesh orientation is centralized.** `AMobCharacter::MeshYawOffsetDegrees` defaults to -90°
   because the Blender exports face +Y while Unreal characters face +X. The Angel's static pose
   mesh uses the same offset.

## Consequences

### Positive

- Angel rules are isolated and testable through pure `AngelRules` functions.
- The generic mob scheduler stays free of Angel-specific states.
- Static pose meshes give the statue a readable silhouette and cheap animation.
- Invulnerability, contact death, and breach are explicit data/component behavior.
- Cameras, POIs, and convergence can integrate through a small public hook
  (`SetExternallyObserved`, `NotifyNoise`) without changing the Angel core.

### Negative

- The Angel is a second movement/decision path beside the generic mob AI.
- No navigation-mesh pathfinding yet: it moves directly and breaches adjacent geometry.
- Pose changes are discrete; there is no skeletal blend between poses.
- Camera/operator and POI/nest population remain outside this component.

### Risks

- **Direct movement may clip corners**: the capsule and `CharacterMovement` handle step height;
  pathfinding is deferred.
- **Observation trace cost**: two line traces at 20 Hz per Angel. Keep Angel counts bounded by
  POI/nest rules.
- **Static mesh Nanite/VSM interaction**: Angel meshes are Nanite; VSM is disabled project-wide
  because of procedural terrain. Revisit if Nanite statues need VSM-quality shadows.
- **GDD contradiction**: the canonical formula was not followed literally. The acceptance
  criteria and prose were treated as authoritative; update the GDD formula in a design pass.

## Validation

- `MinecraftDeWish.Angel.Definition` pins the Angel definition flags.
- `MinecraftDeWish.Angel.ObservationRules` covers cone, range, latch, light gate, noise
  attenuation, and contact distance.
- `BP_WeepingAngel` compiles with `AngelPoseMesh` and `AngelBehavior`; `MobType`,
  `AIControllerClass`, `AutoPossessAI`, capsule, movement, and yaw offset were verified through
  the editor bridge.
- Full automation suite passes after the change (**51/51** on 2026-12-09).
- Runtime PIE validation of Angel stalk/contact/breach/dormancy remains pending; tracked as
  `AI-01` in `production/BACKLOG.md`.
