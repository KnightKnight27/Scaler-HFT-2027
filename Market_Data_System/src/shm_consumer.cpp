#include <fmt/core.h>
#include <chrono>
#include <thread>
#include <csignal>
#include <atomic>

#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"

namespace {

std::atomic<bool> running{true};

void signal_handler(int) {
    running = false;
}

int64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count();
}

}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("SHM Consumer starting...\n");

    mds::RingBuffer* ring_buffer = mds::attach_shared_memory();
    if (!ring_buffer) {
        fmt::print("Failed to attach to shared memory. Is publisher running?\n");
        return 1;
    }
    fmt::print("Attached to shared memory\n");

    uint64_t message_count = 0;
    int64_t total_latency_ns = 0;

    while (running) {
        mds::MarketData data;
        if (ring_buffer->pop(data)) {
            int64_t receive_time = get_timestamp_ns();
            int64_t latency_ns = receive_time - data.timestamp_ns;
            total_latency_ns += latency_ns;
            ++message_count;

            fmt::print("[{}] {} bid={:.2f} ask={:.2f} latency={}ns\n",
                       message_count,
                       data.instrument,
                       data.bid,
                       data.ask,
                       latency_ns);
        } else {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }

    fmt::print("Shutting down...\n");
    mds::detach_shared_memory(ring_buffer);

    if (message_count > 0) {
        fmt::print("Total messages: {}, Avg latency: {}ns\n",
                   message_count, total_latency_ns / message_count);
    }

    return 0;
}
