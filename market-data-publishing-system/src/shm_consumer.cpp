#include <fmt/core.h>
#include <limits>
#include <climits>

#include "clock.hpp"
#include "cpu_affinity.hpp"
#include "market_data.hpp"
#include "ring_buffer.hpp"
#include "shared_memory.hpp"

using namespace mds;

static constexpr char SHM[] = "/market_data_shm";
static constexpr int RING = 1024;

int main() {
    pin_to_cpu(1);
    set_realtime(49);

    using RB = RingBuffer<MarketData, RING>;

    SharedMemory shm(SHM, sizeof(RB), SharedMemory::Open);
    auto* rb = static_cast<RB*>(shm.data());

    MarketData m;
    uint64_t count = 0;
    int64_t total = 0, min_lat = LLONG_MAX, max_lat = 0;

    fmt::print("SHM consumer running\n");

    while (true) {
        if (rb->pop(m)) {
            int64_t lat = now_ns() - m.timestamp_ns;

            count++;
            total += lat;
            min_lat = std::min(min_lat, lat);
            max_lat = std::max(max_lat, lat);

            fmt::print("[{}] {} BID={} ASK={} ({}ns)\n",
                format_time(m.timestamp_ns),
                m.symbol(), m.bid, m.ask, lat);
        } else {
#if defined(__x86_64__)
            __builtin_ia32_pause();
#endif
        }
    }
}
