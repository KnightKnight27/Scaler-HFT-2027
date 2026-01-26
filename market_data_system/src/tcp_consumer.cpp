#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>
#include <chrono>

using boost::asio::ip::tcp;
using json = nlohmann::json;

int main() {
    try {
        boost::asio::io_context ioc;
        tcp::socket sock(ioc);
        tcp::resolver res(ioc);
        boost::asio::connect(sock, res.resolve("127.0.0.1", "9001"));

        fmt::print("tcp consumer connected\n");

        boost::asio::streambuf buf;
        std::string line;

        while (true) {
            boost::system::error_code ec;
            boost::asio::read_until(sock, buf, '\n', ec);
            if (ec) break;

            std::istream is(&buf);
            std::getline(is, line);

            auto j = json::parse(line);
            auto now = std::chrono::system_clock::now();
            time_t t = std::chrono::system_clock::to_time_t(now);
            struct tm *lt = localtime(&t);

            fmt::print("[{:02d}:{:02d}:{:02d}.{:09d}] {} B={:.2f} A={:.2f}\n",
                       lt->tm_hour, lt->tm_min, lt->tm_sec,
                       (uint64_t)j["ts"] % 1000000000ULL,
                       (std::string)j["symbol"], (double)j["bid"], (double)j["ask"]);
        }
    } catch (std::exception& e) {
        fmt::print("error: {}\n", e.what());
    }
    return 0;
}
