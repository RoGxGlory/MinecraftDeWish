# Mob Blueprint Architecture (ADR-0009 / ADR-0010)

This document captures the Blueprint-side assets and wiring required for the mob overhaul.
C++ changes (bCanEverTick=false, timer-based updates, anim state exposure, TSubclassOf
spawner, FMobTableRow, static-mesh Elementals) live in `Source/MinecraftDeWish`. The
Elemental assets are now authored; the remaining checklist items are runtime verification.

## 0. Blender source (already produced)

- `Content/Characters/Mobs/MobBase.blend` — source scene.
- `Content/Characters/Mobs/SK_Mob_Base.fbx` — exported skeleton + mesh.
- `Content/Characters/Mobs/T_Mob_Zombie.png` — 128x128 placeholder texture.
- Skeleton: 7 bones (root, spine, head, arm_l, arm_r, leg_l, leg_r), rigid weights.

> Note: ADR-0010 specifies "6 bones". The named list in ADR-0010/this task
> contains 7 entries (root + 6 deform bones). The export keeps all 7 named bones;
> if a strict 6-bone skeleton is required, drop `root` and reparent `spine`/legs
> to the armature origin. Recommendation: keep 7 (root at feet) for correct
> locomotion origin.

## 1. Import SK_Mob_Base into UE

1. In Content Browser, right-click `Content/Characters/Mobs/` -> Import.
2. Select `SK_Mob_Base.fbx`.
3. In the FBX import dialog:
   - Skeleton: create new `SK_Mob_Base`.
   - Mesh: `SM_Mob_Base` (skeletal).
   - Import Materials: yes (creates `M_Mob_Base`).
   - Import Textures: yes.
   - Nanite: OFF.
   - LOD: leave default (manual LODs added later).
4. Set texture `T_Mob_Zombie` (imported) to 128x128, Filter = Nearest, Mipmaps ON,
   in Texture properties. Assign to `M_Mob_Base` Base Color.
5. LODs: open `SK_Mob_Base` -> LOD Settings -> add LOD1 (~800 tris) and LOD2
   (~200 tris) via Simplify or manual. Dithered fade ON.

Resulting assets:
- `SK_Mob_Base` (Skeleton)
- `SK_Mob_Base` (SkeletalMesh) — note UE names the mesh after the skeleton by
  default; rename the mesh to `SK_Mob_Base_Mesh` if desired.
- `M_Mob_Base` (Material)
- `T_Mob_Zombie` (Texture2D)

## 2. ABP_Mob_Base (Animation Blueprint)

Create `Content/Characters/Mobs/ABP_Mob_Base` (parent: `UAnimInstance`).

Variables (BlueprintReadOnly, driven by C++ `AMobCharacter`):
- `Speed` (float) — read from `AMobCharacter.Speed`.
- `bIsFalling` (bool) — read from `AMobCharacter.bIsFalling`.
- `AIState` (EMobAIState) — read from `AMobCharacter.CurrentAIState`.

Locomotion state machine (states):
- `Idle` (default): play `A_Mob_Idle`.
- `Walk`: play `A_Mob_Walk` when `Speed > 0 && Speed <= 250`.
- `Run`: play `A_Mob_Run` when `Speed > 250`.
- `Attack`: play `A_Mob_Attack` montage on attack state.
- `HitReact`: play `A_Mob_HitReact` on damage.
- `Death`: play `A_Mob_Death` on death.

Transitions by `Speed` thresholds. Use `UAnimBudgetAllocatorComponent`-friendly
update rates (no per-frame heavy logic).

Animation sequences to author (retargetable across humanoid mobs):
- `A_Mob_Idle`, `A_Mob_Walk`, `A_Mob_Run`, `A_Mob_Attack`, `A_Mob_HitReact`,
  `A_Mob_Death`.

## 3. BP_Mob_Base (Blueprint child of AMobCharacter)

Create `Content/Blueprints/Mobs/BP_Mob_Base` (parent: `AMobCharacter`).

Components:
- `SkeletalMeshComponent` (Mesh) -> Skeletal Mesh = `SK_Mob_Base`, Anim Class =
  `ABP_Mob_Base`, Materials = `M_Mob_Base`.
- Capsule as inherited.

