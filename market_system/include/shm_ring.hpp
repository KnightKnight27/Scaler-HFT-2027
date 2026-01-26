#pragma once

#include <atomic>
#include <cstdint>
#include <cstddef>
#include <string>
#include <cassert>

namespace market_system {

// Must be power of two
static constexpr size_t DEFAULT_CAPACITY = 1 << 16;

// ===== SHM MESSAGE =====
// Keep this SMALL — this is the hot path
struct alignas(64) Quote {
  uint64_t send_tsc;   // producer timestamp (cycles)
  float bid;
  float ask;
};

// ===== SHM RING HEADER =====
struct alignas(64) RingHeader {
  uint64_t magic;
  uint32_t version;
  uint32_t reserved;
  std::atomic<uint64_t> write_idx;
  char pad1[64];
  std::atomic<uint64_t> read_idx;
  char pad2[64];
  uint64_t capacity;
};

// ===== SPSC SHM RING =====
class SHMRing {
public:
  SHMRing(const std::string& name, size_t capacity = DEFAULT_CAPACITY);
  ~SHMRing();

  // Producer
  bool push(const Quote& q);

  // Consumer
  bool pop(Quote& out);

private:
  std::string shm_name_;
  size_t capacity_;
  char* base_{nullptr};
  RingHeader* header_{nullptr};
  Quote* buffer_{nullptr};
  int fd_{-1};
  size_t total_size_{0};
};

} // namespace market_system