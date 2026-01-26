#include <fmt/core.h>
#include <boost/asio.hpp>
#include <boost/asio/ip/tcp.hpp>

using boost::asio::ip::tcp;

int main() {
    boost::asio::io_context io;
    tcp::socket socket(io);

    socket.connect(tcp::endpoint(
        boost::asio::ip::make_address("127.0.0.1"), 9000));

    fmt::print("Connected to publisher.\n");

    char buf[1024];
    char line[4096];
    size_t used = 0;

    while (true) {
        size_t n = socket.read_some(boost::asio::buffer(buf));
        for (size_t i = 0; i < n; ++i) {
            char c = buf[i];
            if (c == '\n') {
                line[used] = 0;
                fmt::print("TCP: {}\n", line);
                used = 0;
            } else {
                if (used + 1 < sizeof(line))
                    line[used++] = c;
            }
        }
    }
}
