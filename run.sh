#!/bin/bash

# Kill background processes when this script exits (Ctrl+C)
trap "kill 0" EXIT

echo "Starting Publisher..."
./publisher &
sleep 1 # Wait for publisher to initialize resources

echo "Starting Shared Memory Consumer..."
./consumer_shm &

echo "Starting TCP Consumer..."
./consumer_tcp &

# Wait for all processes
wait
