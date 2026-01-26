#include <fmt/core.h>
#include <nlohmann/json.hpp>
#include <boost/asio.hpp>
#include <chrono>
#include <thread>
#include <random>
#include <csignal>
#include <atomic>

#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shm_utils.hpp"
#include "tcp_server.hpp"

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

std::string to_json(const mds::MarketData& data) {
    nlohmann::json j;
    j["instrument"] = data.instrument;
    j["bid"] = data.bid;
    j["ask"] = data.ask;
    j["timestamp_ns"] = data.timestamp_ns;
    return j.dump() + "\n";
}

}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    fmt::print("Publisher starting...\n");

    mds::RingBuffer* ring_buffer = mds::create_shared_memory();
    if (!ring_buffer) {
        fmt::print("Failed to create shared memory\n");
        return 1;
    }
    fmt::print("Shared memory created\n");

    boost::asio::io_context io_context;
    mds::TcpServer server(io_context, 9000);
    fmt::print("TCP server listening on port 9000\n");

    std::thread io_thread([&io_context]() {
        io_context.run();
    });

    const char* instruments[] = {"RELIANCE", "TCS", "INFY", "HDFC", "ICICI"};
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> instrument_dist(0, 4);
    std::uniform_real_distribution<> price_dist(1000.0, 5000.0);
    std::uniform_real_distribution<> spread_dist(0.25, 1.0);

    uint64_t message_count = 0;

    while (running) {
        mds::MarketData data;
        data.set_instrument(instruments[instrument_dist(gen)]);
        data.bid = price_dist(gen);
        data.ask = data.bid + spread_dist(gen);
        data.timestamp_ns = get_timestamp_ns();

        ring_buffer->push(data);

        std::string json_msg = to_json(data);
        server.broadcast(json_msg);

        ++message_count;
        if (message_count % 1000 == 0) {
            fmt::print("Published {} messages, {} TCP clients\n",
                       message_count, server.client_count());
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    fmt::print("Shutting down...\n");
    io_context.stop();
    io_thread.join();
    mds::detach_shared_memory(ring_buffer);
    mds::destroy_shared_memory();
    fmt::print("Publisher stopped. Total messages: {}\n", message_count);

    return 0;
}
