#pragma once
#include "defs.hpp"
#include "ring_spsc.hpp"
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <string>

// Define huge page size macros if not available
#ifndef MAP_HUGE_2MB
#define MAP_HUGE_2MB (21 << 26)
#endif
#ifndef MAP_HUGE_1GB
#define MAP_HUGE_1GB (30 << 26)
#endif

#ifdef USE_HUGE_PAGES
#include <sys/mman.h>
#endif

namespace shm
{

    // Shared memory configuration
    struct Config
    {
        static constexpr const char *DEFAULT_NAME = "/hft_md_ring";
        static constexpr size_t DEFAULT_SIZE = sizeof(MessageRingBuffer);
        static constexpr int DEFAULT_MODE = 0600; // rw-------

        bool use_huge_pages = false;
        size_t huge_page_size = 2 * 1024 * 1024; // 2MB
        bool lock_memory = true;
        bool preallocate = true;
    };

    class SharedMemory
    {
    private:
        int fd_ = -1;
        void *addr_ = MAP_FAILED;
        size_t size_ = 0;
        std::string name_;
        Config config_;
        bool is_owner_ = false;

        // Open shared memory object
        bool open_shm(const char *name, bool create)
        {
            name_ = name;

            if (create)
            {
                // Remove existing if any
                shm_unlink(name);

                // Create new
                fd_ = shm_open(name, O_CREAT | O_RDWR | O_EXCL, config_.DEFAULT_MODE);
                if (fd_ < 0 && errno == EEXIST)
                {
                    // Try to open existing
                    fd_ = shm_open(name, O_RDWR, config_.DEFAULT_MODE);
                }
            }
            else
            {
                fd_ = shm_open(name, O_RDWR, config_.DEFAULT_MODE);
            }

            if (fd_ < 0)
            {
                perror("shm_open failed");
                return false;
            }

            return true;
        }

        // Map memory with optional huge pages
        bool map_memory(size_t size)
        {
            size_ = size;

            // Set size if we're the owner
            if (is_owner_)
            {
                if (ftruncate(fd_, static_cast<off_t>(size_)) < 0)
                {
                    perror("ftruncate failed");
                    return false;
                }
            }

            // Determine protection and flags
            int prot = PROT_READ | PROT_WRITE;
            int flags = MAP_SHARED;

#ifdef USE_HUGE_PAGES
            if (config_.use_huge_pages && is_owner_)
            {
                flags |= MAP_HUGETLB;
                if (config_.huge_page_size == (2 * 1024 * 1024))
                {
                    flags |= MAP_HUGE_2MB;
                }
                else if (config_.huge_page_size == (1 * 1024 * 1024 * 1024))
                {
                    flags |= MAP_HUGE_1GB;
                }
            }
#endif

            // Map the memory
            addr_ = mmap(nullptr, size_, prot, flags, fd_, 0);
            if (addr_ == MAP_FAILED)
            {
                perror("mmap failed");
                return false;
            }

            // Lock memory in RAM if requested
            if (config_.lock_memory && is_owner_)
            {
                if (mlock(addr_, size_) < 0)
                {
                    perror("mlock failed (run as root for optimal performance)");
                    // Continue anyway, just log warning
                }
            }

            // Advise kernel about access pattern
            if (madvise(addr_, size_, MADV_SEQUENTIAL | MADV_WILLNEED) < 0)
            {
                perror("madvise failed");
            }

            return true;
        }

    public:
        SharedMemory() = default;

        SharedMemory(const char *name, bool create, const Config &config = Config())
            : config_(config), is_owner_(create)
        {
            if (!open_shm(name, create) || !map_memory(config.DEFAULT_SIZE))
            {
                cleanup();
            }
        }

        ~SharedMemory()
        {
            cleanup();
        }

        // Non-copyable
        SharedMemory(const SharedMemory &) = delete;
        SharedMemory &operator=(const SharedMemory &) = delete;

