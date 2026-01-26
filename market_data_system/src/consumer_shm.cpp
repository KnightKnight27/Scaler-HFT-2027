// Process B - Shared Memory Consumer
#include "market_data.h"
#include "ring_buffer.h"
#include "fast_clock.h"
#include "cpu_affinity.h"
#include <fmt/core.h>

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <ctime>
#include <climits>
#include <string>

volatile sig_atomic_t running = 1;
void signal_handler(int) { running = 0; }

FastClock fast_clock;

std::string get_time_string() {
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    tm tm_buf;
    localtime_r(&ts.tv_sec, &tm_buf);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%09ld",
        tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec, ts.tv_nsec);
    return buf;
}

int main() {
    pin_to_cpu(1);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Wait for shared memory
    int shm_fd = -1;
    while (running && shm_fd == -1) {
        shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
        if (shm_fd == -1) {
            fmt::print("Waiting for publisher...\n");
            usleep(500000);
        }
    }
    if (!running) return 0;

    void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        fmt::print("Error: mmap failed\n");
        return 1;
    }
    RingBuffer* ring = (RingBuffer*)ptr;

    // Skip any old messages in buffer to get fresh data
    size_t current_write = ring->write_idx.load();
    ring->read_idx.store(current_write);

    fmt::print("SHM Consumer connected\n");

    MarketData msg;
    long long total_latency = 0;
    long long min_latency = LLONG_MAX;
    long long max_latency = 0;
    unsigned long count = 0;

    while (running) {
        if (ring->pop(msg)) {
            long long latency = fast_clock.now_ns() - msg.timestamp_ns;

            total_latency += latency;
            if (latency < min_latency) min_latency = latency;
            if (latency > max_latency) max_latency = latency;
            count++;

            if (count % 1000 == 0) {
                fmt::print("[{}] {} BID={:.2f} ASK={:.2f}\n",
                    get_time_string(), msg.instrument, msg.bid, msg.ask);
            }
        } else {
            usleep(1);
        }
    }

    if (count > 0) {
        fmt::print("\n=== Stats ===\n");
        fmt::print("Messages: {}\n", count);
        fmt::print("Avg latency: {}ns\n", total_latency / count);
        fmt::print("Min: {}ns, Max: {}ns\n", min_latency, max_latency);
    }

    munmap(ptr, sizeof(RingBuffer));
    return 0;
}
