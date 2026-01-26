#include "shm_ring.hpp"
#include <fmt/core.h>
#include <cstring>
#include <stdexcept>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>

namespace market_system {

static constexpr uint64_t SHM_MAGIC = 0x4D41524B45545153ULL;

SHMRing::SHMRing(const std::string& name, size_t capacity)
    : shm_name_("/" + name), capacity_(capacity), mask_(capacity - 1) {
    if ((capacity & (capacity - 1)) != 0)
        throw std::runtime_error("Capacity must be power of 2");

    total_size_ = sizeof(RingHeader) + capacity_ * sizeof(Quote);

    bool created = false;
    fd_ = shm_open(shm_name_.c_str(), O_CREAT | O_EXCL | O_RDWR, 0666);

    if (fd_ >= 0) {
        created = true;
        if (ftruncate(fd_, total_size_) != 0) {
            close(fd_);
            shm_unlink(shm_name_.c_str());
            throw std::runtime_error("ftruncate failed: " + std::string(strerror(errno)));
        }
        fmt::print("[SHMRing] Created: {} ({} bytes)\n", shm_name_, total_size_);
    } else if (errno == EEXIST) {
        fd_ = shm_open(shm_name_.c_str(), O_RDWR, 0666);
        if (fd_ < 0)
            throw std::runtime_error("shm_open failed: " + std::string(strerror(errno)));
        fmt::print("[SHMRing] Opened: {}\n", shm_name_);
    } else {
        throw std::runtime_error("shm_open failed: " + std::string(strerror(errno)));
    }

    base_ = mmap(nullptr, total_size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    if (base_ == MAP_FAILED) {
        close(fd_);
        throw std::runtime_error("mmap failed: " + std::string(strerror(errno)));
    }

    header_ = reinterpret_cast<RingHeader*>(base_);
    buffer_ = reinterpret_cast<Quote*>(static_cast<char*>(base_) + sizeof(RingHeader));

    if (created) {
        std::memset(base_, 0, total_size_);
        header_->magic = SHM_MAGIC;
        header_->capacity = capacity_;
        header_->write_idx.store(0, std::memory_order_relaxed);
        header_->read_idx.store(0, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_seq_cst);
    } else {
        if (header_->magic != SHM_MAGIC) {
            munmap(base_, total_size_);
            close(fd_);
            throw std::runtime_error("Invalid shared memory magic");
        }
        if (header_->capacity != capacity_) {
            munmap(base_, total_size_);
            close(fd_);
            throw std::runtime_error("Capacity mismatch");
        }
    }
    fmt::print("[SHMRing] Ready: capacity={}, slot={} bytes\n", capacity_, sizeof(Quote));
}

SHMRing::~SHMRing() {
    if (base_ && base_ != MAP_FAILED) munmap(base_, total_size_);
    if (fd_ >= 0) close(fd_);
}

bool SHMRing::push(const Quote& q) {
    uint64_t w = header_->write_idx.load(std::memory_order_relaxed);
    uint64_t next = (w + 1) & mask_;
    if (__builtin_expect(next == header_->read_idx.load(std::memory_order_acquire), 0))
        return false;
    buffer_[w] = q;
    header_->write_idx.store(next, std::memory_order_release);
    return true;
}

bool SHMRing::pop(Quote& out) {
    uint64_t r = header_->read_idx.load(std::memory_order_relaxed);
    if (__builtin_expect(r == header_->write_idx.load(std::memory_order_acquire), 0))
        return false;
    out = buffer_[r];
    header_->read_idx.store((r + 1) & mask_, std::memory_order_release);
    return true;
}

} // namespace market_system
