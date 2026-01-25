#!/bin/bash

echo "Building..."

cmake -B build -S .
cd build
make

echo "Done. Run: ./publisher, ./tcp_consumer, ./shm_consumer"