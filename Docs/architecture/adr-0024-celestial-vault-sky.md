# ADR-0024: Celestial Vault as the sky and time-of-day authority

## Status
Accepted

## Date
2026-12-07

## Validation
2026-12-09: `CelestialVault` and `DaySequence` are enabled in `MinecraftDeWish.uproject`;
`UDayNightCycleSystem` resolves the vault actor, pushes the authoritative time, hides the legacy
environment actors, and re-applies weather fog after the day sequence. PIE logs on
`Lvl_FirstPersonTest` report that the Celestial Vault owns the sky and the legacy sky sphere is
hidden. Night readability and exposure remain art-tunable through `DayExposureEV100` /
`NightExposureEV100`.

## Context

### Problem Statement

The project shipped a hand-rolled sky: a `SM_SkySphere` static-mesh actor, a manually rotated
`DirectionalLight`, a `SkyAtmosphere` with hand-picked Rayleigh/Mie values, and a procedural night
material. It satisfied the day/night cycle only in the crudest sense:

- the night sky had no credible star field, Milky Way, moon phases, or ephemeris;
- a 16 km sky sphere inside the exponential fog was either fully fogged or needed a translucent
  additive material that the renderer does not treat as a sky (no sky pass, wrong sorting, fog);
- every lighting/atmosphere value was a magic number, unrelated to physical light units.

Research into the official pipeline (see `Docs/engine-reference/unreal/` notes and the Sky
Atmosphere / Sky Lights documentation) confirmed the correct approaches: HDRI via SkyLight or a
skydome with an `Is Sky` material, and, for a full dynamic night sky, the engine's own Celestial
Vault system.

### Constraints

- The simulation clock (`UDayNightCycleSystem`, ADR-0020) must stay authoritative and deterministic;
  the sky must never advance time on its own.
- The weather system must keep ownership of fog density, rain/ash fields, and mob modifiers.
- The project targets UE 5.8 (`D:\Developpement\UE_5.8`); Celestial Vault is a Beta engine plugin
  that ships with that install.
- No third-party assets may be introduced without provenance; the vault ships its own textures
  (Milky Way, constellations, moon phases) under the engine licence.

### Decision

Use Epic's **Celestial Vault** (`Engine/Plugins/Runtime/CelestialVault`, with its dependency
`DaySequence`) as the single owner of the sky and the time-of-day environment on the
`Lvl_FirstPersonTest` level, driven by our clock:

1. The level hosts one `ACelestialVaultDaySequenceActor` configured with
   `DSCA_CelestialVault`, `DT_HYGCatalog_10K`, `DT_SolarSystemPlanets`, latitude/longitude of the
   play area, and `RunDayCycle = false`.
2. `UDayNightCycleSystem::ResolveEnvironmentActors()` detects the vault and:
   - binds the atmosphere, sky light and height fog components from the vault actor;
   - pushes the authoritative time every minute of in-game time (`SetTimeOfDay`), mapping
     `TimeOfDay` 0.0 → 06:00;
   - disables the legacy standalone sun, sky light, atmosphere, fog and volumetric cloud actors
     (including their light components, which `SetActorHiddenInGame` alone does not switch off);
   - re-applies weather fog density from `OnDaySequenceUpdate`, i.e. after the sequence evaluates;
   - fades the sun intensity with its elevation and stylises the moon intensity so the night is
     readable;
   - hides the vault's volumetric clouds while the sun is below the horizon so the star field is
     visible;
   - pins exposure to a fixed EV100 per time of day on both post-process volumes, because the vault
     ships an unbound volume whose `-2..20 EV` auto range exposed night scenes like daylight.
3. Project-level look overrides live in `/Game/Weather`:
   - `MI_MdwStars` (parent `MI_Stars`) — brighter, slightly larger stars;
   - `MI_MdwDeepSky` (parent `MI_CelestialVault`) — deep-sky background intensity.

### Alternatives Considered

- **HDRI skydome (Is Sky + TextureCube)**: correct and cheap, but gives a fixed star field with no
  moon phases, no ephemeris, no constellations, and a visible pop at dawn/dusk. Rejected as the
  primary system; still a valid fallback if the plugin is unavailable.
- **Hand-written star material**: rejected after two failed attempts (HLSL function definitions are
  not allowed in a Custom node; a 6K painting-based panoramic texture is not a sky).
- **HDRI Backdrop actor**: look-dev tool; adds its own SkyLight and ground projection, unsuitable
  for a moving player and a day/night cycle.

## Consequences

### Positive

- Real star field (10k star catalog), constellations, Milky Way, planets and moon phases, with a
  physically-based sun/moon ephemeris.
- The atmosphere, sky light, fog and clouds are one coherent, engine-supported system.
- Exposure and night readability are art-directable through two tuning knobs
  (`DayExposureEV100`, `NightExposureEV100`) plus `NightMoonLightIntensity`.
- Legacy fallback path is preserved: without a vault actor the previous sun/atmosphere code runs.

### Negative / Risks

- The plugin is Beta; its API (`ACelestialVaultDaySequenceActor`, `DaySequence`) can change on engine
  upgrades. All direct calls are confined to `UDayNightCycleSystem`.
- Enabling the plugins adds two modules to the editor target and pulls ~1 GB of sky textures at
  load (Milky Way/constellations are 4K).
- The weather system can only steer fog density and cloud visibility; cloud coverage, sky colour
  and star brightness are owned by the vault's Day Sequence asset.
- The level asset now depends on plugin content; projects without the plugins cannot open it.

### Follow-ups

- Re-evaluate whether rain/ash should raise the vault's cloud coverage instead of only the fog
  density (see `design/gdd/weather-system.md`).
- Add an automation test asserting `UDayNightCycleSystem` maps `TimeOfDay` to the expected 24 h
  clock and that the legacy actors are disabled when a vault is present.
- Record the tuning knobs in the day/night GDD (done in this change).

## References

- `Source/MinecraftDeWish/Private/DayNightCycleSystem.cpp`
- `Engine/Plugins/Runtime/CelestialVault/Source/CelestialVault/Public/CelestialVaultDaySequenceActor.h`
- `Engine/Plugins/Experimental/DaySequence/Source/DaySequence/Public/DaySequenceActor.h`
- Epic documentation: Sky Atmosphere Component, Sky Lights, HDRI Backdrop, Day Sequence
