#pragma once

// Compiler optimization primitives
#if defined(__GNUC__) || defined(__clang__)
    #define FORCE_INLINE __attribute__((always_inline)) inline
    #define NOINLINE __attribute__((noinline))
    #define LIKELY(x) __builtin_expect(!!(x), 1)
    #define UNLIKELY(x) __builtin_expect(!!(x), 0)
    #define PREFETCH(addr, rw, locality) __builtin_prefetch(addr, rw, locality)
    #define ASSUME_ALIGNED(ptr, alignment) __builtin_assume_aligned(ptr, alignment)
#elif defined(_MSC_VER)
    #define FORCE_INLINE __forceinline
    #define NOINLINE __declspec(noinline)
    #define LIKELY(x) (x)
    #define UNLIKELY(x) (x)
    #define PREFETCH(addr, rw, locality)
    #define ASSUME_ALIGNED(ptr, alignment) (ptr)
#endif

// CPU cache line size (adjust for your architecture)
#define CACHELINE_SIZE 64
#define CACHELINE_ALIGN alignas(CACHELINE_SIZE)

// Branch prediction hints
#define HOT_CODE __attribute__((hot))
#define COLD_CODE __attribute__((cold))

// Optimization barriers
#define COMPILER_BARRIER() asm volatile("" ::: "memory")
#define CPU_PAUSE() asm volatile("pause" ::: "memory")

// Memory ordering shortcuts
#if defined(__GNUC__) || defined(__clang__)
    #define LOAD_ACQUIRE(ptr) __atomic_load_n(ptr, __ATOMIC_ACQUIRE)
    #define STORE_RELEASE(ptr, val) __atomic_store_n(ptr, val, __ATOMIC_RELEASE)
    #define LOAD_RELAXED(ptr) __atomic_load_n(ptr, __ATOMIC_RELAXED)
    #define STORE_RELAXED(ptr, val) __atomic_store_n(ptr, val, __ATOMIC_RELAXED)
#else
    #error "Unsupported compiler for atomic operations"
#endif

// Type aliases for performance
#include <cstddef>
#include <cstdint>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

// Compile-time assertions
#define STATIC_ASSERT(cond, msg) static_assert(cond, msg)

// Platform detection
#if defined(__linux__)
    #define OS_LINUX 1
#elif defined(__APPLE__)
    #define OS_MACOS 1
#elif defined(_WIN32)
    #define OS_WINDOWS 1
#endif

// NUMA support
#if OS_LINUX
    #define HAS_NUMA 1
#else
    #define HAS_NUMA 0
#endif

// Sanitizer support (disable in production)
#ifdef NDEBUG
    #define ASAN_DISABLE __attribute__((no_sanitize_address))
    #define TSAN_DISABLE __attribute__((no_sanitize_thread))
    #define UBSAN_DISABLE __attribute__((no_sanitize_undefined))
#else
    #define ASAN_DISABLE
    #define TSAN_DISABLE
    #define UBSAN_DISABLE
#endif