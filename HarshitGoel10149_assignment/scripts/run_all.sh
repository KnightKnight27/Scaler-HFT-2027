#!/bin/bash
# Run all HFT components with optimal settings

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${SCRIPT_DIR}/../build"
BIN_DIR="${BUILD_DIR}"
LOG_DIR="/var/log/hft"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}=== Starting HFT Market Data System ===${NC}"

# Create log directory
mkdir -p "${LOG_DIR}"

# Kill any existing processes
echo -e "${BLUE}Cleaning up existing processes...${NC}"
pkill -f publisher 2>/dev/null || true
pkill -f shm_consumer 2>/dev/null || true
pkill -f tcp_consumer 2>/dev/null || true
sleep 1

# Remove old shared memory
echo -e "${BLUE}Cleaning up shared memory...${NC}"
rm -f /dev/shm/hft_md_ring 2>/dev/null || true
rm -f /tmp/hft_md_ring 2>/dev/null || true

# Check if binaries exist
if [ ! -f "${BIN_DIR}/publisher" ]; then
    echo -e "${RED}Error: publisher binary not found${NC}"
    echo "Please run: mkdir build && cd build && cmake .. && make"
    exit 1
fi

# Set CPU isolation
echo -e "${BLUE}Setting CPU isolation...${NC}"
echo 0 > /sys/fs/cgroup/cpuset/lowlatency/cpuset.cpus 2>/dev/null || true
echo 0 > /sys/fs/cgroup/cpuset/lowlatency/cpuset.mems 2>/dev/null || true

# Function to run process in cgroup
run_in_cgroup() {
    local pid=$$
    echo $pid > /sys/fs/cgroup/cpuset/lowlatency/tasks 2>/dev/null || true
    exec "$@"
}

# Terminal 1: Publisher (CPU 0)
echo -e "${GREEN}Starting Publisher on CPU 0...${NC}"
(taskset -c 0 ${BIN_DIR}/publisher 2>&1 | tee ${LOG_DIR}/publisher.log) &
PUBLISHER_PID=$!
sleep 0.5

# Terminal 2: SHM Consumer (CPU 1)
echo -e "${GREEN}Starting SHM Consumer on CPU 1...${NC}"
(taskset -c 1 ${BIN_DIR}/shm_consumer 2>&1 | tee ${LOG_DIR}/shm_consumer.log) &
SHM_CONSUMER_PID=$!
sleep 0.5

# Terminal 3: TCP Consumer (CPU 2)
echo -e "${GREEN}Starting TCP Consumer on CPU 2...${NC}"
(taskset -c 2 ${BIN_DIR}/tcp_consumer 2>&1 | tee ${LOG_DIR}/tcp_consumer.log) &
TCP_CONSUMER_PID=$!

echo -e "${BLUE}=== All processes started ===${NC}"
echo -e "Publisher PID: ${PUBLISHER_PID}"
echo -e "SHM Consumer PID: ${SHM_CONSUMER_PID}"
echo -e "TCP Consumer PID: ${TCP_CONSUMER_PID}"
echo -e "Logs: ${LOG_DIR}"

# Monitor processes
echo -e "\n${BLUE}=== Monitoring (Ctrl+C to stop) ===${NC}"
trap 'echo -e "\n${RED}Stopping all processes...${NC}"; kill $PUBLISHER_PID $SHM_CONSUMER_PID $TCP_CONSUMER_PID 2>/dev/null; exit 0' INT TERM

# Monitor loop
while true; do
    echo -e "\n$(date '+%H:%M:%S') - Process Status:"
    
    if ps -p $PUBLISHER_PID > /dev/null; then
        echo -e "Publisher: ${GREEN}RUNNING${NC}"
    else
        echo -e "Publisher: ${RED}STOPPED${NC}"
    fi
    
    if ps -p $SHM_CONSUMER_PID > /dev/null; then
        echo -e "SHM Consumer: ${GREEN}RUNNING${NC}"
    else
        echo -e "SHM Consumer: ${RED}STOPPED${NC}"
    fi
    
    if ps -p $TCP_CONSUMER_PID > /dev/null; then
        echo -e "TCP Consumer: ${GREEN}RUNNING${NC}"
    else
        echo -e "TCP Consumer: ${RED}STOPPED${NC}"
    fi
    
    # Show shared memory usage
    if [ -f /dev/shm/hft_md_ring ]; then
        SIZE=$(stat -c%s /dev/shm/hft_md_ring 2>/dev/null || echo "0")
        echo -e "Shared Memory: ${SIZE} bytes"
    fi
    
    sleep 5
done