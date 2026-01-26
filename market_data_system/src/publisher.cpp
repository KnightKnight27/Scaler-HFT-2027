#include "ring_buffer.h"

#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <fmt/core.h>

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <x86intrin.h>

#include <chrono>
#include <random>
#include <thread>
#include <vector>

using boost::asio::ip::tcp;
using json = nlohmann::json;

static constexpr int PORT = 9001;
static constexpr int TICK_RATE = 300;
static constexpr const char* SHM_PATH = "/market_data_shm";
static constexpr double FREQ = 2.6e9;

static const std::vector<std::string> SYMBOLS = {
    "RELIANCE", "TCS", "INFY", "HDFC", "ICICI"
};

RingBuffer* shm_ptr = nullptr;
std::vector<std::shared_ptr<tcp::socket>> clients;

void start_accept(tcp::acceptor& acceptor) {
    acceptor.async_accept([&acceptor](boost::system::error_code ec, tcp::socket socket) {
        if (!ec) {
            auto s = std::make_shared<tcp::socket>(std::move(socket));
            clients.push_back(s);
            fmt::print("new client connected. count: {}\n", clients.size());
        }
        start_accept(acceptor);
    });
}

int main() {
    int fd = shm_open(SHM_PATH, O_CREAT | O_RDWR, 0777);
    if (fd == -1) {
        perror("shm_open");
        return 1;
    }
    ftruncate(fd, sizeof(RingBuffer));

    void* ptr = mmap(NULL, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    shm_ptr = new (ptr) RingBuffer();

    boost::asio::io_context ioc;
    tcp::acceptor acceptor(ioc, tcp::endpoint(tcp::v4(), PORT));
    start_accept(acceptor);

    std::thread t([&ioc]() { ioc.run(); });

    fmt::print("publisher live on {}. rate: {}hz\n", PORT, TICK_RATE);

    std::mt19937 gen(time(NULL));
    std::uniform_int_distribution<> inst_dist(0, SYMBOLS.size() - 1);
    std::uniform_real_distribution<> price_dist(1000.0, 3000.0);
    std::uniform_real_distribution<> spread_dist(0.1, 0.5);

    auto delay = std::chrono::microseconds(1000000 / TICK_RATE);

    while (true) {
        auto t0 = std::chrono::steady_clock::now();

        Message m;
        memset(m.instrument, 0, 16);
        strncpy(m.instrument, SYMBOLS[inst_dist(gen)].c_str(), 15);
        
        double p = price_dist(gen);
        double s = spread_dist(gen);
        m.bid = p - s/2;
        m.ask = p + s/2;
        m.timestamp_ns = (uint64_t)(__rdtsc() * (1e9 / FREQ));

        shm_ptr->push(m);

        json j = {
            {"symbol", m.instrument},
            {"bid", m.bid},
            {"ask", m.ask},
            {"ts", m.timestamp_ns}
        };
        std::string payload = j.dump() + "\n";

        for (auto it = clients.begin(); it != clients.end(); ) {
            boost::system::error_code ec;
            boost::asio::write(**it, boost::asio::buffer(payload), ec);
            if (ec) it = clients.erase(it);
            else ++it;
        }

        auto t1 = std::chrono::steady_clock::now();
        if ((t1 - t0) < delay) {
            std::this_thread::sleep_for(delay - (t1 - t0));
        }
    }

    ioc.stop();
    t.join();
    return 0;
}
