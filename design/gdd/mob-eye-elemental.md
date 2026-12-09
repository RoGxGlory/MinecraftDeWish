# GDD — Mob: Eye Elemental

| | |
|---|---|
| Status | Implemented (2026-12-09) |
| Source of truth for code | `AEyeElementalCharacter`, `AEyeElementalBeam`, `EMobType::EyeElemental` |
| Replaces | `design/gdd/mob-skeleton.md` (superseded) |
| Related | `Docs/MOB_REGISTRY.md`, `design/gdd/natural-spawning.md`, `design/gdd/mob-navigation.md` |

## 1. Overview

The Eye Elemental is a floating eyeball encircled by eight stone clusters that orbit it
asynchronously. It replaces the Skeleton as the ranged natural-spawn threat, but instead of
arrows it telegraphs and fires a wide magenta laser. It keeps its distance, hovers above the
ground, and punishes players caught in the open without cover.

## 2. Player Fantasy

A watchful, alien sentry. The eye should feel like it is studying the player: the stones
drift at different speeds, the pupil tracks movement, the pink light swells before the shot.
Seeing the charge is the player's cue to break line of sight or close the gap. The laser
should feel expensive and dangerous, not like a reskinned arrow.

## 3. Detailed Rules

- **Spawn category**: Monster, weight 25 of 100.
- **Capsule**: 90 cm half-height / 45 cm radius; `InitializeMob` switches movement to
  `MOVE_Flying` with zero gravity and `MaxFlySpeed = 140 cm/s`.
- **Hover**: the visual root floats 55 cm above the capsule bottom, bobs ±6 cm at 0.42 Hz,
  and sways ±2.5 cm. The eye center is 95 cm above the body origin.
- **Stone orbit**: eight `SM_EyeElemental_Stone_A..H` meshes, one per `FEyeStoneOrbitSettings`
  entry. Pivots sit at the eye center; the mesh is offset by −95 cm so rotating the pivot
  orbits the cluster around the eyeball. Each stone has an independent signed yaw speed
  (−23…+21 °/s), height band (−8…+8 cm), bob (4–7 cm at 0.32–0.74 Hz), tilt (3.0–6.3° at
  0.22–0.47 Hz), and phase.
- **Targeting**: scan every 0.2 s for the first player within 32 m and line of sight; keep
  the target in memory for 5 s after losing sight.
- **Movement**: if the target is farther than 15 m, drift toward it; closer than 7 m, drift
  away; in the 7–15 m band, strafe laterally. Idle without a target: slow look-around.
- **Attack state machine**:
  1. `Charging` — 1.15 s. The eye light ramps 4,500 → 70,000 intensity and the body pulses.
     From 45% progress, the full Fab **RocketThrusterExhaustFX** `NS_RocketExhaust_Violet`
     plume flares from the eye as the telegraph. Losing line of sight cancels the shot
     (1.2 s recovery).
  2. `Firing` — 1.35 s. A trace from the eye socket to the player's chest determines the beam
     endpoint; the first blocker stops it. Damage is applied on entry and every 0.3 s while
     the target stays visible. The eye turns faster while firing.
  3. `Recovery` — 2.6 s cooldown, then back to `Idle`.
- **Damage**: 3.0 per tick, about 15 damage for a full beam.
- **Sunlight**: does not burn. `bUseCustomBehavior = true`, `bIsRanged = true`.
- **Death**: 12 XP; drops cobblestone ×1–2 and a 40% emerald ore (the eye crystal proxy).

## 4. Formulas

Orbit yaw and bob for stone *i*:

$$\text{yaw}_i(t) = \text{yawSpeed}_i \cdot t$$

$$\text{bob}_i(t) = A_i \sin(2\pi f_i t + \phi_i)$$

$$\text{pitch}_i(t) = T_i \sin(2\pi f_{t,i} t + \phi_i), \quad \text{roll}_i(t) = T_i \cos(2\pi f_{t,i} t + \phi_i)$$

Beam damage ticks:

