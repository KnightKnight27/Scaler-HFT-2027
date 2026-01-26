#!/bin/bash
# run_verification.sh

# Cleanup previous runs
pkill -f publisher
pkill -f consumer_shm
pkill -f consumer_tcp
rm -f /dev/shm/market_data_shm

# Build directory assumed to be ./build
if [ ! -d "build" ]; then
    echo "Build directory not found!"
    exit 1
fi

echo "Starting Publisher..."
./build/publisher > publisher.log 2>&1 &
PUB_PID=$!
sleep 1

echo "Starting SHM Consumer..."
./build/consumer_shm > shm.log 2>&1 &
SHM_PID=$!

echo "Starting TCP Consumer..."
./build/consumer_tcp > tcp.log 2>&1 &
TCP_PID=$!

echo "Running for 5 seconds..."
sleep 5

echo "Stopping processes..."
kill $PUB_PID $SHM_PID $TCP_PID
wait $PUB_PID $SHM_PID $TCP_PID 2>/dev/null

echo "=== Publisher Log Head ==="
head -n 5 publisher.log
echo "..."

echo "=== SHM Consumer Log Head ==="
head -n 5 shm.log
echo "..."

echo "=== TCP Consumer Log Head ==="
head -n 5 tcp.log
echo "..."

echo "Verification Complete."
