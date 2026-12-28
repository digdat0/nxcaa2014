# The ultimate base this port is at

**NCAA Switch update, December 24, 2026.** The active tree remains `ncaa-base987` on base 987. Keep the Build 15 generation pass after Build 14 and before the pool guards when rebasing. Preserve the CPU predictor, simulation priority and original Test C. See [Build 15 verification and playtest](NCAA-build15.md).

## Branch `base-sync-987` (worktree `E:\xbox360\NCAA14\ncaa-base987`), 2026-12-19

- Base: ChanseyIsTheBest/renut_nx_ultimate_base main, commit 4618885d ("Ports 985-987"), remote `base`.
- History: b42baac8 holds the uncommitted 12-18/19 work, cb9b00cb merges base/main (ports 791-987, 29 conflicts),
  0b88cf35 empties the Katamari-only lists (`banjo_hot_opt.inc`, `prefetch_ab.txt`), and c96a20e1 has the recorder's
  per-site allocation fix. Never pushed.
- Conflict choices:
  - NCAA's lists, natives and diagnostics are kept.
  - The AddRef/Release hooks use port 950's fast form at NCAA's addresses.
  - The tools keep NCAA's additions.
  - The shader translator keeps NCAA's jersey-number gradient text. The base's gradient form (port 890/916) is off
    unless `RENUT_RECOMP_REG_GRADIENTS=1`, because it may shift pixels.
- Leftovers fixed after the merge:
  - `tfetch2DGrad` was defined twice and "Grad" was added twice in the translator, which made every PC shader fail
    and the picture white.
  - NCAA's in-run A/B numbers 731/732/733 collided with the base's, so NCAA's are now 901/902/903.
  - The worktree's PC build needs `out/glslang` (a junction to the main tree) and `RENUT_SHADER_DUMP_DIR =
    out/renut_shader_dump`.
- Base features this sync brings that NCAA has not used yet:
  - the predictor and run-ahead tools (no NCAA rules);
  - 105 library-native matches (31 exact; memcpy and the state flush are wired);
  - the threading keys (two staged in the 18_base987 toml);
  - the PC check of call_reloads (idea 6, ports 975-977): not run;
  - the pwl_exact gamma pass and LSFG frame generation, both picture changes for the user.
- After this sync: PGO was retrained on the worktree (12-20), because GCC matches the profile by path. The shader
  package uses the main tree's Dec-10 `shader_cache_switch.cpp` and the card's `deko3d_glsl.bin`.

## Branch `ultimate` (main checkout), before

- Base 4e6a2970 (port 662) merged by 6f95d61b. Later it reached port 790, with 794-795, 860, 891, 892 and 904 picked.
- First merge method: the port's first commit (41fdb5a4) was the base at port 393. Commit 522ef45f gives it that base
  commit as a second parent, and 6f95d61b merges with `git merge -X renormalize`.

## Next sync

`git fetch base main`, then `git merge -X renormalize <commit>` on base-sync-987 (common ancestor 4618885d). After
each sync, run codegen and post_codegen again (about 2 hours), rebuild the shader package and the DKSH cache when the
tag or the translator changes, and retrain PGO before comparing fps.