Defaults (set in Class Defaults):
- `MobType` = Zombie (overridden per child).
- `bCanEverTick` already false (C++).

Expose tunables via `EditAnywhere` (already C++): Health etc. are set by
`InitializeMob` from `FMobDefinition`.

## 3.1 Mesh facing (implemented 2026-12-08)

The Blender mob exports face **+Y** while Unreal characters move along **+X**. `AMobCharacter`
applies `MeshYawOffsetDegrees` (default `-90`) to the inherited skeletal mesh in its constructor,
`BeginPlay`, and `InitializeMob`. `BP_Mob_Base` and its Spider/Creeper children therefore
inherit a correct facing without per-asset rotation hacks; the mesh is also offset to
`-CapsuleHalfHeight` so its feet align with the capsule bottom. `BP_WeepingAngel` is an
additional direct child with its own static pose meshes. The Elemental mobs are direct
children of dedicated static-mesh C++ classes (see section 4).

## 4. Elemental mob Blueprints (implemented 2026-12-09)

The Zombie and Skeleton are replaced on the natural-spawn ecology by two static-mesh
Elementals. Both Blueprints are **direct children of their C++ class** (not `BP_Mob_Base`),
because they do not use the shared humanoid skeleton or `ABP_Mob_Base`.

### 4.1 BP_Mob_RockElemental

- Asset: `Content/Blueprints/Mobs/BP_Mob_RockElemental` (parent: `ARockElementalCharacter`).
- Class defaults: `MobType = RockElemental`.
- The inherited `Mesh` (skeletal) is hidden and collision-disabled in C++.
- Visible body: `RockBody` static mesh component, mesh
  `/Game/Characters/Mobs/Elementals/SM_RockElemental`, yaw `-90`, aligned to the capsule
  bottom, box collision on the asset but **NoCollision** on the component (capsule handles it).
- Capsule: 100 cm half-height / 55 cm radius, set in `InitializeMob`.
- Blackboard behavior: the generic goal scheduler (`bUseCustomBehavior = false`) handles
  wander, chase and contact attacks.

### 4.2 BP_Mob_EyeElemental

- Asset: `Content/Blueprints/Mobs/BP_Mob_EyeElemental` (parent: `AEyeElementalCharacter`).
- Class defaults: `MobType = EyeElemental`.
- The inherited `Mesh` is hidden and collision-disabled in C++.
- Components: `VisualRoot` scene root; `EyeBody` static mesh
  `/Game/Characters/Mobs/Elementals/SM_EyeElemental`; eight `StonePivot_0..7` scene
  components at the eye center, each with an `OrbitStone_0..7` static mesh child
  (`SM_EyeElemental_Stone_A..H`) offset by `-EyeModelHeight` so its authored eye-center point
  lands on the pivot; `EyeLight` pink point light.
- Movement: `MOVE_Flying`, zero gravity, `MaxFlySpeed = MobDefinition.MoveSpeed` (140 cm/s).
  It hovers above the capsule bottom and keeps 7–15 m from the player.
- Attack: custom charge → fire → recovery state machine in `AEyeElementalCharacter`; the
  laser damage is applied by the character, the `AEyeElementalBeam` actor is cosmetic.
- Tuning lives on the C++ defaults and is editable in the Blueprint: orbit speeds, heights,
  bob, tilt, charge/fire/recovery durations, damage interval, beam radii, eye light colors.
- The graphic assets are `M_EyeLaser_Core`, `M_EyeLaser_Glow` (both in
  `Content/Characters/Mobs/Elementals/Materials`), the impact crackle
  `/Game/ThirdPerson/VFX/NS_LightningStatic`, and the full Fab
  **RocketThrusterExhaustFX** `NS_RocketExhaust_Violet` system for the charge/muzzle plasma.
  A lightweight `NS_EyeLaserPlasma` (NE_EnergyCore, 30 particles/s) is kept in
  `Content/Characters/Mobs/Elementals/VFX` as a fallback.

> Legacy `BP_Mob_Zombie` / `BP_Mob_Skeleton` assets remain on disk for history but are no
> longer in the natural spawn weights or `DT_Mobs`. Do not use them for new content.

Spider and Creeper get their own skeletons/ABPs separately (ADR-0010).

## 4.1 BP_WeepingAngel (implemented 2026-12-08)

