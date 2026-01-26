#pragma once
// Lock-free SPSC ring buffer over mmap shared memory
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>

namespace market_system {

static constexpr size_t CACHE_LINE_SIZE = 64;  // x86_64 cache line
static constexpr size_t DEFAULT_CAPACITY = 1 << 16;  // 65536 slots
static constexpr size_t INSTRUMENT_LEN = 16;

// Market quote (32 bytes, half cache line)
struct alignas(32) Quote {
    uint64_t send_tsc;
    float bid;
    float ask;
    char instrument[INSTRUMENT_LEN];

    template<size_t N>
    void set_instrument(const char (&sym)[N]) {
        static_assert(N <= INSTRUMENT_LEN, "Instrument too long");
        std::memcpy(instrument, sym, N);
    }
};

// Ring header with cache-line padding to prevent false sharing
struct alignas(CACHE_LINE_SIZE) RingHeader {
    uint64_t magic;
    uint64_t capacity;
    char pad1[CACHE_LINE_SIZE - 16];
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> write_idx;
    char pad2[CACHE_LINE_SIZE - sizeof(std::atomic<uint64_t>)];
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> read_idx;
    char pad3[CACHE_LINE_SIZE - sizeof(std::atomic<uint64_t>)];
};

// SPSC ring using mmap shared memory
class SHMRing {
public:
    explicit SHMRing(const std::string& name, size_t capacity = DEFAULT_CAPACITY);
    ~SHMRing();

    SHMRing(const SHMRing&) = delete;
    SHMRing& operator=(const SHMRing&) = delete;

    bool push(const Quote& q);
    bool pop(Quote& out);
    size_t capacity() const { return capacity_; }

private:
    std::string shm_name_;
    size_t capacity_;
    size_t mask_;
    int fd_ = -1;
    void* base_ = nullptr;
    size_t total_size_ = 0;
    RingHeader* header_ = nullptr;
    Quote* buffer_ = nullptr;
};

}