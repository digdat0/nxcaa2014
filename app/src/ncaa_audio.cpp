// NCAA 2014-nx (2026-12-05, the user's report: "audio stutters badly").
//
// XAudio2's two engine threads mix each 256-sample frame while the render driver's callback waits for them: the
// supervisor (starts at 0x83036DA8) and its peon (0x83036E08). The base gives XAudio's engine threads a priority above
// the game's (cpu/banjo_xaudio_native.cpp, banjo_system_core_mixer_priority), but by the addresses of another title.
// Without it here, both ran at the game threads' 0x3B on three full cores, and a frame woke them only to wait behind a
// game thread's time slice: in the console profile of 2026-12-05 about one audio request in nine found nothing queued.
//
// Their priority only; their cores are left as they are. The game's own mixer (the thread that kicks the XMA contexts)
// is raised by the SDK: audio_xma_kicker_priority.

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ppc/context.h>

REXCVAR_DEFINE_BOOL(ncaa_xaudio_priority, true, "NCAA",
                    "Switch: XAudio's two engine threads at banjo_system_core_mixer_priority (0x2D), above the game "
                    "threads. Sound only; false: at the game threads' priority")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if REX_PLATFORM_SWITCH
extern "C" bool RexSwitchRaiseCurrentThreadPriority(int priority);
extern "C" int RexSwitchSystemCoreMixerPriority(void);
#endif

namespace {

void RaiseXaudioThread(const char* which) {
#if REX_PLATFORM_SWITCH
  if (!REXCVAR_GET(ncaa_xaudio_priority)) return;
  const int priority = RexSwitchSystemCoreMixerPriority();
  if (priority >= 0 && RexSwitchRaiseCurrentThreadPriority(priority))
    REXLOG_INFO("[ncaa] XAudio {} thread at priority 0x{:X} (ncaa_xaudio_priority)", which, priority);
#else
  (void)which;
#endif
}

}  // namespace

REX_EXTERN(__imp__sub_83036DA8);
REX_EXTERN(__imp__sub_83036E08);

REX_HOOK_RAW(sub_83036DA8) {
  RaiseXaudioThread("supervisor");
  __imp__sub_83036DA8(ctx, base);
}

REX_HOOK_RAW(sub_83036E08) {
  RaiseXaudioThread("peon");
  __imp__sub_83036E08(ctx, base);
}