`Content/Blueprints/Mobs/BP_WeepingAngel` is a direct child of `AMobCharacter` (not
`BP_Mob_Base`, because it uses pose-swapped static meshes rather than the shared skeleton).

- `AngelPoseMesh`: `StaticMeshComponent`, `SM_WeepingAngel_Point`, relative location
  `(0, 0, -95)`, relative yaw `-90`, collision disabled.
- `AngelBehavior`: `UWeepingAngelComponent`, owning observation, light gate, contact kill,
  breach, hearing, and pose swapping.
- Class defaults: `MobType = WeepingAngel`, `AIControllerClass = None`,
  `AutoPossessAI = Disabled`, `CharMoveComp.bRunPhysicsWithNoController = True`,
  `CharMoveComp.bOrientRotationToMovement = False`.
- `FMobDefinition::GetDefaultDefinition(WeepingAngel)` supplies invulnerability, custom
  behavior, no sunlight burn, no loot/XP, and the Angel movement profile.
- Manual placement is supported: `AMobCharacter::BeginPlay` resolves the world generator and
  initializes placed mobs that did not come from `UMobSpawnerSystem`.

## 5. StateTree assets

Create `Content/AI/ST_Mob_Behavior` (StateTree) using
`UStateTreeAIComponent` schema. States:
- `Patrol`: wander/idle patrol.
- `Chase`: move toward player when detected.
- `Attack`: melee/ranged attack in range.
- `Flee`: flee when low health (optional).
- `Fuse`: creeper-only fuse (or a separate ST_Creeper).

Assign `ST_Mob_Behavior` to each mob BP via an AIController Blueprint
(`BP_MobAIController`) that has a `UStateTreeAIComponent` with
`StateTree = ST_Mob_Behavior`. Set the mob BP's `AIControllerClass` to
`BP_MobAIController`.

Perception: add `UAIPerceptionComponent` to the AIController with sight config
(range = DetectionRange from FMobDefinition).

Note: UStateTreeAIComponent attaches to an AIController, not the character, so
an AIController Blueprint is required.

## 6. DT_Mobs DataTable

Create `Content/Data/DT_Mobs` (row struct = `FMobTableRow`):
- Row RockElemental: MobType=RockElemental, MobClass=BP_Mob_RockElemental.
- Row EyeElemental: MobType=EyeElemental, MobClass=BP_Mob_EyeElemental.
- Row Spider: MobType=Spider, MobClass=BP_Mob_Spider.
- Row Creeper: MobType=Creeper, MobClass=BP_Mob_Creeper.

Assign `DT_Mobs` to `UMobSpawnerSystem.MobDataTable` (or populate `MobClasses`
map directly). The spawner resolves `TSubclassOf<AMobCharacter>` from this data.

## 7. MobSpawnerSystem wiring

- Default `MobClasses` map (populated in `UMobSpawnerSystem::BeginPlay`):
  RockElemental -> `BP_Mob_RockElemental`, EyeElemental -> `BP_Mob_EyeElemental`,
  Spider -> `BP_Mob_Spider`, Creeper -> `BP_Mob_Creeper`,
  WeepingAngel -> `BP_WeepingAngel`.
- Default monster weights: RockElemental 40, EyeElemental 25, Spider 20, Creeper 15.
- (Optional) `MobDataTable` = DT_Mobs.

## 8. Verification checklist

- [x] SK_Mob_Base imports with 7 bones, rigid weights.
- [x] ABP_Mob_Base compiles with Speed/bIsFalling/AIState.
- [x] BP_Mob_Base spawns in PIE, mesh visible, animates.
- [ ] BP_Mob_RockElemental and BP_Mob_EyeElemental spawn via spawner.
- [ ] Eye Elemental hovers, orbits its eight stones asynchronously, and fires the laser.
- [ ] StateTree drives patrol/chase/attack (no C++ Tick for generic mobs).
- [ ] `stat game` shows mob cost within budget at 20+ mobs.
- [ ] No Blueprint graph exceeds 20 nodes per function.
- [ ] Nanite OFF on mob meshes; LODs present (Rock 4, Eye body 4, stones 2).
- [ ] Textures 128x128, Nearest filter, mipmaps ON (skeletal mobs).