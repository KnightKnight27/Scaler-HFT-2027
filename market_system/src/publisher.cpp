// Publisher - TCP (FlatBuffers) + SHM (binary) market data
#include <boost/asio.hpp>
#include <fmt/core.h>
#include <flatbuffers/flatbuffers.h>
#include <array>
#include <ctime>
#include <csignal>

#include "cycle_clock.hpp"
#include "shm_ring.hpp"
#include "thread_affinity.hpp"
#include "quote_generated.h"

using boost::asio::ip::tcp;
using namespace market_system;

static volatile bool g_running = true;
static void signal_handler(int) { g_running = false; }

// xorshift64* RNG (~3 cycles, no global state)
struct FastRNG {
    uint64_t state;
    explicit FastRNG(uint64_t seed) : state(seed ? seed : 1) {}
    inline uint64_t next() {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1DULL;
    }
    inline uint32_t next_u32(uint32_t max) { return static_cast<uint32_t>(next() % max); }
};

int main() {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    apply_affinity_from_env("PUBLISHER_CPU", "NUMA_NODE");
    fmt::print("=== Market Data Publisher ===\n");

    FastRNG rng(static_cast<uint64_t>(time(nullptr)));
    global_cycle_clock().start();

    SHMRing shm_ring("market_data", 1 << 16);

    boost::asio::io_context io;
    tcp::acceptor acceptor(io, tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 9000));
    fmt::print("[Publisher] Listening on 127.0.0.1:9000\n");

    tcp::socket socket(io);
    acceptor.accept(socket);
    socket.set_option(tcp::no_delay(true));  // TCP_NODELAY: disable Nagle
    fmt::print("[Publisher] Client connected (TCP_NODELAY, FlatBuffers)\n");

    flatbuffers::FlatBufferBuilder fbb(256);
    uint64_t msg_count = 0;
    constexpr uint64_t MSG_INTERVAL_NS = 10000;  // 10us = 100k msg/sec
    uint64_t next_send_ns = global_cycle_clock().now_ns();
    alignas(64) std::array<uint8_t, 4 + 256> tcp_buf{};

    while (g_running) {
        while (global_cycle_clock().now_ns() < next_send_ns) {
#if defined(__x86_64__)
            __builtin_ia32_pause();
#endif
        }
        next_send_ns += MSG_INTERVAL_NS;

        float bid = 2800.0f + rng.next_u32(100);
        float ask = bid + 0.50f;
        uint64_t tsc = CycleClock::rdtsc();

        Quote q;
        q.send_tsc = tsc;
        q.bid = bid;
        q.ask = ask;
        q.set_instrument("RELIANCE");
        shm_ring.push(q);

        fbb.Clear();
        auto instr = fbb.CreateString("RELIANCE", 8);
        auto quote = market::CreateQuote(fbb, instr, bid, ask, tsc);
        fbb.Finish(quote);

        uint32_t len = fbb.GetSize();
        uint32_t net_len = htonl(len);
        std::memcpy(tcp_buf.data(), &net_len, 4);
        std::memcpy(tcp_buf.data() + 4, fbb.GetBufferPointer(), len);
        try {
            boost::asio::write(socket, boost::asio::buffer(tcp_buf.data(), 4 + len));
        } catch (...) { break; }

        if (++msg_count % 100000 == 0) {
            fmt::print("[Publisher] {} msgs\n", msg_count);
        }
    }

    global_cycle_clock().stop();
    fmt::print("[Publisher] Total: {} msgs\n", msg_count);
    return 0;
}
