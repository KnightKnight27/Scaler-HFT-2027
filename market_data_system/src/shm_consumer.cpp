// Process B - Shared Memory Consumer
// Reads market data from shared memory ring buffer

#include <fmt/core.h>
#ifdef __linux__
#include <sched.h>
#endif
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "market_data.h"
#include "ring_buffer.h"

// Format timestamp for logging
std::string format_time() {
    auto now = std::chrono::system_clock::now();
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count() % 1000000000;
    auto time = std::chrono::system_clock::to_time_t(now);
    std::tm tm = *std::localtime(&time);

    std::ostringstream oss;
    oss << std::put_time(&tm, "%H:%M:%S") << "." << std::setfill('0') << std::setw(9) << ns;
    return oss.str();
}

// Connect to shared memory
RingBuffer* connect_shared_memory() {
    int fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (fd == -1) {
        fmt::print("Error: shm_open failed - is publisher running?\n");
        return nullptr;
    }

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (ptr == MAP_FAILED) {
        fmt::print("Error: mmap failed\n");
        return nullptr;
    }

    fmt::print("[SHM Consumer] Connected to shared memory: {}\n", SHM_NAME);
    return static_cast<RingBuffer*>(ptr);
}

// Pin thread to specific CPU core (Linux only)
void set_cpu_affinity(int cpu_id) {
#ifdef __linux__
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    if (sched_setaffinity(0, sizeof(cpuset), &cpuset) == 0) {
        fmt::print("[SHM Consumer] Pinned to CPU {}\n", cpu_id);
    }
#endif
}

int main() {
    fmt::print("=== Shared Memory Consumer (Process B) ===\n");

    set_cpu_affinity(1);  // Pin to CPU 1 (different from publisher)

    // Connect to shared memory
    RingBuffer* ring_buffer = connect_shared_memory();
    if (!ring_buffer) {
        fmt::print("Make sure publisher (Process A) is running first!\n");
        return 1;
    }

    fmt::print("[SHM Consumer] Reading market data...\n\n");

    int msg_count = 0;
    int empty_count = 0;

    // Main consumer loop
    while (empty_count < 50) {  // Exit after 50 consecutive empty reads
        MarketData data;

        if (ring_buffer->pop(data)) {
            int64_t receive_time = get_timestamp_ns();
            int64_t latency_ns = receive_time - data.timestamp_ns;

            fmt::print("[{}] {} BID={:.2f} ASK={:.2f} (latency: {} ns)\n",
                       format_time(),
                       data.instrument,
                       data.bid,
                       data.ask,
                       latency_ns);

            msg_count++;
            empty_count = 0;
        } else {
            empty_count++;
            // Busy-wait: no sleep syscall for low latency
        }
    }

    fmt::print("\n[SHM Consumer] Done! Received {} messages\n", msg_count);

    // Cleanup
    munmap(ring_buffer, sizeof(RingBuffer));

    return 0;
}
