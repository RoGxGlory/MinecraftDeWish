# Character Pipeline — agent summary

Full document: `Docs/character-production/PIPELINE.md`. Read it before touching
`SM_Mob_*` / `SK_Mob_*`. This file exists so agents that only load `.opencode/docs/`
still get the rules.

## Non-negotiables

1. **Bases come from MPFB**, never from primitives. `Tools/blender-mcp-skills` exposes
   `char.mpfb_create` and `char.mpfb_targets`.
2. **Order is sculpt → remesh → unwrap → bake.** Unwrapping before a topology change
   invalidates the UVs; QuadriFlow wipes both UVs and sculpt detail.
3. **Bake before export.** Procedural shaders do not survive FBX; UE sees an untextured mesh.
4. **Build garments in rest pose**, then transfer weights (`char.fit_cloth`).
   Building on a posed mesh puts clothing in the wrong place.
5. **Pose with swing-only rotations** (`char.pose_swing`). `to_track_quat` discards roll
   and twists the torso.
6. **In-place animation.** The C++ moves mobs; clips carry no root motion.
7. **≤ 4 skin influences per vertex**, zero unweighted vertices, non-deforming bones documented.
8. **Do not delete an old asset before its replacement exists.**

## Budgets

- Character body 20–40k tris, 1500 px/m texel density (a 1.65 m body needs 2K–4K).
- Garment 2–6k tris after solidify + decimate.
- Textures: base colour sRGB, normal linear (Y+), ORM linear (R=AO, G=Roughness, B=Metallic).

## Rig standard

**Use MPFB's `game_engine` rig** (`root, pelvis, spine_01..03, clavicle_l, upperarm_l,
lowerarm_l, hand_l, thigh_l, calf_l, foot_l, ball_l`). It matches UE5 Mannequin naming
closely enough to retarget cleanly, so one skeleton serves every mob.

Do not introduce new ad-hoc skeletons. The legacy 21-bone `root/pelvis/spine/chest/...`
rigs are deprecated — they create a separate UE Skeleton per mesh and cannot share
animations without the IK Retargeter.

## Missing tools

If a pipeline step has no skill: write it in
`Tools/blender-mcp-skills/blender_mcp_skills/`, decorate with `@skill`, re-run `install.py`,
and verify with `sk.mcp_call_json(...)` before using it on an asset.
