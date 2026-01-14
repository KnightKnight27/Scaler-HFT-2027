#!/bin/bash

# Demo script to run all three processes
# This script demonstrates the market data system by running all processes
# in separate terminal windows/panes

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

# Check if binaries exist
if [[ ! -f "$BUILD_DIR/publisher" ]]; then
    echo "Error: Binaries not found. Please run ./build.sh first"
    exit 1
fi

echo "=== Market Data System Demo ==="
echo ""
echo "This will start:"
echo "  1. Publisher (TCP + Shared Memory)"
echo "  2. Shared Memory Consumer"
echo "  3. TCP Consumer"
echo ""

# Function to run in background with output
run_process() {
    local name="$1"
    local cmd="$2"
    echo "Starting $name..."
    $cmd &
    echo "  PID: $!"
}

# Cleanup function
cleanup() {
    echo ""
    echo "Stopping all processes..."
    pkill -f "publisher" 2>/dev/null || true
    pkill -f "shm_consumer" 2>/dev/null || true
    pkill -f "tcp_consumer" 2>/dev/null || true
    # Clean up shared memory
    rm -f /dev/shm/mds_ringbuffer 2>/dev/null || true
    echo "Done."
}

trap cleanup EXIT INT TERM

# Start publisher first
echo ""
echo "--- Publisher Output ---"
"$BUILD_DIR/publisher" --rate 100 &
PUBLISHER_PID=$!

# Wait for publisher to initialize
sleep 2

# Start consumers
echo ""
echo "--- Starting Consumers ---"

"$BUILD_DIR/shm_consumer" --verbose &
SHM_PID=$!

"$BUILD_DIR/tcp_consumer" --verbose &
TCP_PID=$!

echo ""
echo "All processes started."
echo "  Publisher PID:     $PUBLISHER_PID"
echo "  SHM Consumer PID:  $SHM_PID"
echo "  TCP Consumer PID:  $TCP_PID"
echo ""
echo "Press Ctrl+C to stop all processes..."

# Wait for any process to exit
wait