$$N_{\text{ticks}} = 1 + \left\lfloor \frac{1.35}{0.30} \right\rfloor = 5, \quad
D_{\text{beam}} = 5 \times 3.0 = 15 \text{ HP}$$

Beam DPS while connected: `3.0 / 0.30 = 10 HP/s`. Full cycle time: 1.15 + 1.35 + 2.6 = 5.1 s.

## 5. Edge Cases

- **Player breaks line of sight during the charge**: shot cancelled, 1.2 s recovery; the
  cooldown is shorter than a full recovery so cover is rewarded but not free.
- **Player leaves the 24 m laser range mid-beam**: the trace still runs, but damage is gated
  by `IsTargetInRange`, so the beam becomes visual only.
- **Beam blocked by terrain**: `TraceBeam` stops at the first `ECC_Visibility` hit; the
  impact flare and light sit on that surface, and no damage is applied to the player.
- **Eye inside geometry**: the bone/eye socket is at the eyeball surface; the trace ignores
  the elemental, and the beam starts outside the body.
- **No player / player dies**: the target memory expires; the mob returns to look-around.
- **Camera sees the beam from the side**: the core and glow cylinders are two-sided; the glow
  material keeps the beam readable without depth artifacts.
- **Death mid-beam**: `EndPlay` calls `StopFiring`, destroys the beam, and the cooldown is
  irrelevant.
- **Multiplayer**: damage is server-authoritative; the beam actor is spawned on the authority
  and is currently cosmetic-only on clients (same limitation as other local mob VFX).

## 6. Dependencies

- `AMobCharacter` — health, GAS, damage entry points, death, loot, despawn.
- `AEyeElementalBeam` — visual beam, flares, lights, impact Niagara.
- `NS_RocketExhaust_Violet` — full Fab **RocketThrusterExhaustFX** charge/muzzle plume.
- `NS_EyeLaserPlasma` — lightweight fallback variant (NE_EnergyCore, 30 particles/s).
- `SM_EyeElemental` + `SM_EyeElemental_Stone_A..H` — static meshes.
- `M_EyeLaser_Core`, `M_EyeLaser_Glow` — unlit laser materials.
- `/Game/ThirdPerson/VFX/NS_LightningStatic` — impact crackle.
- `UMobSpawnerSystem` + `DT_Mobs` — class resolution and weights.
- `UPlayerVitalSystem` — damage delivery.

## 7. Tuning Knobs

| Knob | Default | Range | Notes |
|---|---:|---|---|
| `MaxHealth` | 30 | 20–60 | `FMobDefinition` |
| `Armor` | 2 | 0–8 | GAS |
| `AttackDamage` | 3.0 | 1–6 | Per damage tick |
| `LaserRange` | 2400 cm | 800–4000 | |
| `ChargeSeconds` | 1.15 s | 0.4–3.0 | Telegraph length |
| `FireSeconds` | 1.35 s | 0.3–4.0 | |
| `RecoverySeconds` | 2.6 s | 0.5–6.0 | |
| `DamageInterval` | 0.3 s | 0.1–1.0 | |
| `BeamCoreRadius` | 7 cm | 2–20 | |
| `BeamGlowRadius` | 28 cm | 6–60 | |
| `KeepDistanceMin/Max` | 700 / 1500 cm | — | |
| Stone yaw speeds | −23…+21 °/s | — | Per-stone settings |
| Spawn weight | 25 | 0–100 | Monster category |

All values are editable on the C++ defaults or the `BP_Mob_EyeElemental` Blueprint.

## 8. Acceptance Criteria

- [ ] `BP_Mob_EyeElemental` spawns from the natural spawner and floats above the ground.
- [ ] The eight stone clusters orbit at different speeds and heights without moving as one
  rigid shell.
- [ ] The eye light visibly charges for 1.15 s before the laser fires.
- [ ] The laser stops on terrain, applies 3 damage every 0.3 s, and deals about 15 damage
  for a full beam.
- [ ] Breaking line of sight cancels the charge or stops the beam.
- [ ] `MinecraftDeWish.Mobs.ElementalDefinitions` and `MinecraftDeWish.Mobs.EyeStoneOrbit`
  pass.