        // Movable
        SharedMemory(SharedMemory &&other) noexcept
            : fd_(other.fd_),
              addr_(other.addr_),
              size_(other.size_),
              name_(std::move(other.name_)),
              config_(other.config_),
              is_owner_(other.is_owner_)
        {
            other.fd_ = -1;
            other.addr_ = MAP_FAILED;
            other.size_ = 0;
            other.is_owner_ = false;
        }

        SharedMemory &operator=(SharedMemory &&other) noexcept
        {
            if (this != &other)
            {
                cleanup();
                fd_ = other.fd_;
                addr_ = other.addr_;
                size_ = other.size_;
                name_ = std::move(other.name_);
                is_owner_ = other.is_owner_;
                config_ = other.config_;

                other.fd_ = -1;
                other.addr_ = MAP_FAILED;
                other.size_ = 0;
                other.is_owner_ = false;
            }
            return *this;
        }

        // Initialize
        bool init(const char *name, bool create, const Config &config = Config())
        {
            cleanup();
            config_ = config;
            is_owner_ = create;
            return open_shm(name, create) && map_memory(config.DEFAULT_SIZE);
        }

        // Get raw pointer
        template <typename T>
        FORCE_INLINE HOT_CODE T *get() const noexcept
        {
            return reinterpret_cast<T *>(addr_);
        }

        // Get size
        FORCE_INLINE HOT_CODE size_t size() const noexcept
        {
            return size_;
        }

        // Check if valid
        FORCE_INLINE HOT_CODE bool is_valid() const noexcept
        {
            return fd_ >= 0 && addr_ != MAP_FAILED;
        }

        // Get file descriptor
        FORCE_INLINE HOT_CODE int fd() const noexcept
        {
            return fd_;
        }

        // Get name
        FORCE_INLINE HOT_CODE const std::string &name() const noexcept
        {
            return name_;
        }

        // Check if owner
        FORCE_INLINE HOT_CODE bool is_owner() const noexcept
        {
            return is_owner_;
        }

        // Flush changes (optional)
        FORCE_INLINE HOT_CODE void flush() const noexcept
        {
            if (is_valid() && msync(addr_, size_, MS_SYNC) < 0)
            {
                perror("msync failed");
            }
        }

        // Release ownership without cleanup (for create_ring_buffer)
        FORCE_INLINE HOT_CODE void release() noexcept
        {
            fd_ = -1;
            addr_ = MAP_FAILED;
            size_ = 0;
            name_.clear();
            is_owner_ = false;
        }

    private:
        void cleanup()
        {
            if (addr_ != MAP_FAILED)
            {
                munmap(addr_, size_);
                addr_ = MAP_FAILED;
            }

            if (fd_ >= 0)
            {
                close(fd_);
                fd_ = -1;
            }

            if (is_owner_ && !name_.empty())
            {
                shm_unlink(name_.c_str());
                is_owner_ = false;
            }
        }
    };

    // Convenience function to create ring buffer in shared memory
    template <typename RingBuffer>
    FORCE_INLINE HOT_CODE RingBuffer *create_ring_buffer(const char *name = Config::DEFAULT_NAME,
                                                         bool create = true,
                                                         const Config &config = Config())
    {
        static_assert(sizeof(RingBuffer) <= Config::DEFAULT_SIZE,
                      "RingBuffer too large for default size");

        SharedMemory shm;
        if (!shm.init(name, create, config))
        {
            return nullptr;
        }

        RingBuffer *ring = shm.get<RingBuffer>();

        // Initialize if we're the owner
        if (create && shm.is_owner())
        {
            new (ring) RingBuffer(); // Placement new
        }

        // Leak the shared memory object (intentional)
        // The memory will be cleaned up by OS when all processes exit
        (void)shm.release(); // Hypothetical release method

        return ring;
    }

    // Get existing ring buffer
    template <typename RingBuffer>
    FORCE_INLINE HOT_CODE RingBuffer *get_ring_buffer(const char *name = Config::DEFAULT_NAME)
    {
        return create_ring_buffer<RingBuffer>(name, false);
    }

} // namespace shm