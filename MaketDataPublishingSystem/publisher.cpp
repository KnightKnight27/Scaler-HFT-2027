#include "message.hpp"
#include "ring_buffer.hpp"
#include "shm.hpp"
#include "time.hpp"

#include <fmt/core.h>
#include <boost/asio.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <vector>
#include <thread>

using boost::asio::ip::tcp;
using RB = RingBuffer<Message, 1024>;

int main() {
    auto* rb = create_shared_memory<RB>("/hft_shm_ring");
    if (!rb) {
        fmt::print("Failed to create shared memory\n");
        return 1;
    }
    rb->init();

    boost::asio::io_context io;

    tcp::acceptor acceptor(
        io,
        tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), 9000)
    );

    fmt::print("Waiting for TCP consumer on 127.0.0.1:9000...\n");

    tcp::socket socket(io);
    acceptor.accept(socket);

    // Disable Nagle’s algorithm
    socket.set_option(tcp::no_delay(true));

    fmt::print("TCP consumer connected.\n");

    std::vector<const char*> instruments = {"RELIANCE","TCS","INFY","HDFCBANK","ICICIBANK","SBIN"};

    std::vector<double> base_prices = {
        2850.0, 3800.0, 1600.0, 1500.0, 1100.0, 800.0
    };

    uint64_t seq = 0;
    size_t inst_idx = 0;

    char json_buf[256];

    while (true) {
        const char* symbol = instruments[inst_idx];
        double base = base_prices[inst_idx];

        inst_idx = (inst_idx + 1) % instruments.size();

        double bid = base + (seq % 100) * 0.01;
        double ask = bid + 0.50;

        Message m = make_message(symbol, bid, ask, now_ns());

        while (!rb->push(m)) {
        }

        int len = message_to_json(m, json_buf, sizeof(json_buf));
        json_buf[len++] = '\n';

        boost::asio::write(socket, boost::asio::buffer(json_buf, len));

        seq++;

    }

    return 0;
}
