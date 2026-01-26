#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <thread>
#include <vector>

#include <fmt/format.h>
#include <nlohmann/json.hpp>

#include "../common/ring_buffer.h"

constexpr size_t RING_CAPACITY = 1024;
constexpr const char* SHM_NAME = "/market_data_shm";
constexpr size_t FIXED_MSG_SIZE = 128;
constexpr size_t SHM_SIZE = sizeof(RingBuffer<uint8_t, RING_CAPACITY>);

int main() {
    fmt::print("[SHM Consumer] Starting...\n");

    int sharedMemoryFileDescriptor = shm_open(SHM_NAME, O_RDWR, 0666);
    if (sharedMemoryFileDescriptor < 0) {
        fmt::print("[SHM Consumer] ERROR: Failed to open shm: {}\n", strerror(errno));
        fmt::print("[SHM Consumer] Make sure publisher is running first!\n");
        return 1;
    }

    void* sharedMemoryPointer = mmap(nullptr, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, sharedMemoryFileDescriptor, 0);
    if (sharedMemoryPointer == MAP_FAILED) {
        fmt::print("[SHM Consumer] ERROR: Failed to mmap: {}\n", strerror(errno));
        close(sharedMemoryFileDescriptor);
        return 1;
    }
    auto* ringBuffer = reinterpret_cast<RingBuffer<uint8_t, RING_CAPACITY>*>(sharedMemoryPointer);
    fmt::print("[SHM Consumer] Connected to shared memory\n");

    std::vector<char> messageBuffer(FIXED_MSG_SIZE);
    uint64_t receivedMessageCount = 0;

    while (true) {
        // Read FIXED_MSG_SIZE bytes from ring buffer
        for (size_t byteIndex = 0; byteIndex < FIXED_MSG_SIZE; ++byteIndex) {
            uint8_t dataByte;
            while (!ringBuffer->pop(dataByte)) {
                std::this_thread::yield();
            }
            messageBuffer[byteIndex] = static_cast<char>(dataByte);
        }

        try {
            // Find actual JSON end (before null padding)
            std::string jsonString(messageBuffer.data());
            auto parsedMessage = nlohmann::json::parse(jsonString);

            fmt::print("[SHM] {} BID={:.2f} ASK={:.2f}\n",
                       parsedMessage["instrument"].get<std::string>(),
                       parsedMessage["bid"].get<double>(),
                       parsedMessage["ask"].get<double>());
        } catch (const std::exception& exception) {
            fmt::print("[SHM Consumer] Parse error: {}\n", exception.what());
        }

        ++receivedMessageCount;
        if (receivedMessageCount % 10000 == 0) {
            fmt::print("[SHM Consumer] Received {} messages\n", receivedMessageCount);
        }
    }

    munmap(sharedMemoryPointer, SHM_SIZE);
    return 0;
}
