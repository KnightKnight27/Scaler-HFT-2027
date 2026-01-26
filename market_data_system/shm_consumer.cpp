#include "../SHM_MMAP/SHM.h"
#include <spdlog/spdlog.h>
#include <thread>
#include <chrono>
#include <csignal>
#include <ctime>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

inline uint64_t rdtsc() {
    uint32_t lo, hi;
    __asm__ __volatile__ ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

static constexpr uint32_t MDS_CAPACITY = 1024;

struct MDSRingBuffer {
    std::atomic<uint32_t> pushPtr{0};
    std::atomic<uint32_t> popPtr{0};
    MarketData arr[MDS_CAPACITY];

    bool pop(MarketData& out) {
        uint32_t pop = popPtr.load(std::memory_order_relaxed);
        uint32_t push = pushPtr.load(std::memory_order_acquire);
        if (pop == push) return false;
        out = arr[pop];
        popPtr.store((pop + 1) % MDS_CAPACITY, std::memory_order_release);
        return true;
    }
};

volatile bool g_running = true;
void signal_handler(int) { g_running = false; }

const char* SHM_FILE = "/mds_ring_buffer";

std::string format_time(int64_t ns) {
    time_t sec = ns / 1000000000LL;
    int64_t nano = ns % 1000000000LL;
    struct tm t;
    localtime_r(&sec, &t);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%09lld",
        t.tm_hour, t.tm_min, t.tm_sec, (long long)nano);
    return std::string(buf);
}

int main() {
    std::signal(SIGINT, signal_handler);
    spdlog::info("=== Shared Memory Consumer (Process B) ===");

    int shm_fd = ::shm_open(SHM_FILE, O_RDWR, 0777);
    if (shm_fd == -1) {
        spdlog::error("shm_open failed. Start publisher first!");
        return 1;
    }
    void* ptr = ::mmap(nullptr, sizeof(MDSRingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    MDSRingBuffer* ring = reinterpret_cast<MDSRingBuffer*>(ptr);
    spdlog::info("Connected to: {}", SHM_FILE);

    MarketData msg;
    while (g_running) {
        if (ring->pop(msg)) {
            spdlog::info("[{}] {} BID={:.2f} ASK={:.2f}",
                format_time(msg.timestamp_ns), msg.instrument, msg.bid, msg.ask);
        } else {
            std::this_thread::yield();
        }
    }

    ::munmap(ptr, sizeof(MDSRingBuffer));
    spdlog::info("Consumer stopped");
    return 0;
}