#pragma once

#include <atomic>
#include "../common/market_data.h"
#include "../common/ring_buffer.h"
#include "../common/constants.h"

/// Shared memory region layout (must match publisher)
struct alignas(64) SharedMemoryRegion {
    SPSCRingBuffer<MarketData, config::RING_BUFFER_CAPACITY> ring_buffer;
};

/// Shared Memory Consumer (Process B)
/// Consumes market data from shared memory ring buffer
class SHMConsumer {
public:
    SHMConsumer();
    ~SHMConsumer();

    void start();
    void stop();

private:
    void init_shared_memory();
    void cleanup_shared_memory();
    void consume_loop();

    // Shared memory components
    int shm_fd_;
    SharedMemoryRegion* shm_region_;

    // Control
    std::atomic<bool> running_{false};
    std::atomic<uint64_t> message_count_{0};
};
