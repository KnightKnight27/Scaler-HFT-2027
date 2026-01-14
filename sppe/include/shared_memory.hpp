#pragma once

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>
#include <string>

#include "ring_buffer.hpp"

namespace mds {

/**
 * Shared Memory Manager for POSIX systems
 *
 * Uses shm_open/mmap for inter-process communication.
 * Provides zero-copy access to the ring buffer.
 *
 * Performance features:
 * - mlock() to prevent page swapping
 * - MADV_HUGEPAGE for reduced TLB misses (Linux)
 * - Memory prefetching hints
 * - Cache-line aligned access
 */
class SharedMemory {
public:
    enum class Mode {
        CREATE,     // Create new shared memory (producer)
        OPEN        // Open existing shared memory (consumer)
    };

private:
    std::string shm_name_;
    int fd_ = -1;
    void* mapped_ptr_ = nullptr;
    size_t size_ = 0;
    Mode mode_;
    bool owns_shm_ = false;

public:
    SharedMemory(const std::string& name, size_t size, Mode mode)
        : shm_name_(name), size_(size), mode_(mode), owns_shm_(mode == Mode::CREATE)
    {
        if (mode == Mode::CREATE) {
            // Remove any existing shared memory with same name
            shm_unlink(name.c_str());

            // Create new shared memory
            fd_ = shm_open(name.c_str(), O_CREAT | O_RDWR | O_EXCL, 0666);
            if (fd_ == -1) {
                throw std::runtime_error("Failed to create shared memory: " +
                                       std::string(strerror(errno)));
            }

            // Set the size
            if (ftruncate(fd_, static_cast<off_t>(size)) == -1) {
                close(fd_);
                shm_unlink(name.c_str());
                throw std::runtime_error("Failed to set shared memory size: " +
                                       std::string(strerror(errno)));
            }
        } else {
            // Open existing shared memory
            fd_ = shm_open(name.c_str(), O_RDWR, 0666);
            if (fd_ == -1) {
                throw std::runtime_error("Failed to open shared memory: " +
                                       std::string(strerror(errno)));
            }
        }

        // Map the shared memory into process address space
        mapped_ptr_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE,
                          MAP_SHARED, fd_, 0);
        if (mapped_ptr_ == MAP_FAILED) {
            close(fd_);
            if (owns_shm_) {
                shm_unlink(name.c_str());
            }
            throw std::runtime_error("Failed to map shared memory: " +
                                   std::string(strerror(errno)));
        }

        // If creating, initialize the memory
        if (mode == Mode::CREATE) {
            std::memset(mapped_ptr_, 0, size_);
            // Ensure memory is flushed
            msync(mapped_ptr_, size_, MS_SYNC);
        }
    }

    ~SharedMemory() {
        if (mapped_ptr_ != nullptr && mapped_ptr_ != MAP_FAILED) {
            munmap(mapped_ptr_, size_);
        }
        if (fd_ != -1) {
            close(fd_);
        }
        if (owns_shm_) {
            shm_unlink(shm_name_.c_str());
        }
    }

    // Non-copyable
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    // Movable
    SharedMemory(SharedMemory&& other) noexcept
        : shm_name_(std::move(other.shm_name_))
        , fd_(other.fd_)
        , mapped_ptr_(other.mapped_ptr_)
        , size_(other.size_)
        , mode_(other.mode_)
        , owns_shm_(other.owns_shm_)
    {
        other.fd_ = -1;
        other.mapped_ptr_ = nullptr;
        other.owns_shm_ = false;
    }

    SharedMemory& operator=(SharedMemory&& other) noexcept {
        if (this != &other) {
            // Clean up current resources
            if (mapped_ptr_ != nullptr && mapped_ptr_ != MAP_FAILED) {
                munmap(mapped_ptr_, size_);
            }
            if (fd_ != -1) {
                close(fd_);
            }
            if (owns_shm_) {
                shm_unlink(shm_name_.c_str());
            }

            // Move from other
            shm_name_ = std::move(other.shm_name_);
            fd_ = other.fd_;
            mapped_ptr_ = other.mapped_ptr_;
            size_ = other.size_;
            mode_ = other.mode_;
            owns_shm_ = other.owns_shm_;

            other.fd_ = -1;
            other.mapped_ptr_ = nullptr;
            other.owns_shm_ = false;
        }
        return *this;
    }

    /**
     * Get pointer to the mapped memory
     */
    void* get() { return mapped_ptr_; }
    const void* get() const { return mapped_ptr_; }

    /**
     * Get typed pointer to the ring buffer
     */
    template<typename T>
    T* as() {
        return static_cast<T*>(mapped_ptr_);
    }

    template<typename T>
    const T* as() const {
        return static_cast<const T*>(mapped_ptr_);
    }

    /**
     * Get the size of the shared memory
     */
    size_t size() const { return size_; }

    /**
     * Prefetch the shared memory into cache
     */
    void prefetch() {
#ifdef PLATFORM_LINUX
        // Use madvise to hint the kernel about our access pattern
        madvise(mapped_ptr_, size_, MADV_SEQUENTIAL);

        // Request transparent huge pages for reduced TLB misses
        // This is a hint - kernel may ignore if huge pages aren't available
        madvise(mapped_ptr_, size_, MADV_HUGEPAGE);
#endif
        // Prefetch into L1 cache (compiler builtin)
        for (size_t offset = 0; offset < size_; offset += 64) {
            __builtin_prefetch(static_cast<char*>(mapped_ptr_) + offset, 0, 3);
        }
    }

    /**
     * Lock pages in memory to prevent swapping (requires privileges)
     */
    bool lock_pages() {
        return mlock(mapped_ptr_, size_) == 0;
    }

    /**
     * Populate pages to avoid page faults in hot path
     * Call this after creation to pre-fault all pages
     */
    void populate_pages() {
#ifdef PLATFORM_LINUX
        // MAP_POPULATE equivalent via madvise
        madvise(mapped_ptr_, size_, MADV_WILLNEED);
#endif
        // Touch each page to ensure it's faulted in
        volatile char* ptr = static_cast<volatile char*>(mapped_ptr_);
        for (size_t i = 0; i < size_; i += 4096) {
            (void)ptr[i];  // Read to fault in the page
        }
    }
};

} // namespace mds
