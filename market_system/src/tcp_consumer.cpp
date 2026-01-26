// TCP Consumer - FlatBuffers over TCP loopback
#include <boost/asio.hpp>
#include <fmt/core.h>
#include <flatbuffers/flatbuffers.h>
#include <array>
#include <csignal>
#include <ctime>

#include "cycle_clock.hpp"
#include "thread_affinity.hpp"
#include "quote_generated.h"

using boost::asio::ip::tcp;
using namespace market_system;

static volatile bool g_running = true;
static void signal_handler(int) { g_running = false; }

// RDTSC-based timestamp with cached localtime (1 syscall/sec)
struct FastClock {
    std::tm cached_tm{};
    uint64_t cached_sec{0};
    void format_time(uint64_t ns, int& h, int& m, int& s, uint64_t& ns_part) {
        uint64_t sec = ns / 1'000'000'000ULL;
        ns_part = ns % 1'000'000'000ULL;
        if (sec != cached_sec) {
            cached_sec = sec;
            cached_tm = *std::localtime(reinterpret_cast<std::time_t*>(&sec));
        }
        h = cached_tm.tm_hour;
        m = cached_tm.tm_min;
        s = cached_tm.tm_sec;
    }
};

int main() {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    apply_affinity_from_env("TCP_CONSUMER_CPU", "NUMA_NODE");
    fmt::print("=== TCP Consumer (FlatBuffers) ===\n");
    global_cycle_clock().start();

    try {
        boost::asio::io_context io;
        tcp::socket socket(io);
        tcp::resolver resolver(io);

        fmt::print("[TCP] Connecting to 127.0.0.1:9000...\n");
        boost::asio::connect(socket, resolver.resolve("127.0.0.1", "9000"));
        socket.set_option(tcp::no_delay(true));  // TCP_NODELAY
        fmt::print("[TCP] Connected (TCP_NODELAY)\n");

        alignas(64) std::array<uint8_t, 512> buf{};
        FastClock clock;

        while (g_running) {
            uint32_t net_len = 0;
            boost::asio::read(socket, boost::asio::buffer(&net_len, 4));
            uint32_t len = ntohl(net_len);
            boost::asio::read(socket, boost::asio::buffer(buf.data(), len));

            auto quote = market::GetQuote(buf.data());
            uint64_t now_ns = global_cycle_clock().now_ns();
            int h, m, s;
            uint64_t ns_part;
            clock.format_time(now_ns, h, m, s, ns_part);
            fmt::print("[TCP] [{:02d}:{:02d}:{:02d}.{:09d}] {} BID={:.2f} ASK={:.2f}\n",
                h, m, s, ns_part, quote->instrument()->c_str(), quote->bid(), quote->ask());
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "[TCP] Error: {}\n", e.what());
        return 1;
    }

    global_cycle_clock().stop();
    fmt::print("[TCP] Stopped\n");
    return 0;
}