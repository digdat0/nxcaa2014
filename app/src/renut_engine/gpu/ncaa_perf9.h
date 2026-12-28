#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace ncaa9 {
// Retained across pooled runs. CaptureBuffers inserts each VA once and
// finishes construction before any replay can read the entries.
template<class T> class Recordings {
  using Item = std::pair<uint32_t, std::shared_ptr<T>>;
  std::vector<Item> items;
  // VA index for nested replays. Verify both the index and key, even
  // after reuse. Collisions use the original ordered lookup.
  unsigned index[32]{};
  static unsigned slot(uint32_t va) { return (va*0x9e3779b9u)>>27; }
public:
  auto begin() const { return items.begin(); }
  auto end() const { return items.end(); }
  auto size() const { return items.size(); }
  auto find(uint32_t va) const {
    if (items.size() > 4) {
      const unsigned i=index[slot(va)];
      if (i < items.size() && items[i].first == va) return begin()+i;
    }
    auto it = begin();
    while (it != end() && it->first != va) ++it;
    return it;
  }
  bool contains(uint32_t va) const { return find(va) != end(); }
  void emplace(uint32_t va, const std::shared_ptr<T>& buffer) {
    index[slot(va)] = unsigned(items.size());
    items.emplace_back(va,buffer);
  }
  void clear() { items.clear(); }
};

// The held UBO is current. Only cut whole unchanged 16-byte registers
// at either end, preserving any holes as one contiguous push.
struct Span { unsigned offset, bytes; };
inline Span changed(const uint8_t *held, const uint8_t *now, unsigned at, unsigned end) {
  while (at < end && !std::memcmp(held + at, now + at, 16)) at += 16;
  while (end > at + 16 && !std::memcmp(held + end - 16, now + end - 16, 16)) end -= 16;
  return {at,end-at};
}

// Reserve a maximum-sized packet, then finalize its actual extent before
// handing it to the worker. No other emission may intervene.
template<class Cursor>
inline void finish(Cursor& c, uint8_t* payload, unsigned bytes, uint16_t opcode) {
  auto *start = payload - 8;
  c.wp = bytes ? payload + bytes : start;
  if (bytes) {
    const uint64_t head = uint64_t(opcode) | (uint64_t(bytes + 8) << 32);
    std::memcpy(start,&head,8);
  } else --c.commands;
  c.due = c.wp >= c.publish_at || c.commands >= c.publish_commands;
}
}
