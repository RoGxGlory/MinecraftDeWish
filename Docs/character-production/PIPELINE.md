# Character Production Pipeline — Zombies, Skeletons, Creatures

Status: living document. Written 2026-11-13 during the horror-mob rebuild.
Audience: any agent (human or model) producing characters for MinecraftDeWish.

**Read this before touching `SM_Mob_*` / `SK_Mob_*` assets.** It encodes what we
verified in this project, not generic advice. Sources are cited inline; a claim
marked **[verified here]** was measured in Blender 5.2.3 on this machine.

---

## 0. TL;DR — the order that actually works

```
MPFB human (anatomy, topology, UVs, rig)
  → deform to creature (shape keys / displacement, never by hand-blocking)
  → sculpt detail (multires / displacement)
  → bake maps (base colour, normal, ORM)         ← without this, UE sees nothing
  → build garments against the SAME rest pose, transfer weights
  → animate on the existing rig
  → export FBX (unreal preset) → verify 10 anim stacks
```

Two rules that cost us hours:

1. **Never build garments on a posed mesh.** The shirt/pants must be generated
   from the rest pose, then skinned. **[verified here]** Building against the
   hunched pose put a shirt at z 0.99–1.16 instead of 1.02–1.47.
2. **A procedural shader does not survive FBX.** Everything must be baked to
   image textures before export.

---

## 1. MPFB — the human generator we use

MPFB (MakeHuman Plugin For Blender) v2.0.18, installed as a Blender **extension**
(`bl_ext.user_default.mpfb`). Blender 4.2+, explicitly patched for Blender 5.x.
Licence: GPL-3.0 for the add-on; **generated assets are CC0**.

### 1.1 Scripting it

Extensions live at unknown module paths, so absolute imports fail. Every script
uses this shim (from MPFB's own `script_samples/`):

```python
import importlib, sys
def dynamic_import(suffix, key):
    for mod in sys.modules:
        if mod.endswith(suffix):
            m = importlib.import_module(mod)
            if not hasattr(m, key):
                raise AttributeError(f"{mod} has no {key}")
            return getattr(m, key)
    raise ValueError(f"no module ending in {suffix}")

HumanService = dynamic_import("mpfb.services.humanservice", "HumanService")
TargetService = dynamic_import("mpfb.services.targetservice", "TargetService")
HumanObjectProperties = dynamic_import("mpfb.entities.objectproperties", "HumanObjectProperties")
```

### 1.2 Core calls

| Call | Result |
|---|---|
| `HumanService.create_human(mask_helpers=True, detailed_helpers=True, extra_vertex_groups=True, feet_on_ground=True, scale=0.1)` | Basemesh object. `scale=0.1` is MakeHuman decimetres → metres |
| `HumanService.add_builtin_rig(basemesh, "default")` | Adds a rig; also `"game_engine"`, `"mixamo"`, `"rigify.*"` |
| `TargetService.load_target(obj, "/abs/path/x.target.gz", weight=1.0)` | Adds a modelling target as a shape key |
| `TargetService.reapply_macro_details(obj)` | Re-evaluates gender/age/weight/… |
| `HumanObjectProperties.set_value("gender", 1.0, entity_reference=obj)` | Macro slider |
| `HumanService.refit_human(obj)` | Re-fits equipped clothes after target changes |

**Macro attributes** (default 0.5): `gender, age, muscle, weight, proportions,
height, cupsize, firmness`, plus `race{asian, caucasian, african}` (0.33 each).

**Shape-key prefixes** — this matters when auditing a file:

| Prefix | Meaning |
|---|---|
| `$md-` | modelling target (body morph) |
| `!ex-` | expression (ARKit face units) |
| bare names | visemes |

Non-macro targets live under `LocationService.get_mpfb_data("targets")`.
There is **no API to enumerate bundled targets** — read `data/targets/target.json`.

### 1.3 Rig types and bone names

Three naming schemes exist, and the project's own rigs match none of them.

| Rig | Spine | Arm | Leg | Notes |
|---|---|---|---|---|
| `default` | `spine01..05` | `clavicle.L`, `upperarm01/02`, `lowerarm01/02`, `wrist.L` | `pelvis.L/R`, `upperleg01/02`, `lowerleg01/02`, `foot.L` | 137 bones incl. face; `.L/.R` suffixes |
| `game_engine` | `pelvis`, `spine_01..03` | `upperarm_l`, `lowerarm_l`, `hand_l` | `thigh_l`, `calf_l`, `foot_l`, `ball_l` | UE-friendly, `_l/_r` |
| `rigify` | via metarig | — | — | needs Rigify add-on |

**UE5 Mannequin** for reference: `root → pelvis`, `spine_01..05`, `clavicle_l`,
`upperarm_l`, `lowerarm_l`, `hand_l`, `thigh_l`, `calf_l`, `foot_l`, `ball_l`.
Our repo rigs (`root, pelvis, spine, chest, neck, head, jaw, clavicle_l,
upperarm_l, forearm_l, hand_l, thigh_l, calf_l, foot_l`) are a 21-bone subset of
nothing in particular — they are project convention, and they import as a *new*
UE skeleton.

> **Decision (resolved 2026-11-13): standardise on MPFB's `game_engine` rig.**
> Its names (`spine_01..03`, `upperarm_l`, `lowerarm_l`, `hand_l`, `thigh_l`,
> `calf_l`, `foot_l`, `ball_l`) map onto UE5 Mannequin closely enough that one
> Skeleton asset serves every mob, so animations retarget without the IK Retargeter.
> The project's legacy 21-bone rigs (`spine`, `chest`, `forearm_l`, …) are
> deprecated: each one creates a separate UE Skeleton and cannot share animation.
> New mobs must be rigged with `char.mpfb_create(rig="game_engine")`.

### 1.4 Asset packs (CC0)

Skins, eyes, teeth, clothes, poses are separate downloads. **The MakeHuman
system assets pack is installed** (2026-11-13): 267 MB, CC0, unpacked into
`<EXTENSIONS>/.user/user_default/mpfb/data`. `AssetService.system_assets_pack_is_installed()`
returns true and 23 skin materials are registered.

Install script (the `target_dir` argument is mandatory and undocumented):

```python
AssetService = dyn("mpfb.services.assetservice", "AssetService")
LocationService = dyn("mpfb.services.locationservice", "LocationService")
AssetService.fix_and_extract_asset_pack_zip(zip_path, LocationService.get_user_data())
AssetService.rescan_pack_metadata(); AssetService.update_all_asset_lists()
AssetService.system_assets_pack_is_installed()   # -> True
```

**Download the primary mirror** `files.makehumancommunity.org` (11 MB/s).
`files2.makehumancommunity.org` is a quota-throttled secondary and ran at
3.6 MB/min — 267 MB would take an hour.

Without the pack, `create_v2_skin` / `create_makeskin_material` **fail their poll**
(`context is incorrect`) — that is the "no assets installed" symptom, not a bug.
With it they return `FINISHED`.

---

## 2. Topology

### 2.1 Rules

- **Loops follow motion.** Rings around elbows, knees, mouth, eyes, shoulders.
  A loop perpendicular to a bend is what produces pinching, and no polygon count
  fixes it.
- **Three loops minimum through a joint** for a round fold instead of a facet.
- **Poles** (3- or 5-valence vertices) are unavoidable; push them to flat,
  low-motion areas — never on a joint crease or the front of an elbow.
- **Density follows curvature**, not a uniform grid. Tight at joints and face,
  loose on back and thighs.
- **Quads for anything that deforms**; triangles only where forced.

### 2.2 Budgets

| Asset class | Tris | Notes |
|---|---|---|
| This project's legacy mob parts | 15.5k total, 20–96 per part | boxed props, no deformation rig |
| Our MPFB zombie | 36.9k | 1 texture set, fine for a hero mob |
| Garment shell | 2–6k | above that, decimate |

### 2.3 What we hit

- **[verified here]** Voxel remesh + smoothing destroys anatomy: a 1.65 m body
  at 10 mm voxels produced 49.5k tris of lumpy wax. It cannot substitute for a
  topological base. Use MPFB.
- **[verified here]** QuadriFlow **discards all UV layers and all sculpt detail**.
  Never run it after unwrapping; if you must, re-unwrap and re-bake.

---

## 3. UVs

### 3.1 Numbers

| Use | Density |
|---|---|
| Environment | 200 px/m |
| Character body | 1500 px/m |
| Character head (close-up) | 3400 px/m |
| Our zombie at 1024² | 463 px/m — **below character spec**, needs 2K or 4K |

Character budgets are usually expressed as a **texture set size** (2048 px is
the long-standing AAA norm, 4096 for heroes/cinematics), not as a density.

### 3.2 Rules

- Consistency beats absolute value: uniform density reads better than mixed.
- Padding between islands: 4–8 px at 512, 8–16 px at 2K. BC/DXT compresses in
  4×4 blocks — do not hug island edges.
- **Hard edges must have UV seams** or the bake shows artifacts.
- Overlap only deliberately (mirrored halves, stacked bolts); expect normal-map
  handedness issues on mirrored halves.
- **UDIM is for film**, not real-time. Use multiple texture sets instead.
- Order matters: **sculpt → remesh → unwrap → bake**. Unwrapping before a remesh
  invalidates every UV.

### 3.3 What we hit

- **[verified here]** Smart Project at 66° produced 168–185 islands on a
  hard-surface body (every 90° corner splits). Fine for a prop, wasteful for a
  character — mark seams manually on the deformable body.
- **[verified here]** Measuring UV area against world area is a reliable
  texel-density check; `char.topology_report` does exactly that.

---

## 4. Baking

- Bake **from high-poly to low-poly**, with matching pivots and overlapping
  positions, or the projection misses.
- Low-poly edges should be **soft**; normal data comes from the high-poly.
- Use a cage or `cage_extrusion` + `max_ray_distance` when the high-poly has
  deep cavities (ribs, folds) or rays hit the wrong surface.
- Inspect the bake **under a rotating light**, not as a flat image.
- Our `modeling.bake_high_to_low` skill sets the image, the active bake node,
  Cycles, selected-to-active and the margin, and saves the PNG. It raises
  `no_uv_map` when the low-poly has none (QuadriFlow will eat them).

Channel packing used by both UE and Unity:

| Texture | R | G | B | Colour space |
|---|---|---|---|---|
| Base colour | albedo | | | sRGB |
| Normal (tangent, Y+) | X | Y | Z | Linear |
| ORM | AO | Roughness | Metallic | Linear |
| Height / mask | | | | Linear |

**DirectX vs OpenGL normals**: UE and Unity both expect Y+ (OpenGL-style); a DX
map needs green inverted. Our `material.auto_assign` does this with a
`ShaderNodeVectorMath` multiply of (1, −1, 1).

---

## 5. Texturing

- Base colour must **not** contain baked lighting; keep it albedo-only.
- Drive gore and dirt with masks (cavity via `Pointiness`, noise, texture
  decals), so they survive a rebake.
- Non-colour maps must have `colorspace_settings.name = "Non-Color"`.
  **[verified here]** Forgetting this is the single most common "why is my
  roughness glowing" bug.
- Sparse, irregular masks beat uniform patterns. **[verified here]** A Voronoi
  `DISTANCE_TO_EDGE` network at scale 14 read as a giraffe pattern; the fix was
  a tight ramp (0–0.012) or dropping the veins entirely.

---

## 6. Rigging

- **Server-authoritative, code-moved mobs → in-place animations.** Our C++ moves
  the actor; clips must not carry root motion.
- Skin weights: **≤ 4 influences per vertex** for UE default
  (`bUseUnlimitedBoneInfluences` permits more, at a cost). MPFB auto-weights
  produced 6 → we clamp with `vertex_group_limit_total(limit=4)` +
  `vertex_group_normalize_all`.
- Every vertex needs weight (`0 unweighted`), every bone that deforms needs
  vertices; non-deforming bones (root, helpers) are allowed to be weightless —
  document them.
- **Pose with swing-only rotations.** **[verified here]** Aiming a bone with
  `to_track_quat` discards roll and twists the torso; the fix is
  `cur.rotation_difference(target)` applied to the bone's world matrix.
  `char.pose_swing` implements this.

### 6.1 Retargeting reality

UE builds a `USkeleton` from the first skinned FBX imported and **matches bones
by name and hierarchy order**. A skeleton with different names cannot share
animations — it needs the IK Retargeter, and spine-chain length mismatches
(3 vs 5 bones) are a known failure mode.

---

## 7. Clothing

- Build garments **from the body surface** (duplicate the region, inflate,
  solidify) — this guarantees the fit.
- Do it in **rest pose**, then transfer weights from the nearest body vertex.
  `char.fit_cloth` wraps this.
- Tear with noise, not with manual face deletion; subdivide first so the tear
  edge is not stair-stepped.
- Keep garment triangles low (2–6k); decimate after solidify.
- A garment built against a bigger body will hang loose if the body is later
  shrunk. Either refit or accept the drape.

### 7.1 Making cloth actually simulate in UE

`char.cloth_report` is the gate. Requirements, all measured by it:

| Requirement | Why |
|---|---|
| **Single-sided** (boundary edges present, no Solidify shell) | the solver wants an open surface; a closed shell self-collides and jitters. Thickness is a *material* property (two-sided), not geometry |
| **Quad-dominant**, no n-gons | the sim's implicit solver needs regular connectivity |
| **Manifold** (no edge shared by >2 faces) | non-manifold edges are ignored or explode |
| **Edge length 0.2–2.5 cm**, median ~1 cm | below 2 mm the sim cost explodes, above ~5 cm it crumples coarsely |
| **Clearance from the body ≥ ~3 mm** | anything closer is pushed through the skin on frame 1 |
| **Skin weights present** | UE still needs the skinned pose for max-distance painting |

Workflow that works: pose the character **standing/rest** → build the garment on the
body surface → clean (weld, dissolve degenerates, triangulate n-gons) → transfer
weights → **then** pose the character. Building while posed bakes the pose into the
garment and the sim starts from a crumpled state.

In engine: import the garment as part of the skeletal mesh (or a second skeletal mesh
on the same skeleton), enable cloth on that section, paint max distances, and give
the material a two-sided flag.

---

### 7.2 Prefer MPFB's own garments over generated shells

With the clothes packs installed there are **107 `.mhclo` garments**. Apply them to
the body instead of generating shells:

```python
obj = HumanService.add_mhclo_asset(path, basemesh, asset_type="Clothes", subdiv_levels=1,
                                   material_type="MAKESKIN", set_up_rigging=True)
# -> object named "<body>.<asset>", parented to the rig, with ARMATURE + SUBSURF
```

They arrive fitted, skinned and materialled — 2,068 tris for a t-shirt, 392 for cargo
pants. Distress them afterwards (tear, displace, restain) rather than modelling from
scratch. Installed packs (2026-11-13): `makehuman_system_assets, skins01-03,
shirts01-02, pants01-02, shoes01-02`.

Licences: skins01-03, shirts01, pants01, shoes01 are **CC0**; shirts02, pants02,
shoes02 are **CC-BY** — attribution required if shipped. Track which pack each
shipped garment came from.

## 8. Engine export (UE 5.8)

`scene.export_fbx(preset="unreal")` applies:
`axis_forward=-Z`, `axis_up=Y`, `apply_scale_options=FBX_SCALE_ALL`,
`mesh_smooth_type=FACE`, `use_triangles=True`, `add_leaf_bones=False`,
`bake_space_transform=False`, `bake_anim=True`.

On import into UE: **Skeleton = None** (creates a new skeleton),
**Use T0 As Ref Pose**, **Import Meshes in Bone Hierarchy** off unless needed,
**Import Animations** on. A mesh stuck in T-pose after import = skeleton mismatch.

Verification that the FBX is not empty: count `AnimStack` occurrences in the
binary — one per take. **[verified here]** 8 clips produced 10 stacks
(8 takes + defaults); a failed export produced 1.

---

## 9. Traps verified in this project

| Trap | Symptom | Fix |
|---|---|---|
| `GeometryNodeWireframe` | node type undefined in 5.2 | Mesh to Curve → Curve to Mesh |
| Object socket → Geometry | silently empty geometry | route through `GeometryNodeObjectInfo` |
| `AnnotationStrokePoint.co` | 3D, not 2D | pad 2D input with z=0 |
| `AnnotationLayer.name` | attribute error | it is `.info` |
| Distribute Points on Faces | `distribution_method` missing | it is `distribute_method` |
| QuadriFlow | UVs and sculpt gone | re-unwrap, re-bake |
| Cloth on posed mesh | garment in the wrong place | build in rest pose |
| Procedural shader + FBX | untextured mesh in engine | bake maps |
| `to_track_quat` posing | twisted torso | swing-only rotation |
| MPFB skin operators | `poll() failed, context is incorrect` | install the CC0 asset packs |

---

## 10. Tooling

Everything reusable lives in `Tools/blender-mcp-skills/` (see its README) and is
callable through the MCP bridge:

```python
import blender_mcp_skills as sk
print(sk.mcp_call_json("char.fit_cloth", object="SM_Mob_Zombie", z_min=1.02, z_max=1.47))
```

Character-specific skills: `char.mpfb_create`, `char.mpfb_targets`,
`char.fit_cloth`, `char.transfer_weights`, `char.topology_report`,
`char.pose_swing`, `char.bake_pbr`.

Missing-tool policy: if a pipeline step has no skill, **write one** in
`Tools/blender-mcp-skills/blender_mcp_skills/`, register it with the `@skill`
decorator, reinstall with `install.py`, and verify with a `mcp_call_json`
round-trip before using it on an asset.

---

## 11. Measured audit of the current zombie (2026-11-13)

`char.topology_report(object="SM_Mob_Zombie", texture_size=2048)`:

| Metric | Value | Verdict |
|---|---|---|
| Tris | 36,972 | fine for a hero mob |
| Quads | 100.0% | good |
| Poles (valence ≠ 4) | 2,188 | high — expected with fingers/toes/face, but check none sit on joint creases |
| **Non-manifold edges** | **784** | **must be fixed** — breaks UE physics assets and clean bakes |
| Loose verts | 0 | good |
| UV maps | 1 (`UVMap`) | good |
| UV area ratio | 0.638 | acceptable |
| Texel density @2K | **767 px/m** | **below the 1500 px/m character spec** → needs 4K or manual seam packing |
| Max influences | **11** | **exceeds the UE default of 4** → run `vertex_group_limit_total(4)` |
| Unweighted verts | 0 | good |
| Vertex groups | 265 | MPFB face/helper bones; prune before export |
| Z min in rest | −0.027 m | feet sink below ground — offset before export |

None of this is visible in a render. Run the audit before calling an asset done.

### Target discovery (MPFB)

- `char.mpfb_targets(action="files")` walks the data dir: **1,258 target files** on this install.
- `action="list"` reads the curated `target.json`, which is only a **subset** — never use it to conclude a target does not exist.
- Breast/cup targets are a matrix: `breast/female-{age}-{muscle}-{weight}-{cup}-{firmness}.target.gz`,
  e.g. `female-averageaveragemuscle-averageweight-maxcup-maxfirmness.target.gz`. 220 match "cup".
  This is why generated humans carry `$md-...-maxcup-...` shape keys: they are macro targets
  applied at generation time, not hand edits.

### Posing caveat

`char.pose_swing(reset=True)` clears the whole pose, which is correct for authoring but
destroys an existing posed state in a working file. Save first, or pass `reset=False`.

---

## 12. Pre-flight checklist

- [ ] Base is MPFB (or another real anatomical mesh), not primitives
- [ ] Rest pose clean, `z_min = 0`, feet on ground, scale applied
- [ ] Quad-dominant, poles off joints, 3 loops through each bend
- [ ] Unwrapped after the last topology change; one UV set
- [ ] Texel density ≥ character spec (1500 px/m equivalent)
- [ ] Baked: base colour (sRGB) + normal (linear) + ORM (linear), inspected under rotating light
- [ ] Weights ≤ 4/vertex, 0 unweighted, non-deform bones documented
- [ ] Garments built in rest pose and skinned
- [ ] Clips at 30 fps, in-place, loop seam 0 mm
- [ ] FBX: 8 takes present, 0 ignored kwargs, skeleton + root exported
- [ ] Old assets removed only after the replacement exists

---

## Sources

- MPFB scripting API: `github.com/makehumancommunity/mpfb2/script_samples/`,
  `docs/services/humanservice.md`, `docs/services/targetservice.md`
- MPFB rig/weights format: `docs/fileformats/rig.md`, `docs/entities/rigging/*`
- MakeHuman default rig JSON: `makehuman/data/rigs/default.mhskel`
- UE5 skeletons and retargeting: `dev.epicgames.com/documentation/unreal-engine/skeletons-in-unreal-engine`
- UE FBX import options: `.../fbx-import-options-reference-in-unreal-engine`
- Texel density and packing: `github.com/ProkStudio/skills/.../texel-density-and-packing.md`
- Topology and poles: `immersion-3d.com/tech/edge-flow-topology-for-animation`,
  `github.com/73K-Y/3D-Workflow-Pipeline/TOPOLOGY_REFERENCE.md`
- Bake ordering: `neta.art/explore/guide/blender-uv-unwrap`, Frozenbyte asset wiki
