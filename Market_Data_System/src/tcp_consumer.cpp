#include <fmt/core.h>
#include <nlohmann/json.hpp>
#include <boost/asio.hpp>
#include <chrono>
#include <csignal>
#include <atomic>
#include <string>

using boost::asio::ip::tcp;

namespace {

std::atomic<bool> running{true};

void signal_handler(int) {
    running = false;
}

int64_t get_timestamp_ns() {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count();
}

}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("TCP Consumer starting...\n");

    boost::asio::io_context io_context;
    tcp::socket socket(io_context);
    tcp::resolver resolver(io_context);

    try {
        auto endpoints = resolver.resolve("127.0.0.1", "9000");
        boost::asio::connect(socket, endpoints);
        fmt::print("Connected to publisher on port 9000\n");
    } catch (const std::exception& e) {
        fmt::print("Failed to connect: {}\n", e.what());
        return 1;
    }

    uint64_t message_count = 0;
    int64_t total_latency_ns = 0;
    boost::asio::streambuf buffer;

    while (running) {
        try {
            boost::system::error_code ec;
            std::size_t n = boost::asio::read_until(socket, buffer, '\n', ec);

            if (ec) {
                if (ec != boost::asio::error::eof) {
                    fmt::print("Read error: {}\n", ec.message());
                }
                break;
            }

            int64_t receive_time = get_timestamp_ns();

            std::istream is(&buffer);
            std::string line;
            std::getline(is, line);

            auto json = nlohmann::json::parse(line);
            std::string instrument = json["instrument"];
            double bid = json["bid"];
            double ask = json["ask"];
            int64_t timestamp_ns = json["timestamp_ns"];

            int64_t latency_ns = receive_time - timestamp_ns;
            total_latency_ns += latency_ns;
            ++message_count;

            fmt::print("[{}] {} bid={:.2f} ask={:.2f} latency={}ns\n",
                       message_count,
                       instrument,
                       bid,
                       ask,
                       latency_ns);

        } catch (const nlohmann::json::exception& e) {
            fmt::print("JSON parse error: {}\n", e.what());
        }
    }

    fmt::print("Shutting down...\n");
    socket.close();

    if (message_count > 0) {
        fmt::print("Total messages: {}, Avg latency: {}ns\n",
                   message_count, total_latency_ns / message_count);
    }

    return 0;
}
