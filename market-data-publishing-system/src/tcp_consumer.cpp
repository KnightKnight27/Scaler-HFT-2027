#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>

#include "clock.hpp"
#include "cpu_affinity.hpp"

using json = nlohmann::json;
using tcp = boost::asio::ip::tcp;
using namespace mds;

int main() {
    pin_to_cpu(2);
    set_realtime(48);

    boost::asio::io_context io;
    tcp::socket sock(io);

    sock.connect({boost::asio::ip::make_address("127.0.0.1"), 9000});
    sock.set_option(tcp::no_delay(true));

    std::array<char,4096> buf;
    std::string acc;

    fmt::print("TCP consumer running\n");

    while (true) {
        size_t n = sock.read_some(boost::asio::buffer(buf));
        acc.append(buf.data(), n);

        size_t pos;
        while ((pos = acc.find('\n')) != std::string::npos) {
            auto line = acc.substr(0, pos);
            acc.erase(0, pos + 1);

            auto j = json::parse(line);
            auto timestamp_ns = j["timestamp_ns"].get<int64_t>();
            auto lat = now_ns() - timestamp_ns;

            fmt::print("[{}] {} BID={} ASK={} ({}ns)\n",
                format_time(timestamp_ns),
                j["instrument"].get<std::string>(),
                j["bid"].get<double>(),
                j["ask"].get<double>(),
                lat);
        }
    }
}
