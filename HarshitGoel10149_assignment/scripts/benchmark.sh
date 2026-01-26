#!/bin/bash
# Performance benchmarking script

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${SCRIPT_DIR}/../build"
LOG_DIR="/tmp/hft_benchmark_$(date +%s)"
mkdir -p "${LOG_DIR}"

echo "=== HFT Performance Benchmark ==="
echo "Logs: ${LOG_DIR}"

# 1. Baseline system performance
echo -e "\n1. Baseline System Performance"
{
    echo "=== CPU Info ==="
    lscpu | grep -E "Model name|CPU MHz|CPU max|CPU min|Thread|Core"
    
    echo -e "\n=== Memory Info ==="
    free -h
    grep -E "Huge|DirectMap" /proc/meminfo
    
    echo -e "\n=== Kernel Version ==="
    uname -a
} | tee "${LOG_DIR}/system_info.log"

# 2. Build and verify binaries
echo -e "\n2. Building binaries with optimizations..."
cd "${SCRIPT_DIR}/.."
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release .. > "${LOG_DIR}/cmake.log" 2>&1
make -j$(nproc) > "${LOG_DIR}/make.log" 2>&1

# 3. Start processes in background
echo -e "\n3. Starting benchmark processes..."
./publisher > "${LOG_DIR}/publisher_raw.log" 2>&1 &
PUB_PID=$!
sleep 1

./shm_consumer > "${LOG_DIR}/consumer_raw.log" 2>&1 &
CON_PID=$!
sleep 1

# 4. Run latency tests
echo -e "\n4. Measuring SHM Latency..."
{
    echo "=== SHM Latency Test ==="
    sudo perf stat -e cycles,instructions,cache-misses,cache-references \
        -p $PUB_PID sleep 5 2>&1 | grep -E "cycles|instructions|cache"
} | tee "${LOG_DIR}/shm_latency.log"

# 5. Throughput test
echo -e "\n5. Measuring Throughput..."
{
    echo "=== Throughput Test ==="
    timeout 10 ./publisher --benchmark 2>&1 | tail -5
} | tee "${LOG_DIR}/throughput.log"

# 6. Memory access patterns
echo -e "\n6. Analyzing Memory Access..."
{
    echo "=== Memory Access Patterns ==="
    sudo perf record -e mem_load_retired.l1_hit,mem_load_retired.l2_hit \
        -p $PUB_PID sleep 3 2>&1
    sudo perf report --stdio 2>&1 | head -50
} | tee "${LOG_DIR}/memory_access.log"

# 7. Context switch analysis
echo -e "\n7. Context Switch Analysis..."
{
    echo "=== Context Switches ==="
    sudo perf stat -e cs,cpu-migrations -p $PUB_PID,$CON_PID sleep 5 2>&1
} | tee "${LOG_DIR}/context_switches.log"

# 8. TCP performance
echo -e "\n8. TCP Performance..."
{
    echo "=== TCP Latency ==="
    iperf3 -s -1 &
    sleep 1
    iperf3 -c localhost -t 3
} | tee "${LOG_DIR}/tcp_perf.log"

# 9. CPU cache analysis
echo -e "\n9. CPU Cache Analysis..."
{
    echo "=== Cache Statistics ==="
    sudo perf stat -e \
        L1-dcache-load-misses,L1-dcache-loads,\
        LLC-load-misses,LLC-loads \
        -p $PUB_PID sleep 5 2>&1
} | tee "${LOG_DIR}/cache_stats.log"

# 10. Stop processes
echo -e "\n10. Cleaning up..."
kill $PUB_PID $CON_PID 2>/dev/null || true
sleep 1

# 11. Generate summary report
echo -e "\n=== Benchmark Summary ===" > "${LOG_DIR}/summary.log"
{
    echo "Timestamp: $(date)"
    echo "System: $(uname -a)"
    
    echo -e "\n--- Latency ---"
    grep -A2 "cycles" "${LOG_DIR}/shm_latency.log" || echo "No data"
    
    echo -e "\n--- Throughput ---"
    tail -2 "${LOG_DIR}/throughput.log" || echo "No data"
    
    echo -e "\n--- Cache Efficiency ---"
    grep -E "cache-misses|LLC" "${LOG_DIR}/cache_stats.log" | head -4 || echo "No data"
    
    echo -e "\n--- Context Switches ---"
    grep -E "cs|cpu-migrations" "${LOG_DIR}/context_switches.log" || echo "No data"
} | tee "${LOG_DIR}/summary.log"

echo -e "\n=== Benchmark Complete ==="
echo "Results saved to: ${LOG_DIR}"
echo "Summary:"
cat "${LOG_DIR}/summary.log"