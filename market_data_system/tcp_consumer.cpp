#include <boost/asio.hpp>
#include <spdlog/spdlog.h>
#include <thread>
#include <chrono>
#include <csignal>
#include <ctime>
#include <cstring>

inline uint64_t rdtsc() {
    uint32_t lo, hi;
    __asm__ __volatile__ ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

using boost::asio::ip::tcp;

struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

volatile bool g_running = true;
void signal_handler(int) { g_running = false; }

constexpr uint16_t TCP_PORT = 9000;

MarketData from_json(const std::string& json) {
    MarketData m{};
    const char* p;
    if ((p = strstr(json.c_str(), "\"instrument\":\"")))
        sscanf(p + 14, "%15[^\"]", m.instrument);
    if ((p = strstr(json.c_str(), "\"bid\":")))
        sscanf(p + 6, "%lf", &m.bid);
    if ((p = strstr(json.c_str(), "\"ask\":")))
        sscanf(p + 6, "%lf", &m.ask);
    if ((p = strstr(json.c_str(), "\"timestamp_ns\":")))
        sscanf(p + 15, "%lld", (long long*)&m.timestamp_ns);
    return m;
}

std::string format_time(int64_t ns) {
    time_t sec = ns / 1000000000LL;
    int64_t nano = ns % 1000000000LL;
    struct tm t;
    localtime_r(&sec, &t);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%09lld",
        t.tm_hour, t.tm_min, t.tm_sec, (long long)nano);
    return std::string(buf);
}

int main() {
    std::signal(SIGINT, signal_handler);
    spdlog::info("=== TCP Consumer (Process C) ===");

    try {
        boost::asio::io_context io;
        tcp::socket socket(io);
        tcp::resolver resolver(io);

        spdlog::info("Connecting to 127.0.0.1:{}...", TCP_PORT);
        boost::asio::connect(socket, resolver.resolve("127.0.0.1", std::to_string(TCP_PORT)));
        socket.set_option(tcp::no_delay(true));
        spdlog::info("Connected!");

        boost::asio::streambuf buffer;
        while (g_running) {
            boost::system::error_code ec;
            boost::asio::read_until(socket, buffer, '\n', ec);
            if (ec) break;

            std::istream is(&buffer);
            std::string line;
            std::getline(is, line);

            if (!line.empty() && line[0] == '{') {
                MarketData m = from_json(line);
                spdlog::info("[{}] {} BID={:.2f} ASK={:.2f}",
                    format_time(m.timestamp_ns), m.instrument, m.bid, m.ask);
            }
        }
    } catch (std::exception& e) {
        spdlog::error("Error: {}", e.what());
        return 1;
    }

    spdlog::info("Consumer stopped");
    return 0;
}