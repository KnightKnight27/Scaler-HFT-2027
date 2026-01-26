#!/usr/bin/env bash
# Simple launcher for market_system: build, start, stop, status
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT_DIR/build"
LOG_DIR="/home/user"
PIDS_FILE="$ROOT_DIR/pids.txt"

start() {
  echo "Starting market_system (build -> run)"
  mkdir -p "$BUILD_DIR"
  pushd "$BUILD_DIR" >/dev/null
  cmake .. >/dev/null || { echo "cmake failed"; popd >/dev/null; return 1; }
  make -j >/dev/null || { echo "make failed"; popd >/dev/null; return 1; }
  popd >/dev/null
  # Optionally apply kernel/network tunings before starting (opt-in)
  if [ "${APPLY_TUNES:-0}" = "1" ]; then
    echo "APPLY_TUNES=1: applying recommended kernel tunings (may require sudo)"
    if [ "$(id -u)" -eq 0 ]; then
      bash "$ROOT_DIR/tune.sh" apply || echo "tune.sh failed"
    else
      sudo bash "$ROOT_DIR/tune.sh" apply || echo "sudo tune.sh failed or was cancelled"
    fi
  fi

  # stop any previous run
  stop >/dev/null 2>&1 || true

  # export default CPU pin envs and start publisher pinned to CPU 0
  export PUBLISHER_CPU=${PUBLISHER_CPU:-0}
  export TCP_CONSUMER_CPU=${TCP_CONSUMER_CPU:-1}
  export SHM_CONSUMER_CPU=${SHM_CONSUMER_CPU:-2}
  export PREFERRED_NUMA_NODE=${PREFERRED_NUMA_NODE:-}

  echo "Starting publisher..."
  taskset -c ${PUBLISHER_CPU} "$BUILD_DIR/publisher" > "$LOG_DIR/tmp_publisher.log" 2>&1 &
  pub_pid=$!
  echo $pub_pid > "$PIDS_FILE"

  sleep 0.1

  # start tcp consumer pinned to CPU 1
  echo "Starting tcp_consumer..."
  taskset -c ${TCP_CONSUMER_CPU} "$BUILD_DIR/tcp_consumer" > "$LOG_DIR/tmp_tcp_consumer.log" 2>&1 &
  echo $! >> "$PIDS_FILE"

  # start shm consumer pinned to CPU 2
  echo "Starting shm_consumer..."
  taskset -c ${SHM_CONSUMER_CPU} "$BUILD_DIR/shm_consumer" > "$LOG_DIR/tmp_shm_consumer.log" 2>&1 &
  echo $! >> "$PIDS_FILE"

  echo "Launched. Logs: $LOG_DIR/tmp_publisher.log, $LOG_DIR/tmp_tcp_consumer.log, $LOG_DIR/tmp_shm_consumer.log"
}

stop() {
  if [ -f "$PIDS_FILE" ]; then
    echo "Stopping processes listed in $PIDS_FILE"
    while read -r pid; do
      if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
        kill "$pid" 2>/dev/null || true
        sleep 0.05
        kill -0 "$pid" 2>/dev/null && kill -9 "$pid" 2>/dev/null || true
      fi
    done < "$PIDS_FILE"
    rm -f "$PIDS_FILE"
  else
    # try pkill by executable name as fallback
    pkill -f publisher || true
    pkill -f tcp_consumer || true
    pkill -f shm_consumer || true
  fi
}

status() {
  echo "PIDs file:" "$PIDS_FILE"
  if [ -f "$PIDS_FILE" ]; then
    nl -ba "$PIDS_FILE" || true
  else
    echo "No pids file. Processes may still be running. Use 'ps aux | grep publisher' to check."
  fi
}

case "$1" in
  start) start ;;
  stop) stop ;;
  status) status ;;
  restart) stop; start ;;
  *) echo "Usage: $0 {start|stop|status|restart}"; exit 2 ;;
esac
