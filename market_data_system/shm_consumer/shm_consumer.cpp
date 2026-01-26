#include "shm_consumer.h"
#include "../common/hft_clock.h"
#include "../common/cpu_affinity.h"

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <thread>
#include <chrono>
#include <iomanip>
#include <fmt/format.h>

SHMConsumer::SHMConsumer() : shm_fd_(-1), shm_region_(nullptr) {}

SHMConsumer::~SHMConsumer() {
    stop();
    cleanup_shared_memory();
}

void SHMConsumer::init_shared_memory() {
    // Open existing shared memory object
    shm_fd_ = shm_open(config::SHM_NAME, O_RDWR, 0666);
    if (shm_fd_ < 0) {
        throw std::runtime_error(
            fmt::format("Failed to open shared memory: {}. Is publisher running?",
                       strerror(errno))
        );
    }

    // Map to process address space
    size_t shm_size = sizeof(SharedMemoryRegion);
    void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE,
                     MAP_SHARED, shm_fd_, 0);
    if (ptr == MAP_FAILED) {
        close(shm_fd_);
        throw std::runtime_error(
            fmt::format("Failed to map shared memory: {}", strerror(errno))
        );
    }

    shm_region_ = reinterpret_cast<SharedMemoryRegion*>(ptr);

    fmt::print("[SHM] Connected to shared memory: {}\n", config::SHM_NAME);
}

void SHMConsumer::cleanup_shared_memory() {
    if (shm_region_) {
        munmap(shm_region_, sizeof(SharedMemoryRegion));
        shm_region_ = nullptr;
    }
    if (shm_fd_ >= 0) {
        close(shm_fd_);
        shm_fd_ = -1;
    }
    fmt::print("[SHM] Disconnected from shared memory\n");
}

void SHMConsumer::consume_loop() {
    // Pin to CPU core
    CPUAffinityManager::pin_to_core(config::SHM_CONSUMER_CORE);
    CPUAffinityManager::set_realtime_priority(config::RT_PRIORITY_SHM_CONSUMER);

    fmt::print("[SHM CONSUMER] Starting consumption loop\n");
    fmt::print("[SHM CONSUMER] Format: [timestamp] INSTRUMENT BID=x.xx ASK=x.xx LATENCY=x.xxus\n");
    fmt::print("-------------------------------------------------------------------\n");

    uint64_t total_latency_us = 0;
    uint64_t count = 0;

    while (running_) {
        MarketData data;

        if (shm_region_->ring_buffer.pop(data)) {
            // Calculate latency
            uint64_t now_ns = HFTClock::get_timestamp_ns();
            uint64_t latency_ns = now_ns - data.timestamp_ns;
            double latency_us = latency_ns / 1000.0;

            // Accumulate statistics
            total_latency_us += latency_ns / 1000;
            count++;

            // Format timestamp for display
            uint64_t seconds = now_ns / 1'000'000'000ULL;
            uint64_t nanos = now_ns % 1'000'000'000ULL;

            // Log received data with fmt (NO std::cout)
            fmt::print("[{}.{:09d}] {} BID={:.2f} ASK={:.2f} LATENCY={:.2f}us\n",
                      seconds, nanos, data.instrument,
                      data.bid, data.ask, latency_us);

            message_count_.fetch_add(1, std::memory_order_relaxed);

            // Print statistics every 100 messages
            if (count % 100 == 0) {
                double avg_latency = static_cast<double>(total_latency_us) / count;
                fmt::print("[STATS] Messages: {}, Avg Latency: {:.2f}us\n",
                          count, avg_latency);
            }
        } else {
            // Ring buffer empty, yield to avoid busy-waiting
            std::this_thread::yield();
        }
    }

    if (count > 0) {
        double avg_latency = static_cast<double>(total_latency_us) / count;
        fmt::print("\n[STATS] Final - Messages: {}, Avg Latency: {:.2f}us\n",
                  count, avg_latency);
    }

    fmt::print("[SHM CONSUMER] Consumption loop stopped\n");
}

void SHMConsumer::start() {
    if (running_.exchange(true)) {
        return;  // Already running
    }

    fmt::print("[SHM CONSUMER] Starting...\n");

    // Initialize shared memory
    init_shared_memory();

    // Start consumption loop
    consume_loop();
}

void SHMConsumer::stop() {
    if (!running_.exchange(false)) {
        return;  // Already stopped
    }

    fmt::print("[SHM CONSUMER] Stopping...\n");
    fmt::print("[SHM CONSUMER] Total messages consumed: {}\n",
              message_count_.load());
}
