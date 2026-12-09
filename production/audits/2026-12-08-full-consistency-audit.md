# Full Documentation Consistency Audit - 2026-12-08

Scope: `Docs/`, `design/`, `production/`, `.opencode/docs/`, `AGENTS.md`, and the C++ registries
they describe. The `minecraft_src/` folder is the behavioral reference and is not copied.

The Blender/Python golem generation running in parallel was not touched.

> **Correction 2026-12-09:** this audit was originally produced against an environment report
> claiming the project and engine lived on `F:`. On the actual workstation, `F:` does not exist:
> the project is `D:\Developpement\MinecraftDeWish` and the engine is
> `D:\Developpement\UE_5.8` (verified with `Test-Path` on 2026-12-09). The paths below were
> corrected; the code and test findings remain valid. The next audit must read the engine paths
> from `technical-preferences.md` instead of carrying an external environment claim. The code
> changes described here were committed in `b8aa4837` / `12d9ceba`; this document remains the
> historical audit record.

## Executive summary

The project had drifted in three ways: environment paths after the move to `F:`, duplicated or
superseded design documents, and numeric values that no longer matched the code or
`minecraft_src`. This pass fixes the high-confidence contradictions and adds one missing
Minecraft behavior: mob persistence and soft despawn.

Validation after the changes: editor build **Succeeded**, full automation suite **51/51 Success**.

## Fixed in this pass

| # | Finding | Evidence | Resolution |
| --- | --- | --- | --- |
| 1 | Project and engine paths were misreported as `F:` in an earlier environment claim | `F:` does not exist on this machine; actual project is `D:\Developpement\MinecraftDeWish`, engine is `D:\Developpement\UE_5.8` | `technical-preferences.md`, `VERSION.md`, ADRs and baseline commands corrected to `D:` |
| 2 | Duplicate ADR number 0021 | `adr-0021-celestial-vault-sky.md` and `adr-0021-weeping-angel-component.md` | Celestial Vault renumbered to ADR-0024; Angel keeps 0021; references and index updated |
| 3 | ADR index incomplete | `Docs/architecture/README.md` listed only 0001-0003 and 0016-0018 | Full index 0001-0025 with statuses and dates |
| 4 | Mob movement speeds disagreed with `minecraft_src` | Code: Zombie 180, Skeleton 200, Spider 260, Creeper 200. Minecraft: 0.23/0.25/0.3/0.25. Docs: 230/250/300/220 | Code set to 230/250/300/250; Creeper GDD and MOB_REGISTRY updated |
| 5 | Sword damage disagreed with `minecraft_src` and the registries | Code 4/5/6/7/8; TOOL_REGISTRY said 3/4/5/6/8 | Code matches Minecraft; TOOL_REGISTRY and weapons-tools GDD updated to 4/5/6/7/8; unarmed 3 documented as a playability divergence |
| 6 | Player Vitals GDD described the pre-GAS float model | `design/gdd/player-vitals.md` still said direct `CurrentHealth` mutation, returned current health, no armor/stamina | Added an implementation amendment pointing to ADR-0023 and the current GAS rules; stale sections marked historical |
| 7 | Duplicate/competing GDDs | `mob-spawning.md` vs `natural-spawning.md`; `light-and-power.md` vs `lighting-power.md`; `items.md` vs `items-loot.md`; `crafting-furnace.md` vs `crafting-smelting.md` | Duplicates marked superseded with the canonical document named |
| 8 | Weeping Angel GDD said 0% implemented | `design/gdd/weeping-angels.md` status line, while `UWeepingAngelComponent`/`BP_WeepingAngel` exist | Status updated to core mechanics implemented 2026-12-08; remaining UI/camera work named |
| 9 | Main GAME_DESIGN roster omitted the Angel | `Docs/GAME_DESIGN.md` §6.2 listed four mobs | Added Weeping Angel and the shared GAS/knockback/solo-spawn note |
| 10 | `MOB_REGISTRY` said "all four hostile types" while listing five | Registry has Zombie, Skeleton, Spider, Creeper, Weeping Angel | Clarified: four classic Monster types; Angel is a separate predator |
| 11 | GAS rule still said "once the relevant system is GAS-based" | `Docs/technical-contract.md` rule 7 | Updated: player and mobs are GAS-based since ADR-0023 |
| 12 | Natural spawning GDD still described 1-4 groups and 4 attempts | `natural-spawning.md` before this pass | Updated to solo distribution, 6 attempts, physical floor trace, predicted-height check, soft despawn |
| 13 | No Minecraft-style soft despawn/persistence policy | ADR-0022 records and gap register §4; `Mob.checkDespawn` in `minecraft_src` | Implemented `bPersistent`, `NoActionTime`, `SoftDespawnDistance/Time`, deterministic despawn, record round-trip, ADR-0025 and `MinecraftDeWish.Mobs.SoftDespawn` |

