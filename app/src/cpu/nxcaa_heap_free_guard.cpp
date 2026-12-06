// nxcaa2014: quit-to-menu crash "guest read of 0x79AA35C5" in the title's RtlFreeHeap.
//
// THE GAME
//   sub_824B9228 is the statically linked RtlFreeHeap (r3 heap, r4 flags, r5 block). It reads the block header's
//   flag byte at block-16+5. On the console, a free of a block that was never allocated by the title's heap during
//   a drill/game teardown is evidently harmless; here the pointer (0x79AA35D0, inside the 0x70000000-0x7EFFFFFF
//   range this port keeps for thread stacks, never allocated: the heap history shows no call near it) is not
//   mapped, so the read faults and the process ends.
//
// THE GUARD
//   When the block's header is not readable host memory (nothing is committed there, so it cannot be a block the
//   game allocated), the free is skipped and TRUE is returned. A real block is always mapped, so every other free
//   runs the game's code unchanged. Logged once per distinct pointer (first 16).
//   Off with nxcaa_heap_free_guard = false (A/B).

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

#include <atomic>

extern "C" bool RexGuestReadable(const uint8_t* virtual_membase, uint32_t address);

REXCVAR_DEFINE_BOOL(nxcaa_heap_free_guard, true, "NCAA/Fixes",
                    "Skip the title's heap free (sub_824B9228) of a block whose header is not mapped memory "
                    "(quit-to-menu crash, read of guest 0x79AA35C5)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_824B9228);
REX_HOOK_RAW(sub_824B9228) {
  const uint32_t block = ctx.r5.u32;
  if (REXCVAR_GET(nxcaa_heap_free_guard) && block >= 0x10000 && !RexGuestReadable(base, block - 16 + 5)) {
    static std::atomic<uint32_t> skipped{0};
    const uint32_t n = skipped.fetch_add(1, std::memory_order_relaxed);
    if (n < 16) {
      REXLOG_WARN("[nxcaa_heap_free_guard] free of unmapped block {:08X} (heap {:08X}, flags {:X}) skipped, #{}", block,
                  ctx.r3.u32, ctx.r4.u32, n + 1);
    }
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_824B9228(ctx, base);
}
