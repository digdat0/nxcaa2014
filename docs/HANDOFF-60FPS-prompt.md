**Start with the [independent review handoff after Build 15](HANDOFF-BUILD14-REVIEW.md).** The material below is historical.

Your goal is 60 fps in live gameplay for the Nintendo Switch port of NCAA Football 14 (Xbox 360, statically
recompiled with ReXGlue, drawn by the Renut renderer on deko3d). It plays today at about 30-42 fps with the CPU at
1020 MHz and the GPU at 460.8 MHz. 60 fps means each frame fits in 16.7 ms, held through real plays, not only on
average or in menus.

The project is in `E:\xbox360\NCAA14\ncaa-base987`. Start with [Build 15](NCAA-build15.md) and [measured results](NCAA-performance.md), then `docs\NCAA 2014-notes.md`
and `docs\NCAA 2014-progress.md`. Console logs are in `E:\NXCAA2014LOGS`.

Your task is a review and a proposal. Evaluate the current state and work out which larger architectural and technical
approaches could get this game to 60 fps. Think beyond tuning what is already there: question how the recompiled code,
the runtime, the threading, the renderer and the way the game's frame is reproduced are put together, and be willing to
propose replacing parts of them.

- Treat the earlier conclusions as claims to check, not as facts. Some have already turned out wrong or incomplete.
  Verify what your plan depends on against the logs, the code, the binary and captures.
- Establish where the time of a frame actually goes and what each limit is, on the GPU and on the CPU, before you rank
  anything. Say what is still unknown and what is the cheapest measurement that would settle it.
- For each approach give: the mechanism, the evidence for it, the expected gain in milliseconds per frame and how
  sure you are, the effort, the risk to correctness and to the picture, and how to prove or disprove it early.
- Then give a plan: what to do in which order, what each stage should reach, and what result would make you change
  course. Show whether the gains add up to 16.7 ms. If you conclude 60 fps cannot be reached within the rules, say so
  plainly, show why, and say what could be reached and which rule would have to change to do better.

Rules from the owner: the picture stays pixel-identical by default, and anything that changes it is a separate setting
for the owner to decide (propose it if you think it is needed, and label it). Lowering the resolution has been
rejected. The console decides performance; the PC and the emulator are only proxies. Do not change code, run builds,
run the emulator or touch the console until the owner approves your plan. Commit or push nothing. The remaining rules
are in section 7 of the handoff document.

Write your report to `docs\REVIEW-60FPS.md`.
