#include <boost/asio.hpp>
#include <fmt/core.h>
#include <array>
#include "TcpSession.h" 
using boost::asio::ip::tcp;

int main() {
    boost::asio::io_context io;
    tcp::socket sock(io);
    sock.connect(tcp::endpoint(boost::asio::ip::address_v4::loopback(), 9000));

    std::array<char, SLOT_SIZE> buf;
    while (true) {
        boost::system::error_code ec;
        size_t n = sock.read_some(boost::asio::buffer(buf), ec);
        if (!ec) {
            auto now_ns = std::chrono::high_resolution_clock::now().time_since_epoch().count();
            fmt::print("[{}] {}\n", now_ns, std::string(buf.data(), n));
        }
    }
}
