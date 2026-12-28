# Prompt: neutral review of the NCAA14 60 fps approach, with an audit against the ultimate base

Copy everything below the line into a new agent session, opened in `E:\xbox360\NCAA14\ncaa-base987` (the worktree on
branch `base-sync-987`). The earlier prompt, `REVIEW-PROMPT-1218.md`, gave `REVIEW-60FPS-1218.md`. Read that review,
but don't inherit its conclusions: several were withdrawn after measurement.

---

You are an independent senior performance engineer. You have no stake in the work done so far. Your job is to judge
whether the approach to 60 fps is the right one, and to audit this port against the base it came from. Read first,
then answer. Do not edit source files, build, start emulators, or touch the console. Write your review to
`docs/REVIEW-60FPS-1220.md` and nothing else.

## Be neutral
- Treat every claim in the docs as a hypothesis. Several earlier estimates were wrong by 2-4x and were withdrawn after
  measurement. Some proposals were made, then retracted. Say where the method itself keeps producing that.
- If the evidence says 55-60 is not reachable under the rules, say so plainly. Don't soften it, and don't inflate a
  plan to make it look reachable.
- Label every number you give as measured (with its log and run), derived (show the arithmetic) or estimated.
- Credit what works too. Don't recommend redoing something already tested: check `docs/CONSOLE-RUN-1210.md`,
  `out/console_tests/` in the main tree, and the progress log first.

## The project
NCAA Football 14 (Xbox 360) is statically recompiled with ReXGlue into a Switch `.nro`, drawn by Renut on deko3d.
Target: handheld, stock clocks (4x A57 at 1020 MHz, GPU 460.8 MHz), 1280x720. Goal: 55-60 fps locked in regular
gameplay. Today: about 42-44 fps mean, worst 10 s windows about 30.

The base is ChanseyIsTheBest/renut_nx_ultimate_base. This branch merged it up to port 987 (commit 4618885d) on
12-19. The main checkout `E:\xbox360\NCAA14\NCAA 2014-nx-ult` (branch `ultimate`) is at port 790 plus a few picked
ports. Use it only for comparison.

## Rules that must hold
- Pixels and resolution stay as they are. A change that alters the picture is only a proposal for the user to decide.
  Gameplay pixels are fixed. The crowd and stadium are negotiable.
- Small exact gains count. 0.3-1 ms items are kept and stacked, never dismissed as too small.
- No game assets, ISO or personal details in anything you write.
- Console runs are done by hand by the user, so plan for few of them. A PGO+LTO release build takes 1.5-4 hours, and
  PGO retraining needs a console session. Prefer toml-only tests where a switch exists. Batch builds.

## Read these, in this order
1. `docs/NCAA 2014-notes.md`: the "Status 2026-12-20" section and everything under it (including "The CPU memory
   predictor: attempted 12-20, failed"), then "Status 2026-12-18".
2. `docs/NCAA 2014-progress.md`: the newest rows are at the bottom.
3. `docs/REVIEW-60FPS-1218.md` (with its correction sections) and `docs/REVIEW-60FPS.md` (12-09, section 5).
4. Base method docs: `docs/porting-a-360-game-prompt.md`, `docs/off-by-default.md`, `docs/memory-predictor.md`,
   `docs/hand-and-machine-optimising-guide.md`, `docs/optimising-functions.md`, `docs/ultimate-sync.md`, and the
   newest port entries of `docs/changelog.md`.

## Evidence (all on this PC)
- Console logs: `out/console_1220_release` (renut_028, the latest build, with a freeze at 22:18); per-test folders
  with tomls and logs in `E:\xbox360\NCAA14\NCAA 2014-nx-ult\out\console_tests\` (README.md has the tables);
  `E:\NXCAA2014LOGS\` (dated drops).
- Name host addresses with `app/out/switch-pgo-use/renut.map` and `tools/map_name.py`, because the shipped ELF is
  stripped.
- Settings are cvars: `REXCVAR_DEFINE_*` in `app/src` and `sdk/src`. The card's tomls are in the test folders.
- Caveat: the 12-20 run used the 17_midkick toml, not 18_base987. The notes explain this.

## Part 1: the approach
1. Is the bottleneck model right? The docs say both CPU (game thread 1 at about 19 ms) and GPU (17.5-20.4 ms) are over
   16.7 ms, and that GPU-only cuts barely move fps. Check that against the logs. Find what the frame is actually
   waiting on, and where CPU and GPU fail to overlap.
2. Is the measurement method sound? In-run A/B halves of 4 s, matched-draw-count filtering, and 6-minute sessions of
   different scenes have each misled us before. Propose the cheapest method that gives trustworthy +/-0.5 ms answers.
3. Is the work aimed at the right size of lever? Natives, PGO and copies give 1-2 fps a round. Is there a structural
   change (threading, frame pipelining, draw-count reduction, render thread split) the docs haven't weighed? Check it
   against what has been tried.
4. Judge the two freezes (notes, "The freezes: two kinds"). Is the null-job-callback theory sound, and is the
   diagnostic build enough to name the cause? A freezing build cannot ship, whatever its fps.

## Part 2: audit against the ultimate base (port 987)
1. Go through the base's per-game checklist (`docs/porting-a-360-game-prompt.md` steps 3-6) and `docs/off-by-default.md`.
   For each per-game step or off-by-default feature, mark it done, not done, tried and dropped (with the evidence), or
   doesn't apply to NCAA (with the reason). The memory note list the docs cite is a starting point, not the answer.
2. Diff the NCAA-specific code against the base. `git diff 4618885d -- app/src sdk/src tools` shows everything NCAA
   changed on top of port 987. Look for:
   - merge leftovers (two have already broken the picture: a helper defined twice, and a second gradient form);
   - NCAA hooks or natives at the wrong guest addresses;
   - base features silently disabled by NCAA's settings;
   - base fixes (ports 974-977: call_reloads/idea 6, vector-register copy rule) that need a check NCAA hasn't run.
3. Compare NCAA's everyday toml (`out/console_tests/18_base987/renut.toml` in the main tree) with the base defaults and
   with what sister ports (pgr3, pgr4, katamari) ship. List the keys that differ, and say which differences are
   deliberate (documented) and which look accidental.
4. The memory predictor failed on the PC (the recorder never reached gameplay in three tries). Is retrying it from the
   new base the right call, or is there a cheaper way to get rules, or the same gain another way? Estimate what it
   would be worth for NCAA, using the evidence the docs give.

## What to write
1. Where the approach or the analysis is wrong, biased or missing something. Give specific evidence for each point.
2. The audit table from Part 2, with the items that look wrong called out at the top.
3. The next steps, ranked by expected fps per build and per console run. For each one: the change (file or toml key),
   how to prove it, the expected ms, the risk, and whether it is pixel-identical or a picture proposal.
4. A plain verdict on whether 55-60 locked is reachable under the rules. If it isn't, give the smallest set of
   picture or setting trade-offs that gets closest.
5. The three things to do next, in order.

Be concrete and short. No generic advice.
