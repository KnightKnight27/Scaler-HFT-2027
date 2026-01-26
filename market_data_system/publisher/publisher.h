#pragma once

#include <atomic>
#include <memory>
#include <vector>
#include <boost/asio.hpp>
#include "../common/market_data.h"
#include "../common/ring_buffer.h"
#include "../common/constants.h"

using boost::asio::ip::tcp;

// Forward declaration
class Publisher;

/// TCP Session for each connected client
class TCPSession : public std::enable_shared_from_this<TCPSession> {
public:
    TCPSession(tcp::socket socket, Publisher* publisher);
    void start();
    void async_send(const std::string& data);
    bool is_active() const { return active_; }

private:
    void do_write();

    tcp::socket socket_;
    Publisher* publisher_;
    std::string write_buffer_;
    std::atomic<bool> active_{true};
    std::atomic<bool> writing_{false};
};

/// Shared memory region layout
struct alignas(64) SharedMemoryRegion {
    SPSCRingBuffer<MarketData, config::RING_BUFFER_CAPACITY> ring_buffer;
};

/// Market Data Publisher (Process A)
/// Publishes market data to both TCP clients and shared memory
class Publisher {
public:
    Publisher();
    ~Publisher();

    void start();
    void stop();
    void remove_session(TCPSession* session);

private:
    void init_shared_memory();
    void cleanup_shared_memory();
    void init_tcp_server();
    void accept_connections();
    void generation_loop();

    // Shared memory components
    int shm_fd_;
    SharedMemoryRegion* shm_region_;

    // TCP components
    boost::asio::io_context io_context_;
    std::unique_ptr<tcp::acceptor> acceptor_;
    std::vector<std::shared_ptr<TCPSession>> sessions_;

    // Control
    std::atomic<bool> running_{false};
    std::atomic<uint64_t> message_count_{0};
    std::atomic<uint64_t> dropped_count_{0};
};
