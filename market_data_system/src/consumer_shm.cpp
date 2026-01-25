#include "common.h"
#include "ring_buffer.h"
#include <fmt/core.h>

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <ctime>
#include <thread>

#ifdef __x86_64__
#include <immintrin.h>
#define CPU_PAUSE() _mm_pause()
#else
#define CPU_PAUSE() std::this_thread::yield()
#endif

volatile sig_atomic_t g_running = 1;
void signal_handler(int) { g_running = 0; }

inline int64_t get_timestamp_ns() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);  // Use MONOTONIC for latency
    return ts.tv_sec * 1'000'000'000LL + ts.tv_nsec;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    int shm_fd = -1;
    while (g_running && shm_fd == -1) {
        shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
        if (shm_fd == -1) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!g_running) return 0;

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) { perror("mmap"); return 1; }
    auto* ring = reinterpret_cast<RingBuffer*>(ptr);

    // Skip backlog to get real-time latency
    ring->skip_to_latest();
    fmt::print("SHM Consumer connected (skipped backlog).\n");

    MarketData msg;
    int64_t total_latency = 0, min_lat = INT64_MAX, max_lat = 0;
    uint64_t count = 0;

    while (g_running) {
        if (ring->pop(msg)) {
            int64_t now = get_timestamp_ns();
            int64_t latency = now - msg.timestamp_ns;

            total_latency += latency;
            if (latency < min_lat) min_lat = latency;
            if (latency > max_lat) max_lat = latency;
            ++count;

            // Print every 1000th message
            if (count % 1000 == 0) {
                fmt::print("[SHM] {} BID={:.2f} ASK={:.2f} lat={}ns (avg={}ns min={}ns max={}ns)\n",
                    msg.instrument, msg.bid, msg.ask, latency,
                    total_latency / count, min_lat, max_lat);
            }
        } else {
            CPU_PAUSE();  // Efficient busy-wait
        }
    }

    if (count > 0) {
        fmt::print("\n=== Final Stats ===\nMessages: {} | Avg: {}ns | Min: {}ns | Max: {}ns\n",
            count, total_latency / count, min_lat, max_lat);
    }

    munmap(ptr, sizeof(RingBuffer));
    return 0;
}
