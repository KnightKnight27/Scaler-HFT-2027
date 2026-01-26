#include <iostream>
#include <chrono>
#include <thread>
#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>
#include <fmt/chrono.h>
#include "market_data.hpp"

using boost::asio::ip::tcp;
using json = nlohmann::json;

int main() {
    try {
        boost::asio::io_context io_context;
        tcp::socket socket(io_context);
        tcp::resolver resolver(io_context);
        
        fmt::print("TCP Consumer started. Connecting to publisher...\n");
        boost::asio::connect(socket, resolver.resolve("127.0.0.1", "9000"));
        socket.set_option(tcp::no_delay(true));
        fmt::print("Connected to Publisher.\n");

        boost::asio::streambuf buffer;
        while (true) {
            boost::system::error_code ec;
            boost::asio::read_until(socket, buffer, '\n', ec);
            
            if (ec) {
                fmt::print("TCP connection closed: {}\n", ec.message());
                break;
            }

            std::istream is(&buffer);
            std::string line;
            std::getline(is, line);

            if (!line.empty()) {
                auto j = json::parse(line);
                uint64_t ts = j["timestamp_ns"];
                
                auto now = std::chrono::high_resolution_clock::now();
                auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();

                fmt::print("[TCP] [{}] {} BID={:.2f} ASK={:.2f} (Latency: {} ns)\n",
                           now_ns, j["instrument"].get<std::string>(), 
                           j["bid"].get<double>(), j["ask"].get<double>(), 
                           now_ns - ts);
            }
        }
    } catch (const std::exception& e) {
        fmt::print("Error: {}\n", e.what());
    }
    return 0;
}
