#include "market_message.hpp"
#include "ring_buffer.hpp"

#include <fmt/core.h>

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <thread>
#include <string>

// Configuration constants (must match publisher)
constexpr size_t RING_CAPACITY = 1024;
constexpr char SHM_NAME[] = "/market_data_shm";

using MessageBuffer = RingBuffer<char, RING_CAPACITY>;

int main() {
    // --- Open Shared Memory ---
    int shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (shm_fd < 0) {
        fmt::print(stderr, "Error: Failed to open shared memory: {}\n", strerror(errno));
        fmt::print(stderr, "Make sure the publisher is running first.\n");
        return 1;
    }

    size_t shm_size = sizeof(MessageBuffer);
    void* shm_ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        fmt::print(stderr, "Error: Failed to mmap shared memory: {}\n", strerror(errno));
        close(shm_fd);
        return 1;
    }

    auto* ring = reinterpret_cast<MessageBuffer*>(shm_ptr);
    fmt::print("Connected to shared memory at {}\n", SHM_NAME);

    // --- Main Consumer Loop ---
    std::string message_buffer;
    message_buffer.reserve(512);

    while (true) {
        // Read characters from ring buffer until we get a newline (message delimiter)
        auto maybe_char = ring->pop();
        if (!maybe_char) {
            std::this_thread::yield();
            continue;
        }

        char c = *maybe_char;
        if (c == '\n') {
            // Complete message received, parse and display
            if (!message_buffer.empty()) {
                try {
                    MarketMessage msg = MarketMessage::from_json(message_buffer);
                    std::string timestamp = format_timestamp(msg.timestamp_ns);

                    fmt::print("[{}] {} BID={:.2f} ASK={:.2f}\n",
                        timestamp,
                        msg.instrument,
                        msg.bid,
                        msg.ask
                    );
                    std::fflush(stdout);
                } catch (const std::exception& e) {
                    fmt::print(stderr, "Error parsing message: {}\n", e.what());
                }
                message_buffer.clear();
            }
        } else {
            message_buffer += c;
        }
    }

    // Cleanup (unreachable in this example, but good practice)
    munmap(shm_ptr, shm_size);
    close(shm_fd);
    return 0;
}
