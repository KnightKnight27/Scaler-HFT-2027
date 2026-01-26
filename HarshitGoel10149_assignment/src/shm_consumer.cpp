#include "defs.hpp"
#include "shm.hpp"
#include "fast_time.hpp"
#include "message.hpp"
#include "ring_spsc.hpp"
#include <iostream>
#include <vector>
#include <atomic>
#include <csignal>
#include <cstring>
#include <algorithm>
#include <unistd.h>
#include <x86intrin.h> // For _mm_pause

// Global variables
static volatile std::sig_atomic_t g_running = 1;

// Signal handler
void signal_handler(int signal)
{
    g_running = 0;
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
}

// Latency measurement
struct LatencyTracker
{
    std::vector<uint64_t> latencies;
    uint64_t count{0};
    uint64_t total_latency_ns{0};
    uint64_t min_latency_ns{UINT64_MAX};
    uint64_t max_latency_ns{0};

    void record(uint64_t latency_ns)
    {
        total_latency_ns += latency_ns;
        if (latency_ns < min_latency_ns)
            min_latency_ns = latency_ns;
        if (latency_ns > max_latency_ns)
            max_latency_ns = latency_ns;

        latencies.push_back(latency_ns);
        count++;

        // Print statistics every 1M messages
        if (count % 1000000 == 0)
        {
            print_statistics();
        }
    }

    void print_statistics()
    {
        if (latencies.empty())
            return;

        // Calculate percentiles
        std::sort(latencies.begin(), latencies.end());
        const uint64_t p50 = latencies[latencies.size() * 0.5];
        const uint64_t p90 = latencies[latencies.size() * 0.9];
        const uint64_t p99 = latencies[latencies.size() * 0.99];
        const uint64_t p999 = latencies[latencies.size() * 0.999];
        const uint64_t p9999 = latencies[latencies.size() * 0.9999];

        const uint64_t avg = total_latency_ns / count;

        std::cout << "\n=== Latency Statistics ===" << std::endl;
        std::cout << "Count: " << count << std::endl;
        std::cout << "Avg: " << avg << " ns" << std::endl;
        std::cout << "Min: " << min_latency_ns << " ns" << std::endl;
        std::cout << "Max: " << max_latency_ns << " ns" << std::endl;
        std::cout << "P50: " << p50 << " ns" << std::endl;
        std::cout << "P90: " << p90 << " ns" << std::endl;
        std::cout << "P99: " << p99 << " ns" << std::endl;
        std::cout << "P99.9: " << p999 << " ns" << std::endl;
        std::cout << "P99.99: " << p9999 << " ns" << std::endl;

        // Clear for next batch
        latencies.clear();
        total_latency_ns = 0;
        min_latency_ns = UINT64_MAX;
        max_latency_ns = 0;
    }
};

// Main consumer class
class SHMConsumer
{
private:
    MessageRingBuffer *ring_buffer_;
    LatencyTracker latency_tracker_;
    uint64_t message_count_{0};
    uint64_t last_stat_time_{0};
    uint64_t total_cycles_{0};

public:
    SHMConsumer() : ring_buffer_(nullptr) {}

    bool initialize()
    {
        std::cout << "Initializing SHM Consumer..." << std::endl;

        // Initialize fast time
        FastTime::init();

        // Get shared memory ring buffer
        ring_buffer_ = shm::get_ring_buffer<MessageRingBuffer>("/hft_md_ring");
        if (!ring_buffer_)
        {
            std::cerr << "Failed to get shared memory ring buffer" << std::endl;
            return false;
        }
        std::cout << "Connected to shared memory ring buffer" << std::endl;
        std::cout << "Buffer capacity: " << ring_buffer_->capacity() << std::endl;

        // Set signal handler
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        return true;
    }

