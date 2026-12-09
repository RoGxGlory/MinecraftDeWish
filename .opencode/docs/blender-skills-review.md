# Vendored Blender skills — review and adoption

**Source:** `github.com/arjun988/blender-skills` (MIT)
**Commit:** `904f095` (2026-11-06)
**Installed:** 2026-11-22 → `D:\Developpement\MinecraftDeWish\.opencode\skills\`
**Inventory:** 95 skill directories, 94 `SKILL.md`, plus a shared `references/` folder with 9 documents.
**Licence:** copied to `.opencode/skills/LICENSE-blender-skills-MIT.txt`

These are third-party. They are **not** our conventions. Where they conflict with our own
docs, ours wins — the conflict table below says exactly where.

---

## Conflict table — read before following a vendored skill

| Vendored skill | Conflicts with | Resolution |
|---|---|---|
| `blender-director` | `.opencode/agents/*` hierarchy in AGENTS.md | Do **not** invoke it as an orchestrator or adopt its persona. Use only its **Analysis Framework** and **Skill Routing** tables as lookup. |
| `character-artist`, `sculpting`, `cloth-sim`, `retopology`, `rigging` | `Docs/character-production/PIPELINE.md`, MPFB workflow | Our pipeline wins for anything MPFB, shape keys, or weight transfer. Vendored files are generic AAA character advice and know nothing about MPFB. |
| `horror-style`, `body-horror-style`, `cosmic-eldritch-horror`, `indie-horror-aesthetics`, `psx-horror-style`, `liminal-space-style` | Our art direction derived from `01_concepts/` | Ours wins. Their references (Silent Hill, Puppet Combo, PSX) are **not** Still Wakes The Deep. Style stubs are 500–900 bytes of tenets, useful only as a vocabulary check. |
| `materials`, `lookdev`, `lighting` | Our density-attribute shader (`12_density_material`) | Nothing here covers an attribute-driven transmission/emission gradient. Our shader stays; their PBR value tables are adopted as reference. |
| `blender-modeler`, `hard-surface` | `.opencode/rules/ue-*.md` | No real conflict — ours are UE-boundary rules, theirs are Blender technique. |

---

## Adopted — the parts worth having

### 1. Reference-image-match protocol (`references/reference-image-match.md`)

**This is the single most valuable file in the repository**, and it is the discipline we reinvented
the hard way this session. Its phase order:

```
Reference Analysis (written) → Camera/framing → Silhouette → Primary/secondary shapes
  → Materials → Lighting → Grading → Screenshot compare → Gap list → max 3 passes
```

Its **gap priority order** is the part that matters, because it encodes what cost us eight passes:

1. Camera / framing wrong
2. Silhouette / proportions wrong
3. Too flat / boxy
4. Materials too uniform / wrong value range
5. Lighting direction or exposure wrong
6. Missing hero features
7. Micro-detail density

We spent a full session tuning #4–#7 while #1 was the actual fault. **Adopt the ordering.**

Also adopted from it:
- **Match camera before micro-detail.** Framing wrong = everything downstream looks wrong.
- **Upgrade in place** when a `.blend` exists — do not rebuild from scratch. This is exactly the
  mistake that wiped the user's mass twice.
- **Never key emission on a multi-user structural material** (causes blown-out white geometry).

### 2. `references/visual-match-checklist.md`

10 categories (camera, silhouette, depth breakup, materials, lighting…), rated **Match / Close /
Miss**, pass threshold **8/10**, max 3 iterations. Pairs with our numeric tooling:

| Tool | Judges |
|---|---|
| `visual-match-checklist` | qualitative — does it read as the reference |
| `scripts/compare_stats.py` (ours) | quantitative — luminance, saturation, coverage, hue |

Use both. The checklist catches shape/read; the stats catch tone drift that the eye normalises to.

### 3. Collection layout

Their `COL_*` scheme is better than our ad-hoc `HorrorCluster` / `V2_Blades`. Mapped to our file:

```
COL_Reference        # 01_concepts imports, scale refs
COL_Horror_V1        # anatomical limbs (frozen comparison)
COL_Horror_V2        # blades + veined membranes
COL_Collision        # UCX proxies, if we ship collision
```

Adopted as a naming convention only — not renaming existing collections without approval.

### 4. Modifier stack order

```
Mirror → Array → Solidify → Boolean (live until export) → Bevel → Weighted Normal → Subdivision
```

Relevant to us: we apply **Solidify then Decimate**. Decimate must be last, and this document
confirms applying modifiers in the wrong order is a known failure. Our `fit_budget` lesson (T8:
scope global passes by object role) is adjacent but not covered by them.

### 5. Polycount budgets (`references/polycount-budgets.md`)

| Tier | Triangles |
|---|---|
| Hero character | 50,000–100,000 |
| Standard NPC | 20,000–40,000 |
| Hero prop | 15,000–50,000 |
| Background | 500–5,000 |

Our cluster ships at **45k** — under the hero-character band, so the blind `target_tris=45000` was
not wrong, just unjustified. Now it has a source.

### 6. Naming prefixes

`SM_`, `MAT_`, `COL_`, `LGT_`, `CAM_`, `T_`, `AN_`, `ARM_`, `GN_`, `UCX_`. Matches our UE rules
except `COL_`/`LGT_`/`CAM_`, which we don't use yet. Adopted.

### 7. Texel density (`uv-workflow`)

| Tier | Target |
|---|---|
| Hero | 512–1024 px/m |
| Standard | 256–512 px/m |
| Background | 128–256 px/m |

We currently have **zero UVs**. This becomes relevant the moment veins move from geometry to
texture — the stated blocker on finer vessel detail.

### 8. UE export extras (`unreal-export`, `collision-proxy`)

- `UCX_SM_Name_01` naming for convex collision pieces
- LOD chain `SM_Name_LOD0..N`
- `SOCKET_` empty naming
- Pre-flight: measure a known edge after import (UE is cm; we work in m)

Our FBX path currently exports render geometry only — no collision, no LOD chain. Real gap.

### 9. Sculpting decision table (`sculpting`)

MultiRes for production, Dyntopo for exploration only; detail pass order Primary → Secondary →
Tertiary → Micro. Relevant if membrane micro-detail moves from procedural bump to sculpt, which is
one option for the "reads as paper" problem.

---

## Not adopted — and why

| Item | Reason |
|---|---|
| `blender-director` workflow §1–7 (ANALYZE→DELIVER) | Duplicates our producer/lead hierarchy. Only the routing table is used. |
| Hard-surface greebling, panel-line technique | We are not building vehicles or mechanical props. Exception: the industrial room, where chamfer/rib advice applies. |
| ~40 genre/style stubs | Topic cues only; none written for this project's references. |
| `godot-export`, `unity-export` | Wrong engine. |
| `animation`, `rigging`, `hair-groom`, `cloth-sim`, `physics-sim`, `vfx-fx` | Not current work; available if the zombie/creature pipeline needs them. |

---

## What these skills do not solve

Being blunt, so a future session doesn't expect help where there is none:

1. **Organic membrane authoring** — ribbons, sails, veins, torn silhouettes. No vendored skill covers
   procedural organic growth. Ours (`anatomy_blade.py`) is the only source.
2. **Density-gradient shading** — attribute-driven transmission/emission. Not covered anywhere.
3. **Procedural vein fields** — not covered. They assume texture-based workflows.
4. **Matching a *photograph* of an organic mass** — `reference-image-match` is written around
   hard-surface/vehicle examples. The protocol transfers; the specifics do not.

## Routing note for agents

When a reference image is supplied: read
`.opencode/skills/references/reference-image-match.md` **and**
`.opencode/docs/horror-pipeline.md` together. The former gives the phase order and gap priority;
the latter carries everything project-specific the former cannot know.
