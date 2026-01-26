#!/bin/bash
# run_hft.sh - HFT System Run Script with Optimizations

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="${SCRIPT_DIR}/.."
BUILD_DIR="${PROJECT_DIR}/build"

echo "=== HFT Market Data System ==="

# 1. Cleanup
echo "Cleaning up previous run..."
sudo pkill -9 publisher 2>/dev/null || true
sudo pkill -9 shm_consumer 2>/dev/null || true
sudo pkill -9 tcp_consumer 2>/dev/null || true
sudo rm -f /dev/shm/hft_md_ring 2>/dev/null || true
sleep 1

# 2. Apply kernel optimizations
echo "Applying kernel optimizations..."
sudo bash -c '
for gov in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance > "$gov" 2>/dev/null || true
done
echo 1 > /proc/sys/net/ipv4/tcp_low_latency 2>/dev/null || true
echo 0 > /proc/sys/net/ipv4/tcp_slow_start_after_idle 2>/dev/null || true
' 2>/dev/null || true

# 3. Start Publisher
echo "Starting Publisher (CPU 0)..."
cd "${BUILD_DIR}"
sudo taskset -c 0 ./publisher > /tmp/publisher.log 2>&1 &
PUB_PID=$!
echo "Publisher PID: $PUB_PID"
sleep 3

# Check if publisher is running
if ! ps -p $PUB_PID > /dev/null 2>&1; then
    echo "ERROR: Publisher failed to start"
    cat /tmp/publisher.log
    exit 1
fi

# 4. Start TCP Consumer
echo "Starting TCP Consumer (CPU 2)..."
sudo taskset -c 2 ./tcp_consumer > /tmp/tcp_consumer.log 2>&1 &
TCP_PID=$!
echo "TCP Consumer PID: $TCP_PID"
sleep 2

# 5. Start SHM Consumer
echo "Starting SHM Consumer (CPU 1)..."
sudo taskset -c 1 ./shm_consumer > /tmp/shm_consumer.log 2>&1 &
SHM_PID=$!
echo "SHM Consumer PID: $SHM_PID"

echo ""
echo "=== System Running ==="
echo "Publisher: PID $PUB_PID"
echo "TCP Consumer: PID $TCP_PID"
echo "SHM Consumer: PID $SHM_PID"
echo ""

# 6. Run for specified duration
DURATION=${1:-15}
echo "Running for ${DURATION} seconds..."
sleep $DURATION

# 7. Collect statistics
echo ""
echo "=== Final Statistics ==="
echo ""
echo "--- Publisher ---"
tail -20 /tmp/publisher.log 2>/dev/null || echo "No log"
echo ""
echo "--- SHM Consumer ---"
tail -20 /tmp/shm_consumer.log 2>/dev/null || echo "No log"
echo ""
echo "--- TCP Consumer ---"
tail -20 /tmp/tcp_consumer.log 2>/dev/null || echo "No log"

# 8. Cleanup
echo ""
echo "Cleaning up..."
sudo kill $PUB_PID $SHM_PID $TCP_PID 2>/dev/null || true
sleep 1
sudo pkill -9 publisher 2>/dev/null || true
sudo pkill -9 shm_consumer 2>/dev/null || true
sudo pkill -9 tcp_consumer 2>/dev/null || true

echo "=== Done ==="
