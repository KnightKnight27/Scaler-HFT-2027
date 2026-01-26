#include "publisher.h"
#include "../common/hft_clock.h"
#include "../common/tcp_optimizer.h"
#include "../common/cpu_affinity.h"

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <thread>
#include <random>
#include <fmt/format.h>

// TCP Session Implementation
TCPSession::TCPSession(tcp::socket socket, Publisher* publisher)
    : socket_(std::move(socket)), publisher_(publisher) {}

void TCPSession::start() {
    // Apply TCP optimizations
    TCPOptimizer::optimize_socket(socket_.native_handle());
    fmt::print("[TCP] New client connected\n");
}

void TCPSession::async_send(const std::string& data) {
    if (!active_) return;

    // Simple non-blocking write (in production, use a queue for buffering)
    bool expected = false;
    if (writing_.compare_exchange_strong(expected, true)) {
        write_buffer_ = data;
        do_write();
    }
}

void TCPSession::do_write() {
    auto self = shared_from_this();
    boost::asio::async_write(
        socket_,
        boost::asio::buffer(write_buffer_),
        [this, self](boost::system::error_code ec, std::size_t /*length*/) {
            writing_.store(false);
            if (ec) {
                fmt::print(stderr, "[TCP] Write error: {}, closing connection\n",
                          ec.message());
                active_.store(false);
                socket_.close();
                if (publisher_) {
                    publisher_->remove_session(this);
                }
            }
        }
    );
}

// Publisher Implementation
Publisher::Publisher() : shm_fd_(-1), shm_region_(nullptr) {}

Publisher::~Publisher() {
    stop();
    cleanup_shared_memory();
}

void Publisher::init_shared_memory() {
    // Create shared memory object
    shm_fd_ = shm_open(config::SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd_ < 0) {
        throw std::runtime_error(
            fmt::format("Failed to create shared memory: {}", strerror(errno))
        );
    }

    // Set size
    size_t shm_size = sizeof(SharedMemoryRegion);
    if (ftruncate(shm_fd_, shm_size) < 0) {
        close(shm_fd_);
        shm_unlink(config::SHM_NAME);
        throw std::runtime_error(
            fmt::format("Failed to set shared memory size: {}", strerror(errno))
        );
    }

    // Map to process address space
    void* ptr = mmap(nullptr, shm_size, PROT_READ | PROT_WRITE,
                     MAP_SHARED, shm_fd_, 0);
    if (ptr == MAP_FAILED) {
        close(shm_fd_);
        shm_unlink(config::SHM_NAME);
        throw std::runtime_error(
            fmt::format("Failed to map shared memory: {}", strerror(errno))
        );
    }

    // Use placement new to initialize the ring buffer in shared memory
    shm_region_ = new (ptr) SharedMemoryRegion();

    fmt::print("[SHM] Shared memory created: {}\n", config::SHM_NAME);
    fmt::print("[SHM] Ring buffer capacity: {}\n", config::RING_BUFFER_CAPACITY);
}

void Publisher::cleanup_shared_memory() {
    if (shm_region_) {
        munmap(shm_region_, sizeof(SharedMemoryRegion));
        shm_region_ = nullptr;
    }
    if (shm_fd_ >= 0) {
        close(shm_fd_);
        shm_fd_ = -1;
    }
    shm_unlink(config::SHM_NAME);
    fmt::print("[SHM] Shared memory cleaned up\n");
}

void Publisher::init_tcp_server() {
    tcp::endpoint endpoint(tcp::v4(), config::TCP_PORT);
    acceptor_ = std::make_unique<tcp::acceptor>(io_context_, endpoint);

    // Apply optimizations to acceptor socket
    TCPOptimizer::optimize_socket(acceptor_->native_handle());

    fmt::print("[TCP] Server listening on {}:{}\n",
              config::TCP_HOST, config::TCP_PORT);
}

void Publisher::accept_connections() {
    acceptor_->async_accept(
        [this](boost::system::error_code ec, tcp::socket socket) {
            if (!ec && running_) {
                auto session = std::make_shared<TCPSession>(std::move(socket), this);
                session->start();
                sessions_.push_back(session);
            }

            if (running_) {
                accept_connections();  // Continue accepting
            }
        }
    );
}

void Publisher::remove_session(TCPSession* session) {
    sessions_.erase(
        std::remove_if(sessions_.begin(), sessions_.end(),
                      [session](const auto& s) { return s.get() == session; }),
        sessions_.end()
    );
}

void Publisher::generation_loop() {
    // Pin to CPU core
    CPUAffinityManager::pin_to_core(config::PUBLISHER_CORE);
    CPUAffinityManager::set_realtime_priority(config::RT_PRIORITY_PUBLISHER);

    // Random number generator for market data
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> price_dist(2800.0, 2900.0);
    std::uniform_real_distribution<> spread_dist(0.25, 1.0);

    fmt::print("[PUBLISHER] Starting market data generation loop\n");

    while (running_) {
        // Generate market data
        MarketData data;
        strncpy(data.instrument, "RELIANCE", 15);
        data.bid = price_dist(gen);
        data.ask = data.bid + spread_dist(gen);
        data.timestamp_ns = HFTClock::get_timestamp_ns();

        // Publish to shared memory (lock-free)
        if (!shm_region_->ring_buffer.push(data)) {
            dropped_count_.fetch_add(1, std::memory_order_relaxed);
            if (dropped_count_.load(std::memory_order_relaxed) % 1000 == 0) {
                fmt::print(stderr, "[WARN] SHM ring buffer full, dropped {} messages\n",
                          dropped_count_.load());
            }
        }

        // Publish to TCP clients
        std::string json = data.to_json() + "\n";
        for (auto& session : sessions_) {
            if (session->is_active()) {
                session->async_send(json);
            }
        }

        message_count_.fetch_add(1, std::memory_order_relaxed);

        // Log statistics every 1000 messages
        if (message_count_.load(std::memory_order_relaxed) % 1000 == 0) {
            fmt::print("[STATS] Published: {}, Dropped: {}, Active TCP clients: {}\n",
                      message_count_.load(), dropped_count_.load(), sessions_.size());
        }

        // Sleep for configured interval
        std::this_thread::sleep_for(
            std::chrono::milliseconds(config::PUBLISH_INTERVAL_MS)
        );
    }

    fmt::print("[PUBLISHER] Generation loop stopped\n");
}

void Publisher::start() {
    if (running_.exchange(true)) {
        return;  // Already running
    }

    fmt::print("[PUBLISHER] Starting...\n");

    // Initialize shared memory
    init_shared_memory();

    // Initialize TCP server
    init_tcp_server();

    // Start accepting connections
    accept_connections();

    // Start io_context in separate thread
    std::thread io_thread([this]() {
        io_context_.run();
    });

    // Start generation loop in main thread
    generation_loop();

    // Wait for io_context to finish
    io_thread.join();
}

void Publisher::stop() {
    if (!running_.exchange(false)) {
        return;  // Already stopped
    }

    fmt::print("[PUBLISHER] Stopping...\n");

    // Stop accepting new connections
    if (acceptor_) {
        acceptor_->close();
    }

    // Close all sessions
    sessions_.clear();

    // Stop io_context
    io_context_.stop();

    fmt::print("[PUBLISHER] Stopped. Total published: {}, dropped: {}\n",
              message_count_.load(), dropped_count_.load());
}
