#include "include/message.h"
#include "include/logger.h"
#include <boost/asio.hpp>
#include <fmt/core.h>
#include <string>
#include <chrono>
#include <thread>
#include <signal.h>

using boost::asio::ip::tcp;

volatile bool running = true;

void signal_handler(int) {
    running = false;
}

int main(int argc, char* argv[]) {
    // Setup signal handler for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    short port = 9000;
    bool verbose = false;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        }
    }
    
    Logger logger("tcp_consumer");
    
    try {
        logger.logf("Starting TCP Consumer\n");
        logger.logf("  Connecting to 127.0.0.1:{}\n", port);
        
        boost::asio::io_context io;
        tcp::socket socket(io);
        tcp::resolver resolver(io);
        
        // Connect to publisher
        boost::asio::connect(socket, resolver.resolve("127.0.0.1", std::to_string(port)));
        
        // Disable Nagle's algorithm
        tcp::no_delay option(true);
        socket.set_option(option);
        
        logger.logf("Connected to publisher\n");
        logger.logf("Waiting for messages...\n\n");
        logger.logf("  Log file: {}\n", logger.get_log_file_path());
        
        std::string buffer;
        size_t message_count = 0;
        auto start_time = std::chrono::steady_clock::now();
        
        while (running) {
            boost::system::error_code ec;
            char data[4096];
            size_t length = socket.read_some(boost::asio::buffer(data), ec);
            
            if (ec == boost::asio::error::eof) {
                logger.logf("Connection closed by publisher\n");
                break;
            } else if (ec) {
                logger.logf_error("Read error: {}\n", ec.message());
                break;
            }
            
            // Append to buffer
            buffer.append(data, length);
            
            // Process complete messages (newline-separated)
            size_t pos = 0;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                std::string json_line = buffer.substr(0, pos);
                buffer.erase(0, pos + 1);
                
                if (!json_line.empty()) {
                    try {
                        Message msg = Message::from_json(json_line);
                        message_count++;
                        
                        // Format timestamp for display
                        auto now = std::chrono::system_clock::now();
                        auto time_t = std::chrono::system_clock::to_time_t(now);
                        auto duration = now.time_since_epoch();
                        auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            duration - std::chrono::duration_cast<std::chrono::seconds>(duration)
                        ).count();
                        
                        // Format: [HH:MM:SS.ns] INSTRUMENT BID=price ASK=price
                        std::tm* tm_info = std::localtime(&time_t);
                        logger.logf("[{:02d}:{:02d}:{:02d}.{:09d}] {} BID={:.2f} ASK={:.2f}\n",
                            tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec, nanos,
                            msg.instrument, msg.bid, msg.ask);
                        
                        if (verbose && message_count % 1000 == 0) {
                            auto elapsed = std::chrono::steady_clock::now() - start_time;
                            auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();
                            if (elapsed_sec > 0) {
                                double msg_per_sec = static_cast<double>(message_count) / elapsed_sec;
                                logger.logf("  [Stats] Messages: {}, Rate: {:.2f} msg/s\n", 
                                    message_count, msg_per_sec);
                            }
                        }
                    } catch (const std::exception& e) {
                        logger.logf_error("Failed to parse message: {}\n", e.what());
                    }
                }
            }
        }
        
        logger.logf("\nShutting down. Total messages received: {}\n", message_count);
        
    } catch (std::exception& e) {
        logger.logf_error("Error: {}\n", e.what());
        return 1;
    }
    
    return 0;
}
