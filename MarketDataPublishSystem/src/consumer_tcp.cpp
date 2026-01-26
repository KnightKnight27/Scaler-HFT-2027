#include "utils.h"
#include "tcp_utils.h"
#include <iostream>
#include <vector>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int main() {
    try {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            throw std::runtime_error("Socket creation failed");
        }

        sockaddr_in serv_addr{};
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(PORT);
        
        if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
            throw std::runtime_error("Invalid address/ Address not supported");
        }

        fmt::print("Connecting to TCP Publisher on port {}...\n", PORT);
        
        while (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            fmt::print("Publisher not found. Retrying in 1s...\n");
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        fmt::print("Connected via TCP.\n");
        
        char buffer[1024];
        while (true) {
            int valread = read(sock, buffer, 1024);
            if (valread <= 0) {
                fmt::print("Server disconnected.\n");
                break;
            }

            buffer[valread] = '\0';
            std::string received(buffer);

            try {
                auto j = json::parse(received);
                
                std::string instrument = j["instrument"];
                double bid = j["bid"];
                double ask = j["ask"];
                int64_t ts = j["timestamp_ns"];
                
                int64_t latency = now_ns() - ts;

                fmt::print("[{}] TCP MSG: {} BID={:.2f} ASK={:.2f} LATENCY={}ns\n", 
                    get_time_str(), 
                    instrument, 
                    bid, 
                    ask,
                    latency);
            } catch (const json::parse_error& e) {
                fmt::print(stderr, "JSON Parse Error (Packet fragmentation?): {}\n", e.what());
            }
        }
        
        close(sock);

    } catch (const std::exception& e) {
        fmt::print(stderr, "Error: {}\n", e.what());
    }
    return 0;
}