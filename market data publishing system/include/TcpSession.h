#pragma once
#include <boost/asio.hpp>
#include <atomic>
#include <memory>
#include <cstring>
#include "SpscRing.h"

static constexpr size_t SEND_Q = 64;

class TcpSession : public std::enable_shared_from_this<TcpSession> {
public:
    explicit TcpSession(boost::asio::ip::tcp::socket sock)
        : socket_(std::move(sock)) {
        socket_.set_option(boost::asio::ip::tcp::no_delay(true));
    }

    void start() { try_send(); }

    bool enqueue(const char* data, size_t len) {
        uint32_t w0 = w_.load(std::memory_order_relaxed);
        uint32_t r0 = r_.load(std::memory_order_acquire);

        if (((w0 + 1) % SEND_Q) == r0) return false;

        std::memcpy(buffers_[w0], data, len);
        w_.store((w0 + 1) % SEND_Q, std::memory_order_release);

        if (!sending_.exchange(true)) try_send();
        return true;
    }

private:
    void try_send() {
        auto self = shared_from_this();
        uint32_t r0 = r_.load(std::memory_order_relaxed);
        uint32_t w0 = w_.load(std::memory_order_acquire);

        if (r0 == w0) { sending_.store(false); return; }

        boost::asio::async_write(
            socket_,
            boost::asio::buffer(buffers_[r0], std::strlen(buffers_[r0])),
            [self](auto ec, auto) { if (!ec) self->on_send(); }
        );
    }

    void on_send() {
        r_.store((r_.load(std::memory_order_relaxed) + 1) % SEND_Q, std::memory_order_release);
        try_send();
    }

private:
    boost::asio::ip::tcp::socket socket_;
    alignas(64) char buffers_[SEND_Q][SLOT_SIZE]{};
    std::atomic<uint32_t> w_{0};
    std::atomic<uint32_t> r_{0};
    std::atomic<bool> sending_{false};
};
