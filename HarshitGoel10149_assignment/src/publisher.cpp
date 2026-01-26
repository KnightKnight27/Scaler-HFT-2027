#include "defs.hpp"
#include "shm.hpp"
#include "fast_time.hpp"
#include "tcp.hpp"
#include "message.hpp"
#include "ring_spsc.hpp"
#include <iostream>
#include <vector>
#include <atomic>
#include <csignal>
#include <cstring>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>

// Global variables for signal handling
static volatile std::sig_atomic_t g_running = 1;

// Signal handler
void signal_handler(int signal)
{
    g_running = 0;
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
}

// Instrument symbols (optimized as uint64_t)
static const uint64_t INSTRUMENTS[] = {
    0x45434E41494C4552, // "RELIANCE"
    0x00454C5449435348, // "HSTCIL" + padding
    0x00464E4954535449, // "ITSTNF" + padding
    0x0052545342414248, // "HBABSTR" + padding
};

static constexpr size_t NUM_INSTRUMENTS = sizeof(INSTRUMENTS) / sizeof(INSTRUMENTS[0]);

// Performance statistics
struct Stats
{
    std::atomic<uint64_t> messages_published{0};
    std::atomic<uint64_t> bytes_sent{0};
    std::atomic<uint64_t> shm_write_cycles{0};
    std::atomic<uint64_t> tcp_send_cycles{0};
    std::atomic<uint64_t> errors{0};
};

// Main publisher class
class Publisher
{
private:
    MessageRingBuffer *ring_buffer_;
    int tcp_socket_;
    int tcp_client_;
    Stats stats_;

    // Pre-allocated buffers
    char json_buffer_[256];
    struct mmsghdr tcp_msgs_[16];
    struct iovec tcp_iovs_[16];
    char tcp_buffers_[16][256];

public:
    Publisher() : ring_buffer_(nullptr), tcp_socket_(-1), tcp_client_(-1)
    {
        // Zero out all buffers first
        memset(tcp_msgs_, 0, sizeof(tcp_msgs_));
        memset(tcp_iovs_, 0, sizeof(tcp_iovs_));
        memset(tcp_buffers_, 0, sizeof(tcp_buffers_));

        // Initialize TCP buffers
        for (int i = 0; i < 16; ++i)
        {
            tcp_iovs_[i].iov_base = tcp_buffers_[i];
            tcp_iovs_[i].iov_len = 0;
            tcp_msgs_[i].msg_hdr.msg_iov = &tcp_iovs_[i];
            tcp_msgs_[i].msg_hdr.msg_iovlen = 1;
            tcp_msgs_[i].msg_hdr.msg_name = nullptr;
            tcp_msgs_[i].msg_hdr.msg_namelen = 0;
            tcp_msgs_[i].msg_hdr.msg_control = nullptr;
            tcp_msgs_[i].msg_hdr.msg_controllen = 0;
            tcp_msgs_[i].msg_hdr.msg_flags = 0;
        }
    }

    bool initialize()
    {
        std::cout << "Initializing HFT Publisher..." << std::endl;

        // Initialize fast time
        FastTime::init();

        // Create shared memory ring buffer
        shm::Config shm_config;
        shm_config.use_huge_pages = true;
        shm_config.lock_memory = true;

        ring_buffer_ = shm::create_ring_buffer<MessageRingBuffer>("/hft_md_ring", true, shm_config);
        if (!ring_buffer_)
        {
            std::cerr << "Failed to create shared memory ring buffer" << std::endl;
            return false;
        }
        std::cout << "Shared memory ring buffer created" << std::endl;

        // Create TCP server
        tcp::SocketConfig tcp_config;
        tcp_config.send_buffer_size = 64 * 1024 * 1024; // 64MB
        tcp_config.recv_buffer_size = 64 * 1024 * 1024; // 64MB
        tcp_config.no_delay = true;
        tcp_config.quick_ack = true;

        tcp_socket_ = tcp::create_server(9000, "127.0.0.1", tcp_config);
        if (tcp_socket_ < 0)
        {
            std::cerr << "Failed to create TCP server" << std::endl;
            return false;
        }

        std::cout << "TCP server listening on 127.0.0.1:9000" << std::endl;

        // Wait for client connection
        std::cout << "Waiting for TCP client connection..." << std::endl;
        while (g_running && tcp_client_ < 0)
        {
            tcp_client_ = tcp::accept_client(tcp_socket_, tcp_config);
            if (tcp_client_ < 0)
            {
                usleep(100000); // 100ms
            }
        }

        if (tcp_client_ >= 0)
        {
            std::cout << "TCP client connected" << std::endl;
        }

        // Set signal handler
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        return true;
    }