## Remaining inconsistencies / open items

| Priority | Item | Why it remains | Recommended action |
| --- | --- | --- | --- |
| High | Blueprint CDOs still serialize old `MobDefinition` values (e.g. Zombie MoveSpeed 200, Armor 0) | Runtime `InitializeMob` overwrites them from `GetDefaultDefinition`, so gameplay is correct; the inspector is misleading | Update BP_Mob_* CDOs through the editor once content work is coordinated |
| High | `Docs/MOB_REGISTRY`/GDDs still describe some unimplemented behavior (e.g. full StateTree brain, armour toughness, named-mob persistence) | GDDs contain intended future behavior | Keep the "Draft" status and section-level implementation notes; add ADRs when implemented |
| ~~Medium~~ | ~~ADR-0024 (Celestial Vault) is still `Proposed` although the plugin is enabled and day/night uses it~~ | **Resolved 2026-12-09:** plugin/config/PIE validation done; ADR-0024 marked Accepted | Keep it Accepted; re-check on engine upgrades |
| Medium | Release notes `PRE_RELEASE.md`, `RELEASE_v0.2.0-alpha.md`, `RELEASE_v0.3.0-alpha.md` predate GAS/combat/despawn | Historical release artifacts | Add a short "current build supersedes this" banner or regenerate from the current changelog |
| Medium | `Docs/MOB_BLUEPRINT_ARCHITECTURE.md` says "all four children" | It means the four classic mobs; `BP_WeepingAngel` is an additional direct child | Clarify in the document |
| Medium | `technical-contract.md` still forbids `UE_LOG(LogTemp, ...)` while production code uses it widely | Existing code debt | Migrate to a project log category in a dedicated cleanup pass; do not mix with gameplay work |
| Low | Several GDDs still use "Draft" even where code is implemented | Status hygiene | Update only when the owning department reviews the system |
| Low | Duplicate GDDs retained for history | Deliberate | Keep the superseded banners; delete only after an explicit docs-consolidation decision |

## Development added: mob persistence and soft despawn

Reference: `minecraft_src/net/minecraft/world/entity/Mob.java` (`checkDespawn`),
`MobCategory.java` (`noDespawnDistance = 32`, monster `despawnDistance = 128`).

- `FMobDefinition::bPersistent` seeds `AMobCharacter::bPersistent`; the Weeping Angel is
  persistent.
- Natural mobs beyond 32 blocks with no target accumulate `NoActionTime`.
- After 30 s plus `EntityId % 20` seconds of deterministic jitter, they despawn without loot/XP.
- `UEntityRecordSubsystem` captures/restores `bPersistent`, so POI/boss/Angel records survive
  unload and save/load.
- Hard despawn at 128 blocks remains.
- ADR: `Docs/architecture/adr-0025-mob-persistence-soft-despawn.md`.
- Test: `MinecraftDeWish.Mobs.SoftDespawn`; full suite **51/51**.

## Verification

- Editor build with `D:\Developpement\UE_5.8`: **Succeeded**.
- Full suite: **51/51 Success**.
- No Unreal editor process was running during the build; the golem Blender/Python session was not
  stopped or modified.
- All changes remain uncommitted.
