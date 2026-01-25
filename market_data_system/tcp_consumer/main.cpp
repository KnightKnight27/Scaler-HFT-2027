#include <boost/asio.hpp>
#include <fmt/core.h>
#include <atomic>
#include <csignal>
#include <cstring>
#include <thread>
#include <algorithm>
#include <vector>
#include "../common/timestamp.hpp"
#include "../common/cpu_affinity.hpp"
#include "../common/socket_opts.hpp"

using boost::asio::ip::tcp;
using namespace market_data;

static std::atomic<bool> g_running{true};
void signal_handler(int) { g_running.store(false, std::memory_order_relaxed); }

class LatencyStats {
public:
    void record(int64_t lat) { lats_.push_back(lat); total_ += lat; if (lat < min_) min_ = lat; if (lat > max_) max_ = lat; }
    void print() const {
        if (lats_.empty()) return;
        auto sorted = lats_; std::sort(sorted.begin(), sorted.end());
        fmt::print("\nLatency: min={} max={} avg={:.0f} p50={} p95={} p99={} ns\n",
            min_, max_, (double)total_/lats_.size(),
            sorted[sorted.size()*50/100], sorted[sorted.size()*95/100], sorted[sorted.size()*99/100]);
    }
private:
    std::vector<int64_t> lats_; int64_t total_ = 0, min_ = INT64_MAX, max_ = 0;
};

struct ParsedMsg {
    char inst[16]; double bid, ask; int64_t ts;
    bool parse(const std::string& json) {
        auto find_str = [&](const char* k) { auto p = json.find(std::string("\"") + k + "\":\""); if (p == std::string::npos) return std::string(); p += strlen(k) + 4; return json.substr(p, json.find("\"", p) - p); };
        auto find_num = [&](const char* k) { auto p = json.find(std::string("\"") + k + "\":"); return p == std::string::npos ? 0.0 : std::stod(json.substr(p + strlen(k) + 3)); };
        auto find_long = [&](const char* k) { auto p = json.find(std::string("\"") + k + "\":"); return p == std::string::npos ? 0LL : std::stoll(json.substr(p + strlen(k) + 3)); };
        auto s = find_str("instrument"); if (s.empty()) return false;
        std::strncpy(inst, s.c_str(), 15); inst[15] = 0; bid = find_num("bid"); ask = find_num("ask"); ts = find_long("timestamp_ns");
        return true;
    }
};

class TcpClient {
public:
    TcpClient(boost::asio::io_context& io, const std::string& host, uint16_t port, bool verb, LatencyStats& stats)
        : socket_(io), host_(host), port_(port), verbose_(verb), stats_(stats) {}
    bool connect() {
        try {
            tcp::resolver r(socket_.get_executor());
            boost::asio::connect(socket_, r.resolve(host_, std::to_string(port_)));
            optimize_socket(socket_);
            return true;
        } catch (...) { return false; }
    }
    void start() { read(); }
    uint64_t count() const { return cnt_; }
private:
    void read() {
        boost::asio::async_read_until(socket_, buf_, '\n', [this](boost::system::error_code ec, std::size_t) {
            if (!ec) {
                std::istream is(&buf_); std::string line; std::getline(is, line);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                ParsedMsg m;
                if (m.parse(line)) {
                    int64_t lat = get_timestamp_ns() - m.ts;
                    stats_.record(lat);
                    if (verbose_) fmt::print("{} {} BID={:.2f} ASK={:.2f} lat={}ns\n", format_timestamp(m.ts), m.inst, m.bid, m.ask, lat);
                    ++cnt_;
                }
                if (g_running) read();
            }
        });
    }
    tcp::socket socket_; std::string host_; uint16_t port_; bool verbose_;
    LatencyStats& stats_; boost::asio::streambuf buf_; uint64_t cnt_ = 0;
};

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler); std::signal(SIGTERM, signal_handler);
    std::string host = "127.0.0.1"; uint16_t port = 9000; int cpu = 3; bool verbose = false;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--host" && i+1 < argc) host = argv[++i];
        else if (arg == "--port" && i+1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--cpu" && i+1 < argc) cpu = std::stoi(argv[++i]);
        else if (arg == "-v") verbose = true;
    }
    try {
        set_cpu_affinity(cpu); set_realtime_priority();
        boost::asio::io_context io; LatencyStats stats;
        TcpClient client(io, host, port, verbose, stats);
        while (g_running && !client.connect()) std::this_thread::sleep_for(std::chrono::seconds(1));
        if (!g_running) return 0;
        fmt::print("TCP Consumer connected to {}:{} (Ctrl+C to stop)\n", host, port);
        client.start();
        auto guard = boost::asio::make_work_guard(io);
        std::thread t([&]() { io.run(); });
        while (g_running) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        fmt::print("Total: {}\n", client.count()); stats.print();
        guard.reset(); io.stop(); t.join();
    } catch (const std::exception& e) { fmt::print(stderr, "Error: {}\n", e.what()); return 1; }
    return 0;
}
