#include <boost/asio.hpp>
#include <fmt/core.h>
#include <atomic>
#include <csignal>
#include <random>
#include <thread>
#include <vector>
#include "../common/message.hpp"
#include "../common/ring_buffer.hpp"
#include "../common/shared_memory.hpp"
#include "../common/timestamp.hpp"
#include "../common/cpu_affinity.hpp"
#include "../common/socket_opts.hpp"

using boost::asio::ip::tcp;
using namespace market_data;

static std::atomic<bool> g_running{true};
void signal_handler(int) { g_running.store(false, std::memory_order_relaxed); }

class TcpSession : public std::enable_shared_from_this<TcpSession> {
public:
    explicit TcpSession(tcp::socket socket) : socket_(std::move(socket)) { optimize_socket(socket_); }
    void send(const std::string& data) {
        auto self = shared_from_this();
        boost::asio::async_write(socket_, boost::asio::buffer(data + "\n"),
            [self](boost::system::error_code, std::size_t) {});
    }
    bool is_open() const { return socket_.is_open(); }
private:
    tcp::socket socket_;
};

class TcpServer {
public:
    TcpServer(boost::asio::io_context& io, uint16_t port) : acceptor_(io, tcp::endpoint(tcp::v4(), port)) {
        optimize_acceptor(acceptor_);
        accept();
    }
    void broadcast(const std::string& data) {
        sessions_.erase(std::remove_if(sessions_.begin(), sessions_.end(),
            [](const auto& s) { return !s->is_open(); }), sessions_.end());
        for (auto& s : sessions_) s->send(data);
    }
    size_t client_count() const { return sessions_.size(); }
private:
    void accept() {
        acceptor_.async_accept([this](boost::system::error_code ec, tcp::socket socket) {
            if (!ec) sessions_.push_back(std::make_shared<TcpSession>(std::move(socket)));
            accept();
        });
    }
    tcp::acceptor acceptor_;
    std::vector<std::shared_ptr<TcpSession>> sessions_;
};

class MarketDataGenerator {
public:
    MarketDataGenerator() : rng_(std::random_device{}()),
        prices_{2850.0, 3500.0, 1450.0, 1650.0, 950.0, 580.0, 1200.0, 1800.0, 2400.0, 1350.0} {}
    Message generate() {
        static const char* insts[] = {"RELIANCE","TCS","INFY","HDFC","ICICIBANK","SBIN","BHARTIARTL","KOTAKBANK","LT","HCLTECH"};
        int i = dist_inst_(rng_);
        prices_[i] = std::clamp(prices_[i] + dist_delta_(rng_), 100.0, 5000.0);
        Message m; std::strncpy(m.instrument, insts[i], 15);
        m.bid = prices_[i]; m.ask = prices_[i] + dist_spread_(rng_); m.timestamp_ns = get_timestamp_ns();
        return m;
    }
private:
    std::mt19937 rng_;
    std::vector<double> prices_;
    std::uniform_int_distribution<int> dist_inst_{0, 9};
    std::uniform_real_distribution<double> dist_delta_{-2.0, 2.0}, dist_spread_{0.05, 0.50};
};

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler); std::signal(SIGTERM, signal_handler);
    int cpu = 0; uint16_t port = 9000; int rate_us = 100;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--cpu" && i+1 < argc) cpu = std::stoi(argv[++i]);
        else if (arg == "--port" && i+1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--rate" && i+1 < argc) rate_us = std::stoi(argv[++i]);
    }
    try {
        set_cpu_affinity(cpu); set_realtime_priority();
        SharedMemory shm(sizeof(RingBuffer), true);
        RingBuffer* rb = shm.get_as<RingBuffer>(); rb->init();
        boost::asio::io_context io; TcpServer server(io, port);
        std::thread io_thread([&]() { set_cpu_affinity((cpu+1) % get_cpu_count()); io.run(); });
        MarketDataGenerator gen;
        uint64_t cnt = 0, ok = 0, fail = 0;
        int64_t last = get_timestamp_ns();
        fmt::print("Publisher started on port {} (Ctrl+C to stop)\n", port);
        while (g_running.load(std::memory_order_relaxed)) {
            Message m = gen.generate();
            if (rb->push(m)) ++ok; else ++fail;
            server.broadcast(m.to_json());
            ++cnt;
            int64_t now = get_timestamp_ns();
            if (now - last >= 1'000'000'000LL) {
                fmt::print("{} msgs={} shm_ok={} shm_drop={} tcp={}\n", format_timestamp(now), cnt, ok, fail, server.client_count());
                last = now;
            }
            if (rate_us > 0) std::this_thread::sleep_for(std::chrono::microseconds(rate_us));
        }
        fmt::print("Total: {} ok={} drop={}\n", cnt, ok, fail);
        io.stop(); io_thread.join();
    } catch (const std::exception& e) { fmt::print(stderr, "Error: {}\n", e.what()); return 1; }
    return 0;
}
