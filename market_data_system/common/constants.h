#pragma once

#include <cstdint>

namespace config {
    // Shared memory configuration
    constexpr const char* SHM_NAME = "/market_data_shm";
    constexpr uint32_t RING_BUFFER_CAPACITY = 8192;  // Power of 2 for fast modulo

    // TCP configuration
    constexpr uint16_t TCP_PORT = 9000;
    constexpr const char* TCP_HOST = "127.0.0.1";

    // Publisher settings
    constexpr int PUBLISH_INTERVAL_MS = 100;  // 10 updates per second

    // CPU affinity settings
    constexpr int PUBLISHER_CORE = 0;
    constexpr int SHM_CONSUMER_CORE = 1;
    constexpr int TCP_CONSUMER_CORE = 2;

    // Real-time priority levels
    constexpr int RT_PRIORITY_PUBLISHER = 99;
    constexpr int RT_PRIORITY_SHM_CONSUMER = 98;
    constexpr int RT_PRIORITY_TCP_CONSUMER = 97;
}
