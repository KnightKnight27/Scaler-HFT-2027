/**
 * Process A - Market Data Publisher
 *
 * Generates dummy market data and publishes via:
 * 1. TCP loopback socket
 * 2. Shared memory ring buffer (lock-free SPSC)
 *
 * Performance optimizations:
 * - Cache-line aligned data structures
 * - Lock-free shared memory queue
 * - TCP_NODELAY for low-latency networking
 * - Nanosecond timestamps
 * - Optional CPU affinity (Linux)
 */

#include <csignal>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <random>

#include <fmt/core.h>
#include <fmt/chrono.h>
#include <fmt/color.h>
#include <nlohmann/json.hpp>

#include "common.hpp"
#include "logger.hpp"
#include "ring_buffer.hpp"
#include "shared_memory.hpp"
#include "tcp_server.hpp"

using json = nlohmann::json;

// Global flag for graceful shutdown
static volatile std::sig_atomic_t g_running = 1;
static mds::Logger g_logger;

void signal_handler(int signal) {
    (void)signal;
    g_running = 0;
}

/**
 * Market Data Generator
 * Generates realistic-looking bid/ask prices for financial instruments
 */
class MarketDataGenerator {
private:
    std::mt19937 rng_;
    std::uniform_real_distribution<double> price_change_;
    std::uniform_real_distribution<double> spread_;

    // Simulated instruments with base prices
    struct Instrument {
        const char* name;
        double base_price;
        double current_bid;
        double current_ask;
    };

    std::vector<Instrument> instruments_ = {
        {"RELIANCE", 2850.00, 2850.00, 2850.50},
        {"TCS", 3450.00, 3450.00, 3450.75},
        {"INFY", 1520.00, 1520.00, 1520.25},
        {"HDFC", 1650.00, 1650.00, 1650.50},
        {"ICICI", 980.00, 980.00, 980.25},
    };

    std::uniform_int_distribution<size_t> instrument_selector_;
    uint64_t sequence_num_ = 0;

public:
    MarketDataGenerator()
        : rng_(std::random_device{}())
        , price_change_(-0.50, 0.50)  // Price changes within +/- 0.50
        , spread_(0.25, 1.00)         // Spread between 0.25 and 1.00
        , instrument_selector_(0, instruments_.size() - 1)
    {}

    /**
     * Generate next market data update
     */
    mds::MarketData generate() {
        // Select a random instrument
        size_t idx = instrument_selector_(rng_);
        Instrument& inst = instruments_[idx];

        // Apply random price change
        double change = price_change_(rng_);
        inst.current_bid = std::max(inst.base_price * 0.9,
                                   std::min(inst.base_price * 1.1,
                                           inst.current_bid + change));

        // Calculate ask with spread
        double current_spread = spread_(rng_);
        inst.current_ask = inst.current_bid + current_spread;

        // Round to 2 decimal places
        inst.current_bid = std::round(inst.current_bid * 100.0) / 100.0;
        inst.current_ask = std::round(inst.current_ask * 100.0) / 100.0;

        // Create market data message
        mds::MarketData data;
        data.set_instrument(inst.name);
        data.bid = inst.current_bid;
        data.ask = inst.current_ask;
        data.timestamp_ns = mds::Clock::now_ns();
        data.sequence_num = ++sequence_num_;

        return data;
    }

    /**
     * Convert MarketData to JSON string
     */
    static std::string to_json(const mds::MarketData& data) {
        json j;
        j["instrument"] = data.instrument;
        j["bid"] = data.bid;
        j["ask"] = data.ask;
        j["timestamp_ns"] = data.timestamp_ns;
        j["sequence"] = data.sequence_num;
        return j.dump() + "\n";  // Newline delimiter for TCP
    }
};

