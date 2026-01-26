#pragma once

#include <string>
#include <stdexcept>
#include <fmt/core.h>
#include "ring_buffer.hpp"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mds {

constexpr const char* SHM_NAME = "MarketDataRingBuffer";

#ifdef _WIN32

class SharedMemory {
public:
    SharedMemory() = default;
    ~SharedMemory() { close(); }

    // Disable copy
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    // Create shared memory (producer)
    RingBuffer* create() {
        hMapFile_ = CreateFileMappingA(
            INVALID_HANDLE_VALUE,    // Use paging file
            nullptr,                  // Default security
            PAGE_READWRITE,          // Read/write access
            0,                       // Maximum object size (high-order DWORD)
            sizeof(RingBuffer),      // Maximum object size (low-order DWORD)
            SHM_NAME                 // Name of mapping object
        );

        if (hMapFile_ == nullptr) {
            throw std::runtime_error(fmt::format("CreateFileMapping failed: {}", GetLastError()));
        }

        pBuf_ = MapViewOfFile(
            hMapFile_,               // Handle to map object
            FILE_MAP_ALL_ACCESS,     // Read/write permission
            0,                       // Offset high
            0,                       // Offset low
            sizeof(RingBuffer)       // Number of bytes to map
        );

        if (pBuf_ == nullptr) {
            CloseHandle(hMapFile_);
            hMapFile_ = nullptr;
            throw std::runtime_error(fmt::format("MapViewOfFile failed: {}", GetLastError()));
        }

        // Initialize ring buffer in-place
        ring_buffer_ = new (pBuf_) RingBuffer();
        is_owner_ = true;
        return ring_buffer_;
    }

    // Open existing shared memory (consumer)
    RingBuffer* open() {
        hMapFile_ = OpenFileMappingA(
            FILE_MAP_ALL_ACCESS,     // Read/write access
            FALSE,                   // Do not inherit handle
            SHM_NAME                 // Name of mapping object
        );

        if (hMapFile_ == nullptr) {
            throw std::runtime_error(fmt::format("OpenFileMapping failed: {}", GetLastError()));
        }

        pBuf_ = MapViewOfFile(
            hMapFile_,               // Handle to map object
            FILE_MAP_ALL_ACCESS,     // Read/write permission
            0,                       // Offset high
            0,                       // Offset low
            sizeof(RingBuffer)       // Number of bytes to map
        );

        if (pBuf_ == nullptr) {
            CloseHandle(hMapFile_);
            hMapFile_ = nullptr;
            throw std::runtime_error(fmt::format("MapViewOfFile failed: {}", GetLastError()));
        }

        ring_buffer_ = static_cast<RingBuffer*>(pBuf_);
        is_owner_ = false;
        return ring_buffer_;
    }

    void close() {
        if (pBuf_ != nullptr) {
            UnmapViewOfFile(pBuf_);
            pBuf_ = nullptr;
        }
        if (hMapFile_ != nullptr) {
            CloseHandle(hMapFile_);
            hMapFile_ = nullptr;
        }
        ring_buffer_ = nullptr;
    }

    RingBuffer* get() const { return ring_buffer_; }

private:
    HANDLE hMapFile_ = nullptr;
    void* pBuf_ = nullptr;
    RingBuffer* ring_buffer_ = nullptr;
    bool is_owner_ = false;
};

#else  // POSIX

class SharedMemory {
public:
    SharedMemory() = default;
    ~SharedMemory() { close(); }

    // Disable copy
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    // Create shared memory (producer)
    RingBuffer* create() {
        // Remove any existing shared memory
        shm_unlink(SHM_NAME);

        fd_ = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
        if (fd_ == -1) {
            throw std::runtime_error(fmt::format("shm_open failed: {}", strerror(errno)));
        }

        if (ftruncate(fd_, sizeof(RingBuffer)) == -1) {
            ::close(fd_);
            shm_unlink(SHM_NAME);
            throw std::runtime_error(fmt::format("ftruncate failed: {}", strerror(errno)));
        }

        void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr == MAP_FAILED) {
            ::close(fd_);
            shm_unlink(SHM_NAME);
            throw std::runtime_error(fmt::format("mmap failed: {}", strerror(errno)));
        }

        ring_buffer_ = new (ptr) RingBuffer();
        is_owner_ = true;
        return ring_buffer_;
    }

    // Open existing shared memory (consumer)
    RingBuffer* open() {
        fd_ = shm_open(SHM_NAME, O_RDWR, 0666);
        if (fd_ == -1) {
            throw std::runtime_error(fmt::format("shm_open failed: {}", strerror(errno)));
        }

        void* ptr = mmap(nullptr, sizeof(RingBuffer), PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr == MAP_FAILED) {
            ::close(fd_);
            throw std::runtime_error(fmt::format("mmap failed: {}", strerror(errno)));
        }

        ring_buffer_ = static_cast<RingBuffer*>(ptr);
        is_owner_ = false;
        return ring_buffer_;
    }

    void close() {
        if (ring_buffer_ != nullptr) {
            munmap(ring_buffer_, sizeof(RingBuffer));
            ring_buffer_ = nullptr;
        }
        if (fd_ != -1) {
            ::close(fd_);
            fd_ = -1;
        }
        if (is_owner_) {
            shm_unlink(SHM_NAME);
        }
    }

    RingBuffer* get() const { return ring_buffer_; }

private:
    int fd_ = -1;
    RingBuffer* ring_buffer_ = nullptr;
    bool is_owner_ = false;
};

#endif  // _WIN32

} // namespace mds
