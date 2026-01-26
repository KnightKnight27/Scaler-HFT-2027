#!/bin/bash
# Build script for Market Data System

set -e

echo "Building Market Data System..."

# Create build directory
mkdir -p build
cd build

# Run CMake
cmake -DCMAKE_BUILD_TYPE=Release ..

# Build
make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)

echo ""
echo "Build complete! Executables are in build/"
echo ""
echo "To run:"
echo "  Terminal 1: ./publisher"
echo "  Terminal 2: ./consumer_shm"
echo "  Terminal 3: ./consumer_tcp"
