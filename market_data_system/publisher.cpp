#include "../SHM_MMAP/SHM.h"
#include "../SPSC_QUEUES/spsc_q3.cpp"
#include <boost/asio.hpp>
#include <spdlog/spdlog.h>
#include <thread>
#include <chrono>
#include <random>
#include <csignal>
#include <cstring>
#include <vector>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

using boost::asio::ip::tcp;

struct MarketData {
    char instrument[16];
    double bid;
    double ask;
    int64_t timestamp_ns;
};

static constexpr uint32_t MDS_CAPACITY = 1024;

struct MDSRingBuffer {
    std::atomic<uint32_t> pushPtr{0};
    std::atomic<uint32_t> popPtr{0};
    MarketData arr[MDS_CAPACITY];

    bool push(const MarketData& val) {
        uint32_t push = pushPtr.load(std::memory_order_relaxed);
        uint32_t pop = popPtr.load(std::memory_order_acquire);
        uint32_t next = (push + 1) % MDS_CAPACITY;
        if (next == pop) return false;
        arr[push] = val;
        pushPtr.store(next, std::memory_order_release);
        return true;
    }

    bool pop(MarketData& out) {
        uint32_t pop = popPtr.load(std::memory_order_relaxed);
        uint32_t push = pushPtr.load(std::memory_order_acquire);
        if (pop == push) return false;
        out = arr[pop];
        uint32_t next = (pop + 1) % MDS_CAPACITY;
        popPtr.store(next, std::memory_order_release);
        return true;
    }
};

volatile bool g_running = true;
void signal_handler(int) { g_running = false; }

constexpr uint16_t TCP_PORT = 9000;
const char* SHM_FILE = "/mds_ring_buffer";

std::string to_json(const MarketData& m) {
    char buf[256];
    snprintf(buf, sizeof(buf),
        R"({"instrument":"%s","bid":%.2f,"ask":%.2f,"timestamp_ns":%lld})",
        m.instrument, m.bid, m.ask, (long long)m.timestamp_ns);
    return std::string(buf);
}

inline uint64_t rdtsc() {
    uint32_t lo, hi;
    __asm__ __volatile__ ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

inline int64_t now_ns() {
    return static_cast<int64_t>(rdtsc());
}

int main() {
    std::signal(SIGINT, signal_handler);
    spdlog::info("=== Market Data Publisher (Process A) ===");

    int shm_fd = ::shm_open(SHM_FILE, O_CREAT | O_RDWR, 0777);
    if (shm_fd == -1) {
        spdlog::error("shm_open failed");
        return 1;
    }
    ::ftruncate(shm_fd, sizeof(MDSRingBuffer));
    void* ptr = ::mmap(nullptr, sizeof(MDSRingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    MDSRingBuffer* ring = new (ptr) MDSRingBuffer();
    spdlog::info("Shared memory created: {}", SHM_FILE);

    boost::asio::io_context io;
    tcp::acceptor acceptor(io, tcp::endpoint(tcp::v4(), TCP_PORT));
    acceptor.set_option(boost::asio::socket_base::reuse_address(true));
    acceptor.non_blocking(true);
    spdlog::info("TCP server on 127.0.0.1:{}", TCP_PORT);

    std::vector<std::shared_ptr<tcp::socket>> clients;

    std::mt19937 rng(42);
    std::uniform_real_distribution<double> price(2800.0, 2900.0);
    std::uniform_real_distribution<double> move(-0.25, 0.25);
    double bid = price(rng), ask = bid + 0.50;

    while (g_running) {
        boost::system::error_code ec;
        auto sock = std::make_shared<tcp::socket>(io);
        acceptor.accept(*sock, ec);
        if (!ec) {
            sock->set_option(tcp::no_delay(true));
            clients.push_back(sock);
            spdlog::info("Client connected ({})", clients.size());
        }

        bid += move(rng);
        ask = bid + 0.50;
        MarketData msg;
        strncpy(msg.instrument, "RELIANCE", 15);
        msg.bid = bid;
        msg.ask = ask;
        msg.timestamp_ns = now_ns();

        ring->push(msg);

        std::string json = to_json(msg) + "\n";
        for (auto it = clients.begin(); it != clients.end();) {
            boost::system::error_code wec;
            boost::asio::write(**it, boost::asio::buffer(json), wec);
            if (wec) {
                it = clients.erase(it);
            } else {
                ++it;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    ::munmap(ptr, sizeof(MDSRingBuffer));
    ::shm_unlink(SHM_FILE);
    spdlog::info("Publisher stopped");
    return 0;
}