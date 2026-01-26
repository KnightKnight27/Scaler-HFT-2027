#!/bin/bash
#
# Launch script for market data system
# Starts all 3 processes in separate terminals
#

set -e

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
BUILD_DIR="$SCRIPT_DIR/../build"

# Check if executables exist
if [ ! -f "$BUILD_DIR/publisher" ] || [ ! -f "$BUILD_DIR/shm_consumer" ] || [ ! -f "$BUILD_DIR/tcp_consumer" ]; then
    echo "ERROR: Executables not found. Please build the project first:"
    echo "  cd $SCRIPT_DIR/.."
    echo "  mkdir -p build && cd build"
    echo "  cmake -DCMAKE_BUILD_TYPE=Release .."
    echo "  make -j\$(nproc)"
    exit 1
fi

echo "=========================================="
echo "Market Data System Launcher"
echo "=========================================="
echo ""
echo "This script will launch 3 processes:"
echo "  1. Publisher (Process A)"
echo "  2. SHM Consumer (Process B)"
echo "  3. TCP Consumer (Process C)"
echo ""
echo "Press Ctrl+C in each terminal to stop"
echo ""

# Detect OS and terminal emulator
OS=$(uname -s)

if [ "$OS" = "Linux" ]; then
    # Try different terminal emulators on Linux
    if command -v gnome-terminal &> /dev/null; then
        TERMINAL="gnome-terminal --"
    elif command -v xterm &> /dev/null; then
        TERMINAL="xterm -e"
    elif command -v konsole &> /dev/null; then
        TERMINAL="konsole -e"
    else
        echo "ERROR: No supported terminal emulator found"
        echo "Please install gnome-terminal, xterm, or konsole"
        exit 1
    fi
elif [ "$OS" = "Darwin" ]; then
    # macOS - use AppleScript to open Terminal.app
    TERMINAL="osascript -e 'tell app \"Terminal\" to do script"
else
    echo "ERROR: Unsupported OS: $OS"
    exit 1
fi

# Launch publisher
echo "Launching Publisher..."
if [ "$OS" = "Darwin" ]; then
    osascript -e "tell app \"Terminal\" to do script \"cd '$BUILD_DIR' && echo 'Publisher (Process A)' && ./publisher\""
else
    $TERMINAL "cd '$BUILD_DIR' && echo 'Publisher (Process A)' && ./publisher; exec bash" &
fi
sleep 2

# Launch SHM consumer
echo "Launching SHM Consumer..."
if [ "$OS" = "Darwin" ]; then
    osascript -e "tell app \"Terminal\" to do script \"cd '$BUILD_DIR' && echo 'SHM Consumer (Process B)' && ./shm_consumer\""
else
    $TERMINAL "cd '$BUILD_DIR' && echo 'SHM Consumer (Process B)' && ./shm_consumer; exec bash" &
fi
sleep 1

# Launch TCP consumer
echo "Launching TCP Consumer..."
if [ "$OS" = "Darwin" ]; then
    osascript -e "tell app \"Terminal\" to do script \"cd '$BUILD_DIR' && echo 'TCP Consumer (Process C)' && ./tcp_consumer\""
else
    $TERMINAL "cd '$BUILD_DIR' && echo 'TCP Consumer (Process C)' && ./tcp_consumer; exec bash" &
fi

echo ""
echo "=========================================="
echo "All processes launched!"
echo "=========================================="
echo "Check the opened terminal windows for output"
echo "Press Ctrl+C in each terminal to stop the processes"
