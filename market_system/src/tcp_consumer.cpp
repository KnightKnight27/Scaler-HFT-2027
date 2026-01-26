#include <boost/asio.hpp>
#include "thread_affinity.hpp"
#include "cycle_clock.hpp"
#include "quote_generated.h"

#include <fmt/core.h>
#include <vector>
#include <algorithm>
#include <cstdlib>

using boost::asio::ip::tcp;
using namespace market_system;

int main() {
  try {
    // ---------- CPU / NUMA ----------
    if (const char* cpu_env = getenv("TCP_CONSUMER_CPU")) {
      pin_thread_to_cpu(std::atoi(cpu_env));
    }
    if (const char* numa_env = getenv("PREFERRED_NUMA_NODE")) {
      set_preferred_numa_node(std::atoi(numa_env));
    }

    // ---------- Clock ----------
    global_cycle_clock().start();

    // ---------- TCP ----------
    boost::asio::io_context io;
    tcp::socket socket(io);
    tcp::resolver resolver(io);
    boost::asio::connect(socket, resolver.resolve("127.0.0.1", "9000"));

    fmt::print("TCP consumer connected\n");

    std::vector<char> buf;
    std::vector<uint64_t> latency_cycles;
    latency_cycles.reserve(200000);

    while (true) {
      uint32_t netlen = 0;
      boost::asio::read(socket, boost::asio::buffer(&netlen, sizeof(netlen)));
      uint32_t len = ntohl(netlen);

      buf.resize(len);
      if (len) boost::asio::read(socket, boost::asio::buffer(buf.data(), len));

      uint64_t recv_tsc = CycleClock::rdtsc();


      // Debug: print raw received buffer as string and hex
      std::string jstr(buf.data(), buf.size());
      fmt::print(stderr, "[DEBUG] Raw JSON buffer (as string): {}\n", jstr);
      fmt::print(stderr, "[DEBUG] Raw JSON buffer (hex): ");
      for (unsigned char c : buf) fmt::print(stderr, "{:02x} ", c);
      fmt::print(stderr, "\n");

      // Remove all whitespace (including newlines) from the JSON string
      std::string compact;
      compact.reserve(jstr.size());
      for (char c : jstr) {
        if (!isspace(static_cast<unsigned char>(c))) compact += c;
      }

      float bid = 0.0f, ask = 0.0f;
      uint64_t ts_ns = 0;
      // Find and parse numbers
      const char* bid_key = "\"bid\":";
      const char* ask_key = "\"ask\":";
      const char* ts_key = "\"timestamp_ns\":";
      const char* p = compact.c_str();
      const char* bid_ptr = strstr(p, bid_key);
      const char* ask_ptr = strstr(p, ask_key);
      const char* ts_ptr = strstr(p, ts_key);
      if (bid_ptr && ask_ptr && ts_ptr) {
        sscanf(bid_ptr + strlen(bid_key), "%f", &bid);
        sscanf(ask_ptr + strlen(ask_key), "%f", &ask);
        sscanf(ts_ptr + strlen(ts_key), "%lu", &ts_ns);
        fmt::print("[{}] RELIANCE BID={:.2f} ASK={:.2f}\n", ts_ns, bid, ask);
      } else {
        fmt::print(stderr, "[ERROR] Failed to parse JSON message: {}\n", jstr);
      }
    }

    // Benchmark/statistics summary removed as requested.

  } catch (const std::exception& e) {
    fmt::print(stderr, "TCP consumer error: {}\n", e.what());
    return 1;
  }
}