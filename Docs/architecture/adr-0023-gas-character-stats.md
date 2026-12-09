# ADR-0023: GAS-based character stats and damage

## Status
Accepted

## Date
2026-12-08

## References
- `Docs/architecture/adr-0005-combat-architecture.md` (stats portion amended by this ADR)
- `Docs/SYSTEMS_REFERENCE.md` §8
- `Docs/MINECRAFT_REFERENCE_MAP.md` §8
- `Docs/architecture/minecraft-gap-register.md` §11
- `Source/MinecraftDeWish/Public/GAS/CharacterAttributeSet.h`
- `Source/MinecraftDeWish/Public/GAS/CharacterGameplayEffects.h`
- `Source/MinecraftDeWish/Public/PlayerVitalSystem.h`
- `Source/MinecraftDeWish/Public/MobCharacter.h`

## Context

ADR-0005 deferred GAS and kept player and mob health as plain floats, with a GAS-ready damage
funnel on `AMobCharacter`. The project now needs the same stats on the player and every enemy:
health, stamina, armor, attack power, movement speed, damage, and healing. Two parallel stat
models would drift, and the Weeping Angel, mob combat, future status effects, and HUD all need one
authoritative source.

The player Pawn is a Blueprint chain (`BP_FirstPersonCharacter` → `BP_HorrorCharacter`) whose
native parent is `/Script/Engine.Character`; the gameplay stats component `UPlayerVitalSystem` is
already attached in `BP_HorrorCharacter`. Creating a new native player class and reparenting the
Blueprint was rejected: it is unnecessary content surgery for the same result.

## Decision

1. **Enable GAS as a project dependency.** `GameplayAbilities` is enabled in
   `MinecraftDeWish.uproject`; `GameplayAbilities`, `GameplayTasks`, and `GameplayTags` are module
   dependencies.
2. **One shared `UCharacterAttributeSet` for the player and all enemies.** It owns
   `Health`, `MaxHealth`, `Stamina`, `MaxStamina`, `Armor`, `AttackPower`, `MoveSpeed`, and the meta
   attributes `Damage`, `Healing`, and `Poison`. Health, stamina, max values, armor, attack power,
   and move speed replicate with rep-notify.
3. **Enemies own GAS natively.** `AMobCharacter` implements `IAbilitySystemInterface`, creates an
   `AbilitySystemComponent` and `UCharacterAttributeSet` as default subobjects, and seeds them from
   `FMobDefinition`. `MoveSpeed` changes are written to `UCharacterMovementComponent`.
4. **The player owns GAS through the existing `UPlayerVitalSystem`.** The component resolves an
   ability system on its owning Pawn, creates and registers one when absent, adds the shared
   attribute set, and keeps the existing Blueprint API (`ApplyDamage`, `Heal`, `Kill`, `Respawn`,
   `OnHealthChanged`, XP). No new player class and no Blueprint reparenting.
5. **Damage and healing are real instant `UGameplayEffect`s.** `UCharacterDamageEffect` and
   `UCharacterHealingEffect` use the native tags `Data.Damage` and `Data.Healing` as SetByCaller
   magnitudes. They write into the meta attributes; `UCharacterAttributeSet::PostGameplayEffectExecute`
   consumes the meta value, resets it, and clamps Health. Every player and mob damage source that
   previously mutated health directly now goes through this path.
6. **DOTs are periodic GAS effects.** `UCharacterBurningEffect` (1 s period, `Data.Damage`) and
   `UCharacterPoisoningEffect` (1 s period, `Data.Poison`) refresh their duration without resetting
   the tick timer and do not stack. Burning can kill; poison clamps Health at 1. Sunlight applies
   burning while exposed and removes the effect when the mob leaves the sun, enters rain, or night
   falls. Spiders apply poison on melee hits.
