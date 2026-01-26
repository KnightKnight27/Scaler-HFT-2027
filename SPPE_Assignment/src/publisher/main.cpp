#include "market_message.hpp"
#include "ring_buffer.hpp"
#include "data_generator.hpp"

#include <boost/asio.hpp>
#include <fmt/core.h>

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <thread>

// Configuration constants
constexpr size_t RING_CAPACITY = 1024;
constexpr char SHM_NAME[] = "/market_data_shm";
constexpr uint16_t TCP_PORT = 9000;
constexpr size_t MAX_JSON_SIZE = 256;

using MessageBuffer = RingBuffer<char, RING_CAPACITY>;

int main() {
    // --- Setup Shared Memory ---
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd < 0) {
        fmt::print(stderr, "Error: Failed to open shared memory: {}\n", strerror(errno));
        return 1;
    }

    size_t shm_size = sizeof(MessageBuffer);
    if (ftruncate(shm_fd, shm_size) < 0) {
        fmt::print(stderr, "Error: Failed to resize shared memory: {}\n", strerror(errno));
        close(shm_fd);
        return 1;
    }

    void* shm_ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        fmt::print(stderr, "Error: Failed to mmap shared memory: {}\n", strerror(errno));
        close(shm_fd);
        return 1;
    }

    // Initialize ring buffer in shared memory using placement new
    auto* ring = new (shm_ptr) MessageBuffer();
    fmt::print("Shared memory initialized at {}\n", SHM_NAME);

    // --- Setup TCP Server ---
    boost::asio::io_context io_context;
    boost::asio::ip::tcp::acceptor acceptor(
        io_context,
        boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), TCP_PORT)
    );
    acceptor.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));

    fmt::print("Waiting for TCP consumer to connect on port {}...\n", TCP_PORT);
    boost::asio::ip::tcp::socket socket(io_context);
    acceptor.accept(socket);
    socket.set_option(boost::asio::ip::tcp::no_delay(true));
    fmt::print("TCP consumer connected\n");

    // --- Main Publishing Loop ---
    DataGenerator generator;

    while (true) {
        // Generate market data
        MarketMessage msg = generator.generate();
        std::string json_data = msg.to_json();

        // Publish to shared memory (character by character with newline delimiter)
        for (char c : json_data) {
            while (!ring->push(c)) {
                std::this_thread::yield();
            }
        }
        // Push newline as message delimiter
        while (!ring->push('\n')) {
            std::this_thread::yield();
        }

        // Publish to TCP (length-prefixed message)
        if (socket.is_open()) {
            uint32_t msg_size = static_cast<uint32_t>(json_data.size());
            boost::system::error_code ec;

            // Send length prefix followed by JSON data
            std::array<boost::asio::const_buffer, 2> buffers = {
                boost::asio::buffer(&msg_size, sizeof(msg_size)),
                boost::asio::buffer(json_data)
            };

            boost::asio::write(socket, buffers, ec);
            if (ec && ec != boost::asio::error::would_block) {
                fmt::print(stderr, "TCP write error: {}\n", ec.message());
                break;
            }
        }

        // Small delay to avoid overwhelming consumers
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    // Cleanup
    munmap(shm_ptr, shm_size);
    shm_unlink(SHM_NAME);
    return 0;
}
