#pragma once
#include <atomic>
#include <cstdint>

// The guest writes directly into a leased slot. Slot zero means the normal
// scratch-and-copy path. Only the last CPU consumer can return a slot.
namespace ncaa_vertices {
constexpr unsigned slots = 512, stride = 2048;
struct Pool {
  std::atomic<bool> busy[slots]{};
  unsigned tryTake(unsigned &cursor, unsigned bytes) {
    if (!bytes || bytes > stride) return 0;
    const auto i = cursor++ % slots;
    return busy[i].exchange(true, std::memory_order_acquire) ? 0 : i + 1;
  }
  void give(unsigned id) {
    if (id) busy[id - 1].store(false, std::memory_order_release);
  }
};
inline Pool pool;
}
