#include <iostream>
#define ASIO_STANDALONE
#include <asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/chrono.h>
#include <fmt/format.h>
#include "cpu_utils.h"

using asio::ip::tcp;

int main() {
    // Pin Process C to Core 2
    pin_thread(2);

    try {
        std::setvbuf(stdout, nullptr, _IONBF, 0);
        asio::io_context io_context;
        tcp::socket socket(io_context);
        tcp::resolver resolver(io_context);

        fmt::print("Connecting to TCP Publisher at 127.0.0.1:8080...\n");
        asio::connect(socket, resolver.resolve("127.0.0.1", "8080"));
        
        std::error_code ec;
        socket.set_option(tcp::no_delay(true), ec);
        socket.set_option(asio::socket_base::receive_buffer_size(65536), ec);
        
        #ifdef __linux__
        int quickack = 1;
        setsockopt(socket.native_handle(), IPPROTO_TCP, TCP_QUICKACK, &quickack, sizeof(quickack));
        #endif

        fmt::print("Connected!\n");

        asio::streambuf buffer;
        while (true) {
            // Read until newline
            asio::read_until(socket, buffer, "\n");
            
            std::istream is(&buffer);
            std::string line;
            std::getline(is, line);
            
            if (line.empty()) continue;

            try {
                auto j = nlohmann::json::parse(line);
                
                auto now = std::chrono::system_clock::now();
                fmt::print("[{:%H:%M:%S}] {} BID={:.2f} ASK={:.2f} [TCP]\n", 
                           now, 
                           j["instrument"].get<std::string>(), 
                           j["bid"].get<double>(), 
                           j["ask"].get<double>());
            } catch (const std::exception& e) {
                 fmt::print(stderr, "JSON Parse Error: {}\n", e.what());
            }
        }
    } catch (const std::exception& e) {
        fmt::print(stderr, "Consumer TCP Error: {}\n", e.what());
    }

    return 0;
}
