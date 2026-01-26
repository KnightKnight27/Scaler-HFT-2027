#!/usr/bin/env bash
#
# Launch script for Market Data System
# Usage: ./launch.sh [build|start|stop|status|restart|clean|benchmark]
#

set -e

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT_DIR/build"
LOG_DIR="$ROOT_DIR/logs"
PIDS_FILE="$ROOT_DIR/.pids"
SHM_NAME="/market_data"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

log_info() { echo -e "${GREEN}[INFO]${NC} $1"; }
log_warn() { echo -e "${YELLOW}[WARN]${NC} $1"; }
log_error() { echo -e "${RED}[ERROR]${NC} $1"; }

build() {
    log_info "Building market_system..."
    mkdir -p "$BUILD_DIR"
    cd "$BUILD_DIR"
    cmake .. -DCMAKE_BUILD_TYPE=Release
    make -j$(nproc)
    cd "$ROOT_DIR"
    log_info "Build complete!"
}

clean_shm() {
    # Remove shared memory segment if it exists
    if [ -f "/dev/shm/market_data" ]; then
        rm -f /dev/shm/market_data
        log_info "Cleaned up shared memory segment"
    fi
}

start() {
    log_info "Starting Market Data System..."
    
    # Build if needed
    if [ ! -f "$BUILD_DIR/publisher" ]; then
        build
    fi

    # Stop any existing processes
    stop 2>/dev/null || true

    # Clean up old shared memory
    clean_shm

    # Create logs directory
    mkdir -p "$LOG_DIR"

    # Start publisher
    log_info "Starting publisher..."
    "$BUILD_DIR/publisher" > "$LOG_DIR/publisher.log" 2>&1 &
    echo $! > "$PIDS_FILE"
    sleep 0.5

    # Start TCP consumer
    log_info "Starting TCP consumer..."
    "$BUILD_DIR/tcp_consumer" > "$LOG_DIR/tcp_consumer.log" 2>&1 &
    echo $! >> "$PIDS_FILE"

    # Start SHM consumer
    log_info "Starting SHM consumer..."
    "$BUILD_DIR/shm_consumer" > "$LOG_DIR/shm_consumer.log" 2>&1 &
    echo $! >> "$PIDS_FILE"

    log_info "All processes started!"
    log_info "Logs: $LOG_DIR/"
    echo ""
    log_info "To view logs in real-time:"
    echo "  tail -f $LOG_DIR/publisher.log"
    echo "  tail -f $LOG_DIR/tcp_consumer.log"
    echo "  tail -f $LOG_DIR/shm_consumer.log"
}

stop() {
    log_info "Stopping Market Data System..."
    
    if [ -f "$PIDS_FILE" ]; then
        while read -r pid; do
            if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
                kill "$pid" 2>/dev/null || true
                sleep 0.1
                # Force kill if still running
                kill -0 "$pid" 2>/dev/null && kill -9 "$pid" 2>/dev/null || true
            fi
        done < "$PIDS_FILE"
        rm -f "$PIDS_FILE"
    fi

    # Also try pkill as fallback
    pkill -f "build/publisher" 2>/dev/null || true
    pkill -f "build/tcp_consumer" 2>/dev/null || true
    pkill -f "build/shm_consumer" 2>/dev/null || true

    log_info "All processes stopped"
}

status() {
    echo "=== Market Data System Status ==="
    echo ""
    
    if [ -f "$PIDS_FILE" ]; then
        echo "Process IDs:"
        cat "$PIDS_FILE"
        echo ""
        
        echo "Running processes:"
        while read -r pid; do
            if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
                ps -p "$pid" -o pid,comm,etime,rss
            fi
        done < "$PIDS_FILE"
    else
        log_warn "No PID file found. System may not be running."
    fi
}

benchmark() {
    log_info "Running benchmark..."
    
    # Build if needed
    if [ ! -f "$BUILD_DIR/benchmark" ]; then
        build
    fi

    # Make sure publisher is running
    if ! pgrep -f "build/publisher" > /dev/null; then
        log_warn "Publisher not running. Starting it..."
        mkdir -p "$LOG_DIR"
        "$BUILD_DIR/publisher" > "$LOG_DIR/publisher.log" 2>&1 &
        sleep 1
    fi

    # Run benchmark
    "$BUILD_DIR/benchmark" ${1:-5}
}

case "${1:-help}" in
    build)
        build
        ;;
    start)
        start
        ;;
    stop)
        stop
        ;;
    restart)
        stop
        sleep 1
        start
        ;;
    status)
        status
        ;;
    clean)
        stop
        clean_shm
        rm -rf "$BUILD_DIR"
        rm -rf "$LOG_DIR"
        log_info "Cleaned build and logs"
        ;;
    benchmark)
        benchmark $2
        ;;
    *)
        echo "Usage: $0 {build|start|stop|restart|status|clean|benchmark [duration]}"
        echo ""
        echo "Commands:"
        echo "  build      - Build the project"
        echo "  start      - Start all processes (publisher, tcp_consumer, shm_consumer)"
        echo "  stop       - Stop all processes"
        echo "  restart    - Restart all processes"
        echo "  status     - Show status of running processes"
        echo "  clean      - Stop processes and remove build/logs"
        echo "  benchmark  - Run latency benchmark (default 5 seconds)"
        exit 1
        ;;
esac
