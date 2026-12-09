# GDD — Mob: Rock Elemental

| | |
|---|---|
| Status | Implemented (2026-12-09) |
| Source of truth for code | `ARockElementalCharacter`, `EMobType::RockElemental`, `FMobDefinition::GetDefaultDefinition` |
| Replaces | `design/gdd/mob-zombie.md` (superseded) |
| Related | `Docs/MOB_REGISTRY.md`, `design/gdd/natural-spawning.md`, `design/gdd/mob-navigation.md` |

## 1. Overview

The Rock Elemental is a slow, heavily armored boulder construct that replaces the Zombie on
the natural-spawn ecology. It closes distance without hurry and punishes players who stand
their ground: 5 damage per contact hit, 4 armor, and 40 HP make it a sustained melee threat
rather than a swarm unit. It is built from `SM_RockElemental` and driven by the generic mob
goal scheduler.

## 2. Player Fantasy

The ground itself is getting up. The Rock Elemental should feel like a landslide with a
grudge: heavy, inevitable, and satisfying to finally break apart. Players should read it as
"slow but dangerous", choose to circle it rather than trade hits, and feel rewarded by the
cobblestone and occasional iron core it leaves behind.

## 3. Detailed Rules

- **Spawn category**: Monster, weight 40 of 100 in the default weighted table.
- **Capsule**: half-height 100 cm, radius 55 cm, set in `ARockElementalCharacter::InitializeMob`.
- **Visual**: static mesh `SM_RockElemental` (30k tris, 4 LODs) on the `RockBody` component,
  yaw offset −90°, aligned to the capsule bottom. The inherited skeletal mesh is hidden and
  collision-disabled.
- **Movement**: generic scheduler wander/chase at 110 cm/s; MaxStepHeight 105 cm from the
  base class.
- **Attack**: contact melee when within 190 cm, 5 damage, 2.0 s cooldown. Non-lethal player
  hits knock the mob back (base rule) and it retaliates.
- **Sunlight**: does not burn (`bBurnsInSunlight = false`).
- **Death**: base loot and XP flow; 8 XP.
- **Drops**: cobblestone ×2–4 (100%), iron ore ×1 (15%). Both are block proxies until an
  item registry exists.

## 4. Formulas

Armor mitigation uses the shared zero-toughness formula in `UCharacterAttributeSet`:

$$\text{Damage}_{\text{final}} = D \times \left(1 - \frac{\min(20, \max(A/5,\ A - D/2))}{25}\right)$$

With `A = 4` and a 10-damage hit: `max(0.8, -1) = 0.8`, so the mob takes **9.68** damage.
The player must deal 40 / 9.68 ≈ **4.13** such hits to kill it.

Contact DPS is `5 / 2.0 = 2.5 HP/s` if the player stays in range.

## 5. Edge Cases

- **Capsule resize after spawn**: the spawner re-grounds the actor after `InitializeMob`
  changes the half-height, so the boulder's feet stay on the spawn surface.
- **Knockback**: the base rule launches the mob; the heavy silhouette is cosmetic only, the
  physics response is unchanged.
- **Unloaded chunks**: the base 10 Hz update gates AI on `EntityTicking`; a Rock Elemental in
  a non-simulated chunk idles without moving.
- **Soft despawn**: 32 blocks + 30 s idle, same as the other natural monsters; it is not
  persistent.
- **Placed instances**: `BeginPlay` resolves the world generator and applies the definition
  even when the mob was not spawned by `UMobSpawnerSystem`.

## 6. Dependencies

- `AMobCharacter` — GAS, damage, death, loot, despawn, navigation.
- `UMobSpawnerSystem` — weights and class path `BP_Mob_RockElemental`.
- `SM_RockElemental` + `/Game/Characters/Mobs/Elementals/Materials` — PBR visuals.
- `DT_Mobs` — row `RockElemental` → `BP_Mob_RockElemental`.
- `design/gdd/mob-navigation.md` — pathing and step rules.

## 7. Tuning Knobs

| Knob | Default | Range | Notes |
|---|---:|---|---|
| `MaxHealth` | 40 | 20–80 | `FMobDefinition` |
| `Armor` | 4 | 0–10 | GAS attribute |
| `AttackDamage` | 5 | 2–10 | Contact hit |
| `MoveSpeed` | 110 cm/s | 60–200 | Slow by design |
| `AttackRange` | 190 cm | 100–300 | Contact reach |
| `AttackCooldown` | 2.0 s | 0.5–4.0 | |
| Spawn weight | 40 | 0–100 | Monster category |
| Cobblestone drop | 2–4, 100% | — | Block ID 3 |
| Iron ore drop | 1, 15% | 0–100% | Block ID 7 |

## 8. Acceptance Criteria

- [ ] `BP_Mob_RockElemental` spawns from the natural spawner, shows the boulder mesh, and has
  no visible skeletal mesh.
- [ ] Contact within 190 cm deals 5 damage and respects the 2 s cooldown.
- [ ] A 10-damage hit is mitigated to 9.68 by the 4 armor.
- [ ] The mob does not burn in daylight.
- [ ] Death drops 2–4 cobblestone and rolls the 15% iron core.
- [ ] `MinecraftDeWish.Mobs.ElementalDefinitions` passes.
