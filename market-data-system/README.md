# Market Data System

A low-latency market data publishing system simulation in C++17.

## Structure

*   **Process A (Publisher)**: Generates random market data, publishes to a Shared Memory Ring Buffer, and broadcasts via TCP.
*   **Process B (Consumer SHM)**: Reads from Shared Memory with low latency.
*   **Process C (Consumer TCP)**: Reads from TCP socket.

## Prerequisites

*   C++17 compliant compiler (GCC, Clang, MSVC)
*   CMake 3.14+
*   Working internet connection (for fetching dependencies via CMake)

## Dependencies

The project automatically fetches the following using CMake:
*   `fmt` (Logging)
*   `nlohmann/json` (JSON serialization)
*   `asio` (Networking)

## Build Instructions

### Windows (Visual Studio / MSVC) or MinGW

1.  Open this folder in VS Code or Visual Studio.
2.  If using VS Code with CMake Tools, configure and build.
3.  Or use command line:

```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

### Linux / WSL

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

## Running

1.  **Start the Publisher first**:
    ```bash
    ./publisher
    # or on Windows
    .\Release\publisher.exe
    ```

2.  **Start the Consumers** (in separate terminals):
    ```bash
    # Shared Memory Consumer
    ./consumer_shm
    # or
    .\Release\consumer_shm.exe

    # TCP Consumer
    ./consumer_tcp
    # or
    .\Release\consumer_tcp.exe
    ```

## Implementation Details

*   **Shared Memory**: Uses `CreateFileMapping` on Windows and `shm_open` on POSIX. Implements a lock-free Single Producer Single Consumer (SPSC) ring buffer with `std::atomic` and cache-line padding.
*   **TCP**: Uses `asio` for asynchronous networking (Publisher) and synchronous networking (Consumer). Nagle's algorithm is disabled (`tcp::no_delay`).
*   **Logging**: Uses `fmt` library for high-performance formatting.
