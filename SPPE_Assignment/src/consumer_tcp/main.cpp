#include "market_message.hpp"

#include <boost/asio.hpp>
#include <fmt/core.h>

#include <vector>
#include <thread>
#include <cstring>
#include <cstdio>

// Configuration constants
constexpr char SERVER_ADDRESS[] = "127.0.0.1";
constexpr uint16_t SERVER_PORT = 9000;

int main() {
    boost::asio::io_context io_context;
    boost::asio::ip::tcp::socket socket(io_context);
    boost::asio::ip::tcp::endpoint endpoint(
        boost::asio::ip::make_address(SERVER_ADDRESS),
        SERVER_PORT
    );

    // --- Connect to Publisher ---
    fmt::print("Connecting to publisher at {}:{}...\n", SERVER_ADDRESS, SERVER_PORT);

    while (true) {
        boost::system::error_code ec;
        socket.connect(endpoint, ec);

        if (!ec) {
            fmt::print("Connected to publisher\n");
            break;
        }

        fmt::print(stderr, "Connection failed: {}. Retrying in 1 second...\n", ec.message());
        std::this_thread::sleep_for(std::chrono::seconds(1));

        // Reset socket for retry
        socket.close();
        socket = boost::asio::ip::tcp::socket(io_context);
    }

    socket.set_option(boost::asio::ip::tcp::no_delay(true));

    // --- Main Consumer Loop ---
    std::vector<char> buffer;
    buffer.reserve(4096);

    while (true) {
        // Read available data
        char temp[1024];
        boost::system::error_code ec;
        size_t bytes_read = socket.read_some(boost::asio::buffer(temp), ec);

        if (ec) {
            if (ec == boost::asio::error::would_block || ec == boost::asio::error::try_again) {
                std::this_thread::yield();
                continue;
            }
            fmt::print(stderr, "Read error: {}\n", ec.message());
            return 1;
        }

        // Append to buffer
        buffer.insert(buffer.end(), temp, temp + bytes_read);

        // Process complete messages (length-prefixed)
        while (buffer.size() >= sizeof(uint32_t)) {
            // Read message size
            uint32_t msg_size = 0;
            std::memcpy(&msg_size, buffer.data(), sizeof(uint32_t));

            // Check if we have the complete message
            size_t total_size = sizeof(uint32_t) + msg_size;
            if (buffer.size() < total_size) {
                break;
            }

            // Extract and parse JSON message
            std::string json_data(buffer.data() + sizeof(uint32_t), msg_size);

            try {
                MarketMessage msg = MarketMessage::from_json(json_data);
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

            // Remove processed message from buffer
            buffer.erase(buffer.begin(), buffer.begin() + total_size);
        }
    }

    return 0;
}
