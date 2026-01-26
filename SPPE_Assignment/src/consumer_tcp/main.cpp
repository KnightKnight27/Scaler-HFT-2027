#include <numa.h>
#include <numaif.h>
#include "../common/MarketMessage_generated.h"
#include <boost/asio/ip/tcp.hpp>
#include "../common/logger.h"
#include <vector>
#include <thread>
#include <sched.h>

constexpr size_t MAX_MSG_SIZE = 512;
constexpr char SERVER_ADDR[] = "127.0.0.1";
constexpr uint16_t SERVER_PORT = 9000;

int main() {
    if (numa_available() < 0) {
        HFT_LOG_ERROR("NUMA not available on this system.");
        return 1;
    }
    int node = 0;
    struct bitmask* cpus = numa_allocate_cpumask();
    numa_node_to_cpus(node, cpus);
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    for (int i = 0; i < cpus->size; ++i) {
        if (numa_bitmask_isbitset(cpus, i)) {
            CPU_SET(i, &cpuset);
        }
    }
    sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);
    numa_free_cpumask(cpus);


    boost::asio::io_context io_ctx;
    boost::asio::ip::tcp::socket socket(io_ctx);
    boost::asio::ip::tcp::endpoint endpoint(boost::asio::ip::make_address(SERVER_ADDR), SERVER_PORT);
    boost::system::error_code ec;
    while (true) {
        socket.connect(endpoint, ec);
        if (!ec) {
            HFT_LOG_INFO("Connected to TCP publisher at {}:{}", SERVER_ADDR, SERVER_PORT);
            break;
        }
        HFT_LOG_ERROR("TCP connect error: {}. Retrying in 1s...", ec.message());
        std::this_thread::sleep_for(std::chrono::seconds(1));
        socket.close();
        socket = boost::asio::ip::tcp::socket(io_ctx);
    }
    socket.set_option(boost::asio::ip::tcp::no_delay(true));
    socket.non_blocking(true);

    std::vector<uint8_t> buf;
    buf.reserve(4096);
    while (true) {
        uint8_t temp[1024];
        size_t n = 0;
        while (n == 0) {
            n = socket.read_some(boost::asio::buffer(temp, sizeof(temp)), ec);
            if (ec == boost::asio::error::would_block || ec == boost::asio::error::try_again) {
                asm volatile("pause" ::: "memory");
                continue;
            }
            if (ec) {
                HFT_LOG_ERROR("TCP read error: {}", ec.message());
                return 1;
            }
        }
        buf.insert(buf.end(), temp, temp + n);
        while (buf.size() >= sizeof(uint32_t)) {
            uint32_t msg_size = 0;
            std::memcpy(&msg_size, buf.data(), sizeof(uint32_t));
            if (buf.size() < sizeof(uint32_t) + msg_size) {
                break;
            }
            const MarketMessage* msg = GetMarketMessage(buf.data() + sizeof(uint32_t));
            if (msg) {
                std::string ts = TscClock::format_ns(msg->timestamp_ns());
                HFT_LOG_INFO("{} {} BID={:.2f} ASK={:.2f}", ts, msg->instrument()->str(), msg->bid(), msg->ask());
            }
            buf.erase(buf.begin(), buf.begin() + sizeof(uint32_t) + msg_size);
        }
    }
    return 0;
}