    void run()
    {
        std::cout << "Starting publisher main loop..." << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;

        uint64_t sequence = 0;
        uint64_t batch_counter = 0;
        uint64_t last_stat_time = FastTime::now_ns();

        // Warm-up loop
        for (int i = 0; i < 1000; ++i)
        {
            generate_and_publish(sequence++);
        }

        // Main loop
        while (g_running)
        {
            const uint64_t start_cycle = rdtsc::rdtsc();

            // Generate and publish message
            if (generate_and_publish(sequence++))
            {
                stats_.messages_published.fetch_add(1, std::memory_order_relaxed);
            }

            const uint64_t end_cycle = rdtsc::rdtsc();
            stats_.shm_write_cycles.fetch_add(end_cycle - start_cycle, std::memory_order_relaxed);

            // Batch TCP sends
            if (++batch_counter >= 16)
            {
                send_tcp_batch();
                batch_counter = 0;
            }

            // Print statistics every second
            const uint64_t now = FastTime::now_ns();
            if (now - last_stat_time >= 1000000000ULL)
            { // 1 second
                print_statistics();
                last_stat_time = now;
            }
        }
    }

    void cleanup()
    {
        std::cout << "Cleaning up publisher..." << std::endl;

        // Close TCP
        if (tcp_client_ >= 0)
        {
            tcp::close_socket(tcp_client_);
            tcp_client_ = -1;
        }

        if (tcp_socket_ >= 0)
        {
            tcp::close_socket(tcp_socket_);
            tcp_socket_ = -1;
        }

        // Final statistics
        print_statistics();

        std::cout << "Publisher shutdown complete" << std::endl;
    }

private:
    FORCE_INLINE HOT_CODE bool generate_and_publish(uint64_t sequence)
    {
        // Generate random-ish price
        const double base_price = 1000.0 + (sequence % 1000);
        const double spread = 0.5 + ((sequence % 100) * 0.01);

        // Create message
        Message msg;
        msg.instrument_u64 = INSTRUMENTS[sequence % NUM_INSTRUMENTS];
        msg.bid = base_price;
        msg.ask = base_price + spread;
        msg.timestamp_ns = FastTime::now_ns();
        msg.sequence = static_cast<uint32_t>(sequence);
        msg.venue_id = 1;
        msg.update_type = 0;
        msg.update_checksum();

        // Write to shared memory with spin wait for space (HFT style - brief spin)
        int retries = 0;
        while (!ring_buffer_->can_write())
        {
            if (++retries > 1000)
            {
                stats_.errors.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
            __builtin_ia32_pause(); // CPU pause for spin-wait
        }

        ring_buffer_->write(msg);

        // Prepare TCP buffer
        const size_t json_len = msg.to_json(tcp_buffers_[sequence % 16], 256);
        tcp_iovs_[sequence % 16].iov_len = json_len;

        return true;
    }

    FORCE_INLINE HOT_CODE void send_tcp_batch()
    {
        if (tcp_client_ < 0)
            return;

        const uint64_t start_cycle = rdtsc::rdtsc();

        // Send each message individually (more reliable than sendmmsg)
        for (int i = 0; i < 16; ++i)
        {
            if (tcp_iovs_[i].iov_len > 0)
            {
                ssize_t sent = tcp::send_data(tcp_client_, tcp_iovs_[i].iov_base, tcp_iovs_[i].iov_len);
                if (sent > 0)
                {
                    stats_.bytes_sent.fetch_add(sent, std::memory_order_relaxed);
                }
            }
        }

        const uint64_t end_cycle = rdtsc::rdtsc();
        stats_.tcp_send_cycles.fetch_add(end_cycle - start_cycle, std::memory_order_relaxed);

        // Reset buffers
        for (int i = 0; i < 16; ++i)
        {
            tcp_iovs_[i].iov_len = 0;
        }
    }

    void print_statistics()
    {
        const uint64_t messages = stats_.messages_published.load(std::memory_order_relaxed);
        const uint64_t shm_cycles = stats_.shm_write_cycles.load(std::memory_order_relaxed);
        const uint64_t tcp_cycles = stats_.tcp_send_cycles.load(std::memory_order_relaxed);
        const uint64_t errors = stats_.errors.load(std::memory_order_relaxed);

        const double shm_latency_ns = messages > 0 ? rdtsc::tsc_to_ns(shm_cycles / messages) : 0;
        const double tcp_latency_ns = messages > 0 ? rdtsc::tsc_to_ns(tcp_cycles / messages) : 0;

        std::cout << "\n=== Publisher Statistics ===" << std::endl;
        std::cout << "Messages: " << messages << " (" << messages / 1000000.0 << "M)" << std::endl;
        std::cout << "Throughput: " << (messages * sizeof(Message)) / (1024.0 * 1024.0) << " MB/s" << std::endl;
        std::cout << "SHM Latency: " << shm_latency_ns << " ns" << std::endl;
        std::cout << "TCP Latency: " << tcp_latency_ns << " ns" << std::endl;
        std::cout << "Errors: " << errors << std::endl;
        std::cout << "Buffer usage: " << ring_buffer_->size() << "/" << ring_buffer_->capacity() << std::endl;
    }
};

int main()
{
    // Set high priority
    if (nice(-20) < 0)
    {
        std::cerr << "Warning: Could not set nice value (run as root)" << std::endl;
    }

    // Pin to CPU 0
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    if (pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset) != 0)
    {
        std::cerr << "Warning: Could not set CPU affinity" << std::endl;
    }

    Publisher publisher;

    if (!publisher.initialize())
    {
        std::cerr << "Failed to initialize publisher" << std::endl;
        return 1;
    }

    publisher.run();

    publisher.cleanup();

    return 0;
}