7. **Melee combat is playable end to end.** `AWorldGenerator::EnsureMeleeBound` binds `IA_Break`
   Started and Triggered on the PlayerController's Enhanced Input component. Each tick it checks
   `UPlayerVitalSystem::FindMeleeTarget`; when a mob is in reach both bindings consume the action so
   the Blueprint destroy graph (Started **and Ongoing**) cannot mine the block behind the mob. When
   no mob is targeted, the Blueprint miner receives the click normally. `TryMeleeAttack` performs a
   pawn sweep, line-of-sight check, sword/fist damage (3 unarmed), mob damage through GAS, knockback,
   and a swing montage. Mobs retaliate after being damaged, knock the player back on melee/arrow
   hits, and die through the existing drops/XP path.
8. **Mobs are grounded on the surface.** The Blender skeletal meshes have their pivot at the feet;
   `AMobCharacter` offsets the mesh to `-CapsuleHalfHeight` (scaled) after construction, BeginPlay,
   and type initialization. The spawner only uses chunks where `EntityTicking` and
   `CollisionActive` overlap, places the capsule bottom 2 cm above the block surface, and
   compensates when the capsule is resized (spider). This removes the floating mobs and spawns
   without floor collision.
8. **Armor uses the Minecraft formula with zero toughness.**
   `reduction = min(20, max(armor / 5, armor - damage / 2))`, applied as
   `damage * (1 - reduction / 25)`, with armor clamped to `[0, 20]`. Environmental sunlight damage
   bypasses armor; explosions and mob attacks do not.
9. **GAS remains the tuning source.** `FMobDefinition` carries `Armor` and `MaxStamina`; the player
   vital component carries starting `MaxHealth`, `MaxStamina`, `Armor`, `AttackPower`, and seeds
   `MoveSpeed` from the Pawn's `CharacterMovement`. Runtime changes go through the attribute set,
   not the cached mirrors.
10. **Death remains a consumer of the attribute change.** The player component and `AMobCharacter`
    bind the Health value-change delegate and trigger their existing death path. The player stops
    movement and automatically respawns above the terrain at the death column after
    `RespawnDelaySeconds`; mobs drop loot/XP and are destroyed. A single cross-actor death pipeline
    is not introduced here.
11. **Runtime-spawned mobs simulate movement and spawn solo.** `AMobCharacter` forces
    `bRunPhysicsWithNoController = true` in the constructor and BeginPlay, so wandering, chase, and
    `LaunchCharacter` knockback simulate even before/without possession. The spawner calls
    `SpawnDefaultController()` for normal mobs (not the controller-free Angel), starts with group
    size `[1, 1]`, and gives every attempt an independent random angle/distance around the player.
    `bSoloSpawnDistribution` clamps serialized old group settings at BeginPlay. Spawn columns must
    match the generated terrain height (±24 blocks), hit real `ECC_WorldStatic` floor collision, and
    be in `EntityTicking | CollisionActive`; mobs more than 20 blocks below the predicted surface
    are removed as fallen.

## Consequences

### Positive

- Player and enemies share one stat schema, one clamping policy, and one damage/healing path.
- Combat values are visible to GAS abilities, gameplay effects, cues, and future UI bindings.
- The existing Blueprint player, HUD delegates, mob definitions, and save activation keep working.
- Armor and movement are real gameplay stats instead of unused fields.
- The damage funnel from ADR-0005 now lands in GAS rather than a parallel float mutation.
- Combat is playable: the player can hit, kill, and knock back mobs; mobs retaliate with melee,
  arrows, poison, and knockback; sunlight and poison use periodic GAS DOTs.

### Negative

- `UPlayerVitalSystem` creates its `AbilitySystemComponent` at `BeginPlay`. Runtime component
  registration is adequate for the single-player target, but a future multiplayer build should move
  the player ASC to the PlayerState or a native Blueprint component so late-joining clients
  replicate it correctly.
- Status effects are limited to burning and poison; stacking rules, immunity, and arbitrary
  buffs/debuffs are still not implemented.
- The player and mob still own separate death handlers. GAS is the damage authority, not yet the
  full life-state authority; the player has a basic timed respawn.
