#include <boost/asio.hpp>
#include "cycle_clock.hpp"
#include "shm_ring.hpp"
#include "quote_generated.h"
#include <fmt/core.h>
#include <random>

using boost::asio::ip::tcp;
using namespace market_system;


static inline uint64_t now_ns_rdtsc() {
  uint64_t tsc = CycleClock::rdtsc();
  return static_cast<uint64_t>(tsc * global_cycle_clock().ns_per_cycle.load(std::memory_order_relaxed));
}

int main() {
  global_cycle_clock().start();

  SHMRing ring("market_shm", 1 << 16);

  boost::asio::io_context io;
  tcp::acceptor acceptor(io, tcp::endpoint(
      boost::asio::ip::make_address("127.0.0.1"), 9000));

  fmt::print("Publisher listening on 127.0.0.1:9000\n");

  tcp::socket socket(io);
  acceptor.accept(socket);
  socket.set_option(tcp::no_delay(true));

  std::mt19937 rng{std::random_device{}()};
  std::uniform_real_distribution<double> dist(2800.0, 2900.0);

  flatbuffers::FlatBufferBuilder fbb(256);
  std::vector<uint8_t> fb_buf;
  fb_buf.reserve(512);

  char json_buf[256];

  while (true) {
    double mid = dist(rng);
    float bid = static_cast<float>(mid - 0.25);
    float ask = static_cast<float>(mid + 0.25);

    uint64_t ts_ns = now_ns_rdtsc();

    /* ---------- SHM (FlatBuffers) ---------- */
    fbb.Clear();
    auto instr = fbb.CreateString("RELIANCE");
    auto q = market::CreateQuote(fbb, instr, bid, ask, ts_ns);
    fbb.Finish(q);

    // For assignment, just push Quote (send_tsc, bid, ask) to SHM
    Quote shm_q{};
    shm_q.send_tsc = CycleClock::rdtsc();
    shm_q.bid = bid;
    shm_q.ask = ask;
    ring.push(shm_q);

    /* ---------- TCP (JSON) ---------- */
    int json_len = fmt::format_to_n(
        json_buf, sizeof(json_buf),
        R"({{"instrument":"RELIANCE","bid":{:.2f},"ask":{:.2f},"timestamp_ns":{}}})",
        bid, ask, ts_ns).size;

    uint32_t netlen = htonl(json_len);
    boost::asio::write(socket, boost::asio::buffer(&netlen, sizeof(netlen)));
    boost::asio::write(socket, boost::asio::buffer(json_buf, json_len));
  }
}