int main(int argc, char* argv[]) {
    // Set up signal handlers
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // Parse command line arguments
    int publish_rate_hz = 1000;  // Default: 1000 messages per second
    int cpu_affinity = -1;       // Default: no affinity

    for (int i = 1; i < argc; i += 2) {
        if (i + 1 < argc) {
            std::string arg = argv[i];
            if (arg == "--rate") {
                publish_rate_hz = std::atoi(argv[i + 1]);
            } else if (arg == "--cpu") {
                cpu_affinity = std::atoi(argv[i + 1]);
            }
        }
    }

    // Initialize logger
    g_logger.init("publisher");

    g_logger.header("=== Market Data Publisher ===\n");
    g_logger.info("TCP Port: {}\n", mds::TCP_PORT);
    g_logger.info("Shared Memory: {}\n", mds::SHM_NAME);
    g_logger.info("Publish Rate: {} Hz\n", publish_rate_hz);
    g_logger.info("Ring Buffer Size: {} messages\n", mds::BUFFER_SIZE);
    g_logger.print("\n");

    // Set CPU affinity if requested (Linux only)
    if (cpu_affinity >= 0) {
        if (mds::CpuAffinity::set_affinity(cpu_affinity)) {
            g_logger.success("[INFO] CPU affinity set to core {}\n", cpu_affinity);
        } else {
            g_logger.warn("[WARN] Failed to set CPU affinity (may require root or Linux)\n");
        }
    }

    // Try to set high thread priority
    if (mds::CpuAffinity::set_thread_priority_high()) {
        g_logger.success("[INFO] Thread priority set to high (SCHED_FIFO)\n");
    }

    try {
        // Initialize shared memory
        g_logger.info("[INFO] Creating shared memory...\n");
        mds::SharedMemory shm(mds::SHM_NAME,
                             sizeof(mds::MarketDataRingBuffer),
                             mds::SharedMemory::Mode::CREATE);

        // Get pointer to ring buffer
        auto* ring_buffer = shm.as<mds::MarketDataRingBuffer>();

        // Initialize ring buffer
        new (ring_buffer) mds::MarketDataRingBuffer();
        ring_buffer->reset();

        // Try to lock pages in memory
        if (shm.lock_pages()) {
            g_logger.success("[INFO] Shared memory pages locked in RAM\n");
        }

        // Pre-fault all pages to avoid page faults in hot path
        shm.populate_pages();
        shm.prefetch();
        g_logger.success("[INFO] Shared memory pages pre-faulted and prefetched\n");

        // Initialize TCP server
        g_logger.info("[INFO] Starting TCP server on {}:{}...\n", mds::TCP_HOST, mds::TCP_PORT);
        mds::TcpServer tcp_server(mds::TCP_PORT);
        tcp_server.start();
        g_logger.success("[INFO] TCP server started\n");

        // Initialize market data generator
        MarketDataGenerator generator;

        // Calculate sleep duration between messages
        auto sleep_duration = std::chrono::nanoseconds(1'000'000'000 / publish_rate_hz);

        // Statistics
        uint64_t total_published = 0;
        uint64_t tcp_sent = 0;
        uint64_t shm_sent = 0;
        uint64_t shm_dropped = 0;
        auto stats_start = std::chrono::steady_clock::now();
        auto last_stats = stats_start;

        g_logger.success("[INFO] Publisher running. Press Ctrl+C to stop.\n\n");

        while (g_running) {
            // Accept any pending TCP connections
            tcp_server.accept_connections();

            // Generate market data
            mds::MarketData data = generator.generate();
            std::string json_str = MarketDataGenerator::to_json(data);

            // Publish to TCP clients
            size_t clients = tcp_server.broadcast(json_str.data(), json_str.size());
            tcp_sent += clients;

            // Publish to shared memory ring buffer
            if (ring_buffer->try_push(data)) {
                shm_sent++;
            } else {
                shm_dropped++;  // Buffer full
            }

            total_published++;

            // Print statistics every second
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_stats);
            if (elapsed.count() >= 1) {
                auto total_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    now - stats_start).count();
                double rate = total_published * 1000.0 / total_elapsed;

                g_logger.stats("[{}] Published: {} msgs | Rate: {:.1f}/s | TCP clients: {} | "
                          "SHM sent: {} | SHM dropped: {}\n",
                          mds::Clock::format_timestamp(mds::Clock::now_ns()),
                          total_published, rate, tcp_server.client_count(),
                          shm_sent, shm_dropped);

                last_stats = now;
            }

            // Sleep to maintain publish rate
            // Using sleep_for is acceptable here as we're not in the critical path
            std::this_thread::sleep_for(sleep_duration);
        }

        g_logger.info("\n[INFO] Shutting down...\n");
        g_logger.stats("[INFO] Total published: {} messages\n", total_published);
        g_logger.stats("[INFO] TCP sent: {}\n", tcp_sent);
        g_logger.stats("[INFO] SHM sent: {}, dropped: {}\n", shm_sent, shm_dropped);

    } catch (const std::exception& e) {
        g_logger.error("[ERROR] {}\n", e.what());
        return 1;
    }

    return 0;
}