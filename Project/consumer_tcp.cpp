#include <boost/asio.hpp>
#include <iostream>
#include <string>
#include <nlohmann/json.hpp>
#include <fmt/core.h>
#include <chrono>
#include <cstring>
#include <thread>

using tcp = boost::asio::ip::tcp;

int main() {
    std::this_thread::sleep_for(std::chrono::seconds(1)); // wait for server
    boost::asio::io_context ioc;
    tcp::resolver resolver{ioc};
    auto endpoints = resolver.resolve("127.0.0.1", "8080");
    tcp::socket socket{ioc};
    boost::asio::connect(socket, endpoints);
    boost::asio::streambuf buffer;
    while (true) {
        boost::system::error_code ec;
        size_t bytes = boost::asio::read_until(socket, buffer, '\n', ec);
        if (ec) break;
        std::istream is(&buffer);
        std::string line;
        std::getline(is, line);
        if (line.empty()) continue;
        try {
            auto j = nlohmann::json::parse(line);
            std::string instrument = j["instrument"];
            double bid = j["bid"];
            double ask = j["ask"];
            uint64_t ts = j["timestamp_ns"];
            auto tp = std::chrono::system_clock::time_point{std::chrono::nanoseconds{ts}};
            auto time_t = std::chrono::system_clock::to_time_t(tp);
            std::tm tm = *std::localtime(&time_t);
            auto ns_part = ts % 1000000000ULL;
            fmt::print("[{:02d}:{:02d}:{:02d}.{}] {} BID={} ASK={}\n", tm.tm_hour, tm.tm_min, tm.tm_sec, ns_part, instrument, bid, ask);
        } catch (const std::exception& e) {
            std::cerr << "Parse error: " << e.what() << " Line: '" << line << "'" << std::endl;
            break;
        }
    }
    return 0;
}