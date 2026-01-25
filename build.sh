#!/bin/bash
set -e

# Clone fmt if it doesn't exist
if [ ! -d "fmt" ]; then
    echo "Cloning fmt library..."
    git clone https://github.com/fmtlib/fmt.git
fi

echo "Compiling object files..."
clang++ -std=c++17 -O3 -I include -I fmt/include -c fmt/src/format.cc -o format.o

echo "Compiling executables..."
clang++ -std=c++17 -O3 -I include -I fmt/include src/publisher.cpp format.o -o publisher
clang++ -std=c++17 -O3 -I include -I fmt/include src/consumer_shm.cpp format.o -o consumer_shm
clang++ -std=c++17 -O3 -I include -I fmt/include src/consumer_tcp.cpp format.o -o consumer_tcp

echo "Build complete. Binaries: publisher, consumer_shm, consumer_tcp"
