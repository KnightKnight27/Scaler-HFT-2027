#!/bin/bash
# run_optimized.sh

# Example of pinning processes to specific cores (Adjust core IDs based on lscpu)
# Core 0: Publisher
# Core 1: SHM Consumer
# Core 2: TCP Consumer

# Ensure build exists
if [ ! -d "build" ]; then
    echo "Build directory not found!"
    exit 1
fi

echo "Starting Publisher on Core 0..."
taskset -c 0 ./build/publisher &
PUB_PID=$!
sleep 1

echo "Starting SHM Consumer on Core 1..."
taskset -c 1 ./build/consumer_shm &
SHM_PID=$!

echo "Starting TCP Consumer on Core 2..."
taskset -c 2 ./build/consumer_tcp &
TCP_PID=$!

echo "System running optimized. Press Ctrl+C to stop."

trap "kill $PUB_PID $SHM_PID $TCP_PID; exit" SIGINT SIGTERM

wait
