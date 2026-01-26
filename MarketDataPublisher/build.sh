#!/bin/bash
set -e # Exit on error

BUILD_DIR="build"

# Check if build directory exists
if [ ! -d "$BUILD_DIR" ]; then
    echo "Creating build directory..."
    mkdir "$BUILD_DIR"
else
    echo "Build directory exists."
fi

cd "$BUILD_DIR"

echo "Configuring with CMake..."
cmake ..

echo "Building with $(nproc) cores..."
make -j$(nproc)

echo "Build complete. Binaries are in $BUILD_DIR/"
