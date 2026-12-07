# Horror Asset Pipeline — session handoff

**Read this before touching `F:\Dev\HorrorAssetPipeline\` or the Hunyuan/ComfyUI setup.**
Full detail: `F:\Dev\HorrorAssetPipeline\HANDOFF.md`

## What exists and works

```
ComfyUI (F:\AIs\Comfy-Desktop\ComfyUI-Installs\ComfyUI (1)\ComfyUI)
  └ Hunyuan3D-2.1 → .glb image-to-3D, local, zero cost, ~4 min/run on 4070 Ti
HorrorAssetPipeline\
  ├ 02_raw_modules/   .glb inputs
  ├ 04_ue5_exports/   SM_*.fbx (UE-compliant, verified)
  ├ 05_workflows/     image_to_3d_horror_module.json
  └ scripts/assemble_horror_cluster.py   import → tendrils → membranes → budget → FBX
```

Proven: coral reference → `.glb` (1.0M tris) → assembler → 45k tris → `SM_HorrorCluster_Test.fbx`.

## Non-obvious things that cost hours — do not rediscover

1. **`from_single_file()` has its safetensors branch commented out.** It only
   reads nested `.ckpt` = `{"conditioner","model","vae"}`. Convert flat
   safetensors before use. This looked like three different bugs.
2. **Upstream `requirements.txt` is incomplete.** Also needs `omegaconf`,
   `rembg`, `onnxruntime`, `timm`, `plyfile`. Full pinned list in
   `requirements-hunyuan3d.txt`.
3. **`custom_rasterizer` has no cp313 wheel** → texture/paint nodes cannot run.
   Shape only; materials are authored in Blender. Do not chase this.
4. **Normalise imports by `max(dimensions)`, not height.** Flat modules have a
   tiny Z and explode to kilometres.
5. **C: has ~3 GB free.** All downloads/caches go to `D:` or `F:` (`--cache-dir D:\pipcache`).
6. **Hunyuan output is ~1M tris.** Always run the budget pass; target 45k.

## The one thing still broken

**Membranes are wrong by construction.** They are built between two random
surface points, so they collapse onto the surface or jut out as flat planes.
The references (Still Wakes The Deep) show they are **sails spanning two
adjacent tendrils, following their arc**, with veins as texture, not geometry.

Fix = refactor `add_tendrils` to return its spline point arrays, then build
membranes by bridging two adjacent tendrils' centerlines offset by their radii.
Also: tendril bevel 0.05–0.09 (currently 0.022 — reads as scratches), 6–10 per
cluster.

## Reference material

Still Wakes The Deep reference images are **files on disk**, in
`F:\Dev\HorrorAssetPipeline\01_concepts\`. Chat attachments are *not* persisted —
if you can only see a reference in the conversation, it is not available to the
pipeline and must be re-saved to `01_concepts/` before use.

## Rules

- **When something fails, read `F:\Dev\HorrorAssetPipeline\TROUBLESHOOTING-LOG.md`
  first.** It records which hypotheses were already tested and disproven — the
  `KeyError: 'model'` chain, the dependency cascade, the membrane dead ends, the
  1000× scale bug. Re-testing those costs hours.
- Verify with a render before claiming anything works. Screenshot, then look.
- Render with `scripts/render_preview.py`, never inline lighting code — it owns the
  rig and hides stray lamps. A white render is usually an unlinked Material Output
  or a leftover lamp, not exposure (see T9).
- **Matching a reference image?** Follow the phase order in
  `.opencode/skills/references/reference-image-match.md` and, critically, its gap
  priority: camera/framing → silhouette → flatness → materials → lighting →
  features → micro-detail. That ordering is the fix for the eight wasted passes
  described in T10/T11. Judge with `visual-match-checklist` *and*
  `compare_stats.py` (numeric tone match).
- 95 vendored Blender skills live in `.opencode/skills/` (third-party, MIT). They are
  NOT our conventions — read `.opencode/docs/blender-skills-review.md` before
  following one. `blender-director` must not be used as an orchestrator.
- **These clusters are decorative environment assets, not characters.** Judge them
  at gameplay distance (eye height, 4–9 m), never by close-up beauty. Budgets per
  `.opencode/skills/references/polycount-budgets.md`: standard prop 5–15k tris,
  background 0.5–5k. `scripts/lod_builder.py` builds the chain; LOD1 at 8.9k is
  visually identical to the 273k source at 9 m, so the close-up detail never
  renders in play. Do not spend effort on micro-detail below LOD0.
- Never report success from a script's return value alone.
- Membranes/tendrils are only meaningful with 2+ modules or a real gap.
- Keep `assemble_horror_cluster.py` importable: test `python -m py_compile` after edits.
