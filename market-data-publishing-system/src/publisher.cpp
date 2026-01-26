#include <random>
#include <thread>
#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>

#include "clock.hpp"
#include "cpu_affinity.hpp"
#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shared_memory.hpp"
#include "tcp_server.hpp"

using namespace mds;
using json = nlohmann::json;

static constexpr char SHM[] = "/market_data_shm";
static constexpr int PORT = 9000;
static constexpr int RING = 1024;

int main() {
    pin_to_cpu(0);
    set_realtime(50);

    using RB = RingBuffer<MarketData, RING>;

    SharedMemory shm(SHM, sizeof(RB), SharedMemory::Create);
    auto* rb = new (shm.data()) RB();

    boost::asio::io_context io;
    TCPServer server(io, PORT);
    server.start();

    std::thread net([&] { io.run(); });

    const char* symbols[] = {"RELIANCE","TCS","INFY"};
    double prices[] = {2850, 4100, 1800};

    std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<> delta(-1.0, 1.0);

    uint64_t sent = 0, dropped = 0;

    fmt::print("Publisher running\n");

    while (true) {
        int i = rng() % 3;
        prices[i] += delta(rng);

        auto ts = now_ns();
        MarketData md(symbols[i], prices[i]-0.25, prices[i]+0.25, ts);

        if (!rb->push(md)) dropped++;
        else sent++;

        json j{
            {"instrument", std::string(md.symbol())},
            {"bid", md.bid},
            {"ask", md.ask},
            {"timestamp_ns", md.timestamp_ns}
        };

        server.broadcast(j.dump());

        static auto last = std::chrono::steady_clock::now();
        if (std::chrono::steady_clock::now() - last > std::chrono::seconds(1)) {
            fmt::print("[{}] msgs={} drops={} clients={}\n",
                format_time(now_ns()), sent, dropped, server.clients());
            last = std::chrono::steady_clock::now();
        }

        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
}
