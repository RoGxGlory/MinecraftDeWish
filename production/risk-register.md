# Risk Register — LAMPLIGHTER Visual Overhaul

**Last updated:** 2026-12-09
**Owner:** Producer

## Risks

| # | Risk | Probability | Impact | Mitigation | Owner | Status |
|---|---|---|---|---|---|---|
| R1 | Scope vs solo capacity (6-8 months) | High | Critical | Vertical slice first (forfait A→B); cut list per phase; phase gates; no phase without gate | Producer | Open |
| R2 | IP / licence (Patrix = Minecraft pack) | High | Critical | Art original (D2=A); provenance registry; LAMPLIGHTER branding | Creative Director | Open |
| R3 | Performance regression from art (PBR, Lumen, textures, mobs) | High | High | Budgets per asset class; automated validation; benchmark per sprint; material split | Technical Director | Open |
| R4 | Voxel renderer rewrite (lot 3) conflicts with art | Medium | High | Freeze vertex/material contract in P1; keep art renderer-agnostic | Technical Director | Open |
| R5 | Mobs start from zero (no mesh, no rig, no AnimBP) | Certain | High | **Mitigated:** real mob Blueprints, meshes, ABP, navigation, GAS and spawn exist | Art Director + UE BP Specialist | Mitigated |
| R6 | Blender→UE friction (scale, pivot, FBX, LOD, collision) | Medium | Medium | Pipeline v1 + reference asset in P1; export automation | Technical Artist | Open |
| R7 | Angels at 0% while being the game identity | High | High | **Mitigated core:** component + BP + combat PIE; **open:** nest/convergence/runtime stalk evidence | Creative Director | Mitigated (core) / Open (ecology) |
| R8 | Test/CI debt (8 tests, no CI) | High | Medium | **Improved:** 51 tests green; **open:** CI and automated PIE runner | QA Lead | Mitigated (tests) / Open (CI) |
| R9 | UE 5.8 > bundled 5.7 reference | Medium | Medium | Verify every API against engine source; unreal-specialist review | Technical Director | Open |
| R10 | Art direction drift | Medium | Medium | Art bible + weekly in-engine captures; creative-director sign-off | Art Director | Open |
| R11 | Bus factor / unversioned assets | Medium | High | .blend + exports committed (LFS); documented pipeline | Producer | Open |
| R12 | CC0 pack search yields nothing usable (D4) | Medium | Medium | Create original art from Patrix as reference; upscale + repaint | Technical Artist | Open |
| R13 | Weather/day-night system adds scope (D12) | Medium | Medium | Scope as P2-P3 deliverable; cut if behind schedule | Producer | Open |
| R14 | Mob low-poly style may not read as horror | Low | Medium | Validate with screenshot test; adjust material/contrast | Creative Director | Open |
| R15 | Decal crack overlay may not work on all block types | Low | Low | Fallback to quads for torches; ADR amendment | Technical Artist | Open |
| R16 | NativeTick on UUserWidget may not fire in all cases | Low | Medium | Verified in PIE (arm moves). Add fallback timer if needed. | Gameplay Programmer | Mitigated |
| R17 | ADR-0007 absent — tools data model not frozen | Medium | High | ADR-0007 created (2026-11-10). DT_Tools migration planned in P1. | Technical Director | Mitigated |
| R18 | World height migration (64 → 192 blocks) | Medium | High | Blocked until lots 1-2 complete (voxel-performance-plan). Cost tripled if done early. | Technical Director | Open |
| R19 | Lumen on GTX 1060 (entry-level GPU) | Medium | High | ADR-0001 maintained. Benchmark in P0 baseline. Scalability presets in P5. | Performance Analyst | Open |
| R20 | Solo dev / human bus factor | Medium | Critical | Vertical slice first. Cut list per phase. Risk register reviewed each sprint. | Producer | Open |
| R21 | Stale docs/environment paths (F: vs D:) | Medium | High | **Mitigated 2026-12-09:** paths corrected from the filesystem, not an external claim; audits must re-read `technical-preferences.md`. | Producer | Mitigated |
| R22 | Mob spawn/grounding regression (floating, falling, clumping) | High | High | **Mitigated:** mesh/capsule offset, physical floor trace, predicted-height check, solo distribution, fallen-mob cleanup, PIE evidence. | Technical Director | Mitigated |
| R23 | Mining and melee fight over `IA_Break` | High | High | **Mitigated:** controller-priority Started+Ongoing consumption; PIE `BreakTimer` empty while hitting a mob. | Gameplay Programmer | Mitigated |
| R24 | Blueprint CDO stat drift | Medium | Medium | Runtime definitions win; clean CDOs in Sprint 01. | Technical Artist | Open |
| R25 | Angel ecology/runtime unverified | High | High | PIE validation + first nest in M1; do not scale Angel content before the gate. | Creative Director | Open |
| R26 | `UE_LOG(LogTemp, ...)` in production code | Low | Low | Migrate touched files to `LogMinecraftDeWish`; track in backlog TECH-01. | Lead Programmer | Open |
| R27 | Async voxel rewrite slips or destabilizes the world | High | Critical | Small packages behind CVars, benchmarks, revision/cancellation tests, no default switch before the gate. | Technical Director | Open |

## Risk categories

- **Critical (must mitigate before the next milestone):** R1, R2, R27
- **High (mitigate during M1):** R3, R4, R11, R22, R25
- **Medium (monitor):** R6, R8, R9, R10, R12, R13, R14, R21, R23, R24
- **Low (accept):** R15, R16, R26

## Review cadence

Risk register reviewed at the start of each sprint. New risks added as discovered.