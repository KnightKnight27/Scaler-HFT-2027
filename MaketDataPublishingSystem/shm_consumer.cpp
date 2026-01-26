#include "message.hpp"
#include "ring_buffer.hpp"
#include "shm.hpp"
#include "time.hpp"

#include <fmt/core.h>
#include <thread>
#include <chrono>

using RB = RingBuffer<Message, 1024>;

int main() {
    auto* rb = open_shared_memory<RB>("/hft_shm_ring");

    Message m;
    char timebuf[64];

    while (true) {
        if (rb->pop(m)) {
            format_time(timebuf, sizeof(timebuf), m.timestamp_ns);
            fmt::print("[{}] {} BID={:.2f} ASK={:.2f}\n",
                       timebuf, m.instrument, m.bid, m.ask);
        } else {
            std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
    }
}
