#pragma once

namespace mds {

constexpr int TCP_PORT = 9000;
constexpr int RING_SIZE = 1024;
constexpr char SHM_NAME[] = "/md_shm";

constexpr int PUB_CPU = 0;
constexpr int SHM_CPU = 1;
constexpr int TCP_CPU = 2;

constexpr int PUB_PRIO = 50;
constexpr int SHM_PRIO = 49;
constexpr int TCP_PRIO = 48;

}
