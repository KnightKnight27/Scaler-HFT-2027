#!/bin/bash

# Build script for Market Data System
# Usage: ./build.sh [debug|release]

set -e

BUILD_TYPE="${1:-Release}"

# Normalize build type
if [[ "$BUILD_TYPE" == "debug" ]]; then
    BUILD_TYPE="Debug"
elif [[ "$BUILD_TYPE" == "release" ]]; then
    BUILD_TYPE="Release"
fi

echo "=== Building Market Data System ==="
echo "Build type: $BUILD_TYPE"
echo ""

# Find cmake - check common locations
CMAKE_CMD=""
if command -v cmake &> /dev/null; then
    CMAKE_CMD="cmake"
elif [[ -x "/opt/homebrew/bin/cmake" ]]; then
    CMAKE_CMD="/opt/homebrew/bin/cmake"
elif [[ -x "/usr/local/bin/cmake" ]]; then
    CMAKE_CMD="/usr/local/bin/cmake"
elif [[ -d "$HOME/Library/Android/sdk/cmake" ]]; then
    # Find newest cmake in Android SDK
    CMAKE_CMD=$(find "$HOME/Library/Android/sdk/cmake" -name cmake -type f 2>/dev/null | head -1)
fi

if [[ -z "$CMAKE_CMD" ]]; then
    echo "Error: cmake not found. Please install cmake."
    echo "  macOS: brew install cmake"
    echo "  Linux: sudo apt install cmake"
    exit 1
fi

echo "Using cmake: $CMAKE_CMD"
echo ""

# Create build directory
mkdir -p build
cd build

# Configure with CMake
echo "[1/2] Configuring..."
"$CMAKE_CMD" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" ..

# Get number of CPU cores
if command -v nproc &> /dev/null; then
    JOBS=$(nproc)
elif command -v sysctl &> /dev/null; then
    JOBS=$(sysctl -n hw.ncpu)
else
    JOBS=4
fi

# Build
echo ""
echo "[2/2] Building with $JOBS parallel jobs..."
"$CMAKE_CMD" --build . --parallel "$JOBS"

echo ""
echo "=== Build Complete ==="
echo ""
echo "Binaries are in: $(pwd)"
echo "  - publisher     : Market data publisher (TCP + SHM)"
echo "  - shm_consumer  : Shared memory consumer"
echo "  - tcp_consumer  : TCP consumer"
echo ""
echo "Usage:"
echo "  Terminal 1: ./build/publisher --rate 1000"
echo "  Terminal 2: ./build/shm_consumer --verbose"
echo "  Terminal 3: ./build/tcp_consumer --verbose"