- Armor toughness is not modeled; the formula is the zero-toughness Minecraft variant.
- Gameplay Cue assets do not exist yet; `GameplayCueNotifyPaths` is configured to
  `/Game/GameplayCues`, but there are no cue notifies to play.

### Risks

- **Double authority:** cached `CurrentHealth`/`CurrentStamina` mirrors must never be written
  directly by gameplay code. Mitigation: writes go through `ApplyDamage`, `Heal`, `SetHealthValue`,
  `ConsumeStamina`, `RestoreStamina`, and the attribute delegates.
- **Record restoration:** `UEntityRecordSubsystem` restores saved health through
  `AMobCharacter::SetHealthValue` so activation cannot bypass GAS clamping.
- **Runtime ASC replication:** see the multiplayer limitation above. Do not claim multiplayer
  readiness without moving the player ASC.
- **Effect tag drift:** `Data.Damage` and `Data.Healing` are native tags registered by the module.
  Renaming them requires changing both the effect constructors and the SetByCaller calls.
- **Armor balance:** zombie armor `2` and Angel armor `20` are now definition data. Rebalance
  through `FMobDefinition`, not code.

## Validation

- `MinecraftDeWish.GAS.AttributeClamp` verifies initialization and clamping for health, stamina,
  and armor.
- `MinecraftDeWish.GAS.ArmorFormula` pins the zero-toughness Minecraft armor curve.
- `MinecraftDeWish.GAS.DamageEffect` applies real damage/healing effects to a test ASC and verifies
  lethal clamping.
- `MinecraftDeWish.GAS.MobDamageThroughEffects` verifies zombie armor, GAS health writes,
  `SetHealthValue`, death at zero health, and physical knockback (velocity after a world tick).
- `MinecraftDeWish.Mob.SpawnConditions` verifies the solo defaults (6 attempts, group size 1) and
  the solo-distribution switch.
- `MinecraftDeWish.GAS.PlayerVitalsThroughBlueprint` spawns the real
  `BP_HorrorCharacter`, confirms the runtime ASC/attribute set, and exercises damage, healing,
  armor mitigation, stamina consumption, and kill.
- `MinecraftDeWish.GAS.DamageOverTime` verifies periodic burning/poison ticks, poison's 1 HP floor,
  and the effect period/timer.
- `MinecraftDeWish.Combat.PlayerMeleeHitsMob` spawns the real `BP_HorrorCharacter`, a possessed
  controller, and a zombie; `TryMeleeAttack()` must damage it and apply knockback.
- `MinecraftDeWish.Combat.MobHitsPlayer` verifies spider melee damage and poison application on the
  real player Blueprint.
- `MinecraftDeWish.Combat.MobGrounding` verifies the mesh feet track the scaled capsule bottom for
  zombie and spider capsules.
- `MinecraftDeWish.GAS.PlayerVitalsThroughBlueprint` also verifies kill and respawn restoration.
- Full `MinecraftDeWish.*` suite: **51/51 Success** (2026-12-09, after soft despawn); editor build succeeded.
- Runtime PIE checks on `Lvl_FirstPersonTest`:
  - mob mesh relative Z tracks the scaled capsule bottom (zombie -90, spider -60);
  - injected `IA_Break` tap and 0.8 s hold damage a zombie (20 → 17.06) and apply knockback;
  - the Blueprint destroy system stays idle (`BreakTimer` empty, `BreakTime` 0) for both tap and
    hold when a mob is targeted, proving Started + Ongoing consumption;
  - `Kill()` respawns the player alive at the surface column with full stamina, no longer under
    the map; a forced `Z=50` death respawned at `Z=7698`.
  - after the spawn fixes, every spawned mob in PIE was on the surface (`Z 7592–7992`), spread
    around the player; no mob was below the terrain.
  - a creeper moved ~320 units in 2 s, proving wandering/movement without a pre-placed controller.
