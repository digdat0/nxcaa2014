// Builds without Renut's renderer (BANJO_RENUT_RENDERER=OFF: the first boot with the emulated GPU) leave out
// display_sync.cpp and perf/frame_stats.cpp, which need the renderer. These are what the kept files call: no display
// pacing (the frame limiter keeps its own timer) and no pacing figures.
#include "renut_engine/display_sync.h"
#include "renut_engine/perf/frame_stats.h"

namespace banjo::display_sync {
void Start() {}
uint64_t NextRelease(uint64_t, uint64_t, uint64_t, bool *anchored) {
  *anchored = false;
  return 0;
}
void NoteRelease(uint64_t, bool) {}
bool QueueDrainOn() { return false; }
bool FramePacingOn() { return false; }
void WaitForFrameStart() {}
bool TakeHold() { return false; }
}  // namespace banjo::display_sync

namespace renut::frame_stats {
void OnGameThreadWait(double, int) {}
PacingSnapshot GetPacingSnapshot() { return {}; }
}  // namespace renut::frame_stats
