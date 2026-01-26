#include <asio.hpp>
#include <fmt/core.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

using asio::ip::tcp;

int main() {
    try {
        asio::io_context io_context;
        tcp::socket socket(io_context);
        tcp::resolver resolver(io_context);
        
        fmt::print("Connecting to TCP Publisher at 127.0.0.1:8080...\n");
        // Retry connection loop
        while(true) {
            try {
                asio::connect(socket, resolver.resolve("127.0.0.1", "8080"));
                break;
            } catch (...) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                fmt::print("Retrying connection...\n");
            }
        }
        
        // Disable Nagle
        socket.set_option(tcp::no_delay(true));

        fmt::print("Connected. Receiving data...\n");

        asio::streambuf buffer;
        
        while (true) {
            // Read until newline
            size_t n = asio::read_until(socket, buffer, "\n");
            std::istream is(&buffer);
            std::string line;
            std::getline(is, line);
            
            if (!line.empty()) {
                // Try parse
                try {
                    auto j = nlohmann::json::parse(line);
                    std::string instrument = j["instrument"];
                    double bid = j["bid"];
                    double ask = j["ask"];
                    int64_t ts = j["timestamp_ns"];
                    
                    fmt::print("[{}] {} BID={:.2f} ASK={:.2f}\n", ts, instrument, bid, ask);
                } catch (const nlohmann::json::parse_error& pe) {
                    fmt::print(stderr, "JSON Parse Error: {}\n", pe.what());
                }
            }
        }
    } catch (std::exception& e) {
        fmt::print(stderr, "Consumer TCP Error: {}\n", e.what());
    }
    return 0;
}
