#include "common.hpp"
#include "ring_buffer.hpp"

#include <fmt/core.h>
#include <fmt/chrono.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <thread>
#include <csignal>

volatile std::sig_atomic_t g_running = 1;

void signal_handler(int) {
    g_running = 0;
}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // 1. Attach to Shared Memory
    // ---------------------------------------------------------
    // Retry loop in case publisher hasn't created it yet
    int shm_fd = -1;
    while (g_running) {
        shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
        if (shm_fd != -1) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        // fmt::print("Waiting for SHM...\n");
    }

    if (!g_running) return 0;

    void* ptr = mmap(0, sizeof(SPSC_RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    // Access existing ring buffer
    SPSC_RingBuffer* ring_buffer = reinterpret_cast<SPSC_RingBuffer*>(ptr);

    fmt::print("Connected to Shared Memory. Listening...\n");

    // 2. Poll Loop
    // ---------------------------------------------------------
    MarketDataMessage msg;
    while (g_running) {
        if (ring_buffer->pop(msg)) {
            // Got message
            // Format log: [Timestamp] INSTRUMENT BID=... ASK=...
            
            // We can convert timestamp_ns back to time_point if we want human readable, 
            // or just print raw if low latency is paramount. 
            // Requirement: "Logs the received messages with timestamps" -> usually implies human readable or relative.
            // Requirement example: [12:34:56.123456789] 
            
            // For rigorous low latency, we would avoid complex formatting in the hot path. 
            // But for this assignment using `fmt` is requested.
            
            // Convert ns timestamp to system_clock time_point for pretty printing
            using namespace std::chrono;
            auto tp = system_clock::time_point(std::chrono::duration_cast<system_clock::duration>(nanoseconds(msg.timestamp_ns)));
            
            // fmt has excellent support for chrono
            // Note: {:%H:%M:%S} might not support nanoseconds easily in all versions without specific flags.
            // We'll manual format seconds + nanoseconds for control.
            
            auto secs = time_point_cast<seconds>(tp);
            auto ns = msg.timestamp_ns % 1000000000;
            
            std::time_t t = system_clock::to_time_t(secs);
            std::tm tm = *std::localtime(&t);

            fmt::print("[{:02}:{:02}:{:02}.{:09}] {} BID={:.2f} ASK={:.2f}\n",
                tm.tm_hour, tm.tm_min, tm.tm_sec, ns,
                msg.instrument, msg.bid, msg.ask);
        } else {
            // Busy wait or yield
            // For lowest latency -> busy wait (pause instruction)
            // For CPU friendliness -> yield
             std::this_thread::yield();
        }
    }

    munmap(ptr, sizeof(SPSC_RingBuffer));
    // Do NOT unlink, only publisher should unlink.
    
    fmt::print("Consumer SHM stopped.\n");
    return 0;
}
