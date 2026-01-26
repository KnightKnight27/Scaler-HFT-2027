#!/bin/bash

# Exit immediately if a command exits with a non-zero status
set -e

# Create build directory if it doesn't exist
mkdir -p build

# Navigate into build
cd build

# Run CMake with Ninja (Faster builds)
cmake -GNinja ..

# Compile
ninja

echo "Build successful! Executables are in the 'build' directory."