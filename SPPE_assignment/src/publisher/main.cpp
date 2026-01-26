#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <thread>
#include <array>

#include <boost/asio/ip/tcp.hpp>
#include <fmt/format.h>
#include <nlohmann/json.hpp>

#include "../common/ring_buffer.h"
#include "../common/tsc_clock.h"
#include "data_generator.hpp"

constexpr size_t RING_CAPACITY = 1024;
constexpr char SHM_NAME[] = "/market_data_shm";
constexpr uint16_t TCP_PORT = 9000;
constexpr size_t FIXED_MSG_SIZE = 128;  // JSON messages are larger
constexpr size_t SHM_SIZE = sizeof(RingBuffer<uint8_t, RING_CAPACITY>);

int main() {
    fmt::print("[Publisher] Starting...\n");

    // Open or create shared memory
    int sharedMemoryFileDescriptor = shm_open(SHM_NAME, O_RDWR, 0666);
    bool isNewlyCreated = false;
    if (sharedMemoryFileDescriptor < 0) {
        sharedMemoryFileDescriptor = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
        isNewlyCreated = true;
    }
    if (sharedMemoryFileDescriptor < 0) {
        fmt::print("[Publisher] ERROR: Failed to open shm: {}\n", strerror(errno));
        return 1;
    }

    struct stat sharedMemoryStats;
    if (fstat(sharedMemoryFileDescriptor, &sharedMemoryStats) < 0) {
        fmt::print("[Publisher] ERROR: Failed to stat shm: {}\n", strerror(errno));
        close(sharedMemoryFileDescriptor);
        return 1;
    }

    if (isNewlyCreated || static_cast<size_t>(sharedMemoryStats.st_size) < SHM_SIZE) {
        if (ftruncate(sharedMemoryFileDescriptor, SHM_SIZE) < 0) {
            fmt::print("[Publisher] ERROR: Failed to resize shm: {}\n", strerror(errno));
            close(sharedMemoryFileDescriptor);
            return 1;
        }
    }

    void* sharedMemoryPointer = mmap(nullptr, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, sharedMemoryFileDescriptor, 0);
    if (sharedMemoryPointer == MAP_FAILED) {
        fmt::print("[Publisher] ERROR: Failed to mmap: {}\n", strerror(errno));
        close(sharedMemoryFileDescriptor);
        return 1;
    }
    auto* ringBuffer = new (sharedMemoryPointer) RingBuffer<uint8_t, RING_CAPACITY>();
    fmt::print("[Publisher] Shared memory ready\n");

    // TCP setup
    boost::asio::io_context ioContext;
    boost::asio::ip::tcp::acceptor tcpAcceptor(ioContext);
    boost::asio::ip::tcp::endpoint tcpEndpoint(boost::asio::ip::tcp::v4(), TCP_PORT);

    boost::system::error_code errorCode;
    tcpAcceptor.open(tcpEndpoint.protocol(), errorCode);
    if (errorCode) {
        fmt::print("[Publisher] ERROR: Failed to open acceptor: {}\n", errorCode.message());
        return 1;
    }
    tcpAcceptor.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true), errorCode);
    tcpAcceptor.bind(tcpEndpoint, errorCode);
    if (errorCode) {
        fmt::print("[Publisher] ERROR: Failed to bind: {}\n", errorCode.message());
        return 1;
    }
    tcpAcceptor.listen(1, errorCode);

    fmt::print("[Publisher] Waiting for TCP consumer on port {}...\n", TCP_PORT);

    boost::asio::ip::tcp::socket tcpSocket(ioContext);
    tcpAcceptor.accept(tcpSocket, errorCode);
    if (errorCode) {
        fmt::print("[Publisher] ERROR: Accept failed: {}\n", errorCode.message());
        return 1;
    }
    tcpSocket.set_option(boost::asio::ip::tcp::no_delay(true));
    tcpSocket.non_blocking(true);
    fmt::print("[Publisher] TCP consumer connected!\n");

    // Generate and publish data
    TscClock tscClock;
    DataGenerator dataGenerator;
    uint64_t publishedMessageCount = 0;

    while (true) {
        MarketMessage marketMessage = dataGenerator.generate(tscClock);
        std::string jsonString = marketMessage.toJson().dump();

        // Pad to fixed size for SHM
        jsonString.resize(FIXED_MSG_SIZE, '\0');

        // Push to shared memory ring buffer
        for (size_t byteIndex = 0; byteIndex < FIXED_MSG_SIZE; ++byteIndex) {
            while (!ringBuffer->push(static_cast<uint8_t>(jsonString[byteIndex]))) {
                std::this_thread::yield();
            }
        }

        // Send via TCP (length-prefixed)
        if (tcpSocket.is_open()) {
            std::string tcpJsonPayload = marketMessage.toJson().dump();
            uint32_t messageSize = static_cast<uint32_t>(tcpJsonPayload.size());
            std::array<boost::asio::const_buffer, 2> sendBuffers = {
                boost::asio::buffer(&messageSize, sizeof(messageSize)),
                boost::asio::buffer(tcpJsonPayload)
            };
            tcpSocket.write_some(sendBuffers, errorCode);
            if (errorCode && errorCode != boost::asio::error::would_block && errorCode != boost::asio::error::try_again) {
                fmt::print("[Publisher] TCP write error: {}\n", errorCode.message());
                break;
            }
        }

        ++publishedMessageCount;
        if (publishedMessageCount % 100000 == 0) {
            fmt::print("[Publisher] Published {} messages\n", publishedMessageCount);
        }
    }

    munmap(sharedMemoryPointer, SHM_SIZE);
    shm_unlink(SHM_NAME);
    return 0;
}
