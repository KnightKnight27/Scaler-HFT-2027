#include "shm_ring.hpp"

#include <cstring>
#include <stdexcept>
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace market_system {

static constexpr uint64_t SHM_MAGIC = 0x4d41524b4d41524bULL; // "MARKMARK"

SHMRing::SHMRing(const std::string& name, size_t capacity)
  : shm_name_("/" + name), capacity_(capacity) {

  // Capacity must be power of two
  assert((capacity_ & (capacity_ - 1)) == 0);

  size_t total = sizeof(RingHeader) + capacity_ * sizeof(Quote);
  bool created = false;

  fd_ = ::shm_open(shm_name_.c_str(), O_CREAT | O_EXCL | O_RDWR, 0666);
  if (fd_ >= 0) {
    created = true;
    if (::ftruncate(fd_, total) != 0) {
      ::close(fd_);
      throw std::runtime_error("ftruncate failed");
    }
  } else if (errno == EEXIST) {
    fd_ = ::shm_open(shm_name_.c_str(), O_RDWR, 0666);
  }

  if (fd_ < 0) {
    throw std::runtime_error("shm_open failed");
  }

  base_ = static_cast<char*>(
      ::mmap(nullptr, total, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0));
  if (base_ == MAP_FAILED) {
    ::close(fd_);
    throw std::runtime_error("mmap failed");
  }

  total_size_ = total;
  header_ = reinterpret_cast<RingHeader*>(base_);
  buffer_ = reinterpret_cast<Quote*>(base_ + sizeof(RingHeader));

  if (created) {
    std::memset(base_, 0, total);
    header_->magic = SHM_MAGIC;
    header_->version = 1;
    header_->capacity = capacity_;
    header_->write_idx.store(0, std::memory_order_relaxed);
    header_->read_idx.store(0, std::memory_order_relaxed);
  } else {
    if (header_->magic != SHM_MAGIC || header_->capacity != capacity_) {
      ::munmap(base_, total);
      ::close(fd_);
      throw std::runtime_error("Incompatible shared memory segment");
    }
  }
}

SHMRing::~SHMRing() {
  if (base_) {
    ::munmap(base_, total_size_);
    base_ = nullptr;
  }
  if (fd_ >= 0) {
    ::close(fd_);
    fd_ = -1;
  }
}

// ===== PRODUCER =====
bool SHMRing::push(const Quote& q) {
  uint64_t w = header_->write_idx.load(std::memory_order_relaxed);
  uint64_t r = header_->read_idx.load(std::memory_order_acquire);

  uint64_t next = (w + 1) & (capacity_ - 1);
  if (next == r) {
    return false; // full
  }

  buffer_[w] = q;
  std::atomic_thread_fence(std::memory_order_release);
  header_->write_idx.store(next, std::memory_order_relaxed);
  return true;
}

// ===== CONSUMER =====
bool SHMRing::pop(Quote& out) {
  uint64_t r = header_->read_idx.load(std::memory_order_relaxed);
  uint64_t w = header_->write_idx.load(std::memory_order_acquire);

  if (r == w) {
    return false; // empty
  }

  std::atomic_thread_fence(std::memory_order_acquire);
  out = buffer_[r];
  header_->read_idx.store((r + 1) & (capacity_ - 1),
                           std::memory_order_relaxed);
  return true;
}

} // namespace market_system