    void run()
    {
        std::cout << "Starting SHM consumer main loop..." << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;

        // Optimization: Pre-allocate message array for batch processing
        Message batch_buffer[64];
        size_t batch_size = 0;

        // Warm-up
        for (int i = 0; i < 1000 && g_running; ++i)
        {
            process_single_message();
        }

        last_stat_time_ = FastTime::now_ns();

        // Main loop
        while (g_running)
        {
            const uint64_t start_cycle = rdtsc::rdtsc();

            // Try batch processing first
            batch_size = ring_buffer_->read_bulk(batch_buffer, 64);
            if (batch_size > 0)
            {
                process_batch(batch_buffer, batch_size);
                message_count_ += batch_size;
            }
            else
            {
                // Fallback to single message processing
                if (process_single_message())
                {
                    message_count_++;
                }
                else
                {
                    // No data available, pause to reduce CPU usage
                    _mm_pause();
                    usleep(1); // 1μs sleep to prevent 100% CPU when idle
                }
            }

            const uint64_t end_cycle = rdtsc::rdtsc();
            total_cycles_ += (end_cycle - start_cycle);

            // Print statistics every second
            const uint64_t now = FastTime::now_ns();
            if (now - last_stat_time_ >= 1000000000ULL)
            { // 1 second
                print_statistics();
                last_stat_time_ = now;
            }
        }

        // Final statistics
        latency_tracker_.print_statistics();
    }

    void cleanup()
    {
        std::cout << "Cleaning up SHM consumer..." << std::endl;

        // Print final statistics
        print_statistics();

        std::cout << "SHM consumer shutdown complete" << std::endl;
    }

private:
    FORCE_INLINE HOT_CODE bool process_single_message()
    {
        Message msg;
        if (!ring_buffer_->read(msg))
        {
            return false;
        }

        // Validate message
        if (!msg.is_valid())
        {
            std::cerr << "Invalid message received" << std::endl;
            return false;
        }

        // Measure latency (publish time to process time)
        const uint64_t now_ns = FastTime::now_ns();
        const uint64_t latency_ns = now_ns - msg.timestamp_ns;

        latency_tracker_.record(latency_ns);

        // Optional: Process message (e.g., update order book)
        process_message(msg);

        return true;
    }

    FORCE_INLINE HOT_CODE void process_batch(Message *messages, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            Message &msg = messages[i];

            if (!msg.is_valid())
            {
                std::cerr << "Invalid message in batch" << std::endl;
                continue;
            }

            // Measure latency
            const uint64_t now_ns = FastTime::now_ns();
            const uint64_t latency_ns = now_ns - msg.timestamp_ns;

            latency_tracker_.record(latency_ns);

            // Process message
            process_message(msg);
        }
    }

    FORCE_INLINE HOT_CODE void process_message(const Message &msg)
    {
        // Here you would typically:
        // 1. Update order book
        // 2. Calculate indicators
        // 3. Generate trading signals
        // 4. Risk checks

        // For now, just verify checksum (already done in is_valid())
        // and do a minimal computation to simulate work
        volatile double spread = msg.spread();
        volatile double mid = msg.mid();
        (void)spread;
        (void)mid;
    }

    void print_statistics()
    {
        const double avg_cycles = message_count_ > 0 ? static_cast<double>(total_cycles_) / message_count_ : 0;
        const double avg_latency_ns = rdtsc::tsc_to_ns(static_cast<uint64_t>(avg_cycles));

        std::cout << "\n=== SHM Consumer Statistics ===" << std::endl;
        std::cout << "Messages processed: " << message_count_ << std::endl;
        std::cout << "Avg processing cycles: " << avg_cycles << std::endl;
        std::cout << "Avg latency: " << avg_latency_ns << " ns" << std::endl;
        std::cout << "Buffer size: " << ring_buffer_->size() << std::endl;
        std::cout << "Buffer usage: " << (ring_buffer_->size() * 100.0 / ring_buffer_->capacity()) << "%" << std::endl;

        // Reset for next interval
        total_cycles_ = 0;
    }
};

int main()
{
    // Set high priority
    if (nice(-20) < 0)
    {
        std::cerr << "Warning: Could not set nice value (run as root)" << std::endl;
    }

    // Pin to CPU 1
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(1, &cpuset);
    if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) != 0)
    {
        std::cerr << "Warning: Could not set CPU affinity" << std::endl;
    }

    // Disable CPU frequency scaling for this CPU (best effort)
    if (system("echo performance > /sys/devices/system/cpu/cpu1/cpufreq/scaling_governor 2>/dev/null") != 0)
    {
        // Ignore failures - may not have permissions
    }

    SHMConsumer consumer;

    if (!consumer.initialize())
    {
        std::cerr << "Failed to initialize SHM consumer" << std::endl;
        return 1;
    }

    consumer.run();

    consumer.cleanup();

    return 0;
}