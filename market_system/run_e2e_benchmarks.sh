#!/bin/bash
# Automated end-to-end benchmark runner for TCP vs SHM, tuned and untuned
set -e

ROOT=$(dirname "$0")
cd "$ROOT"

RESULTS=benchmark_results_e2e.txt
rm -f "$RESULTS"

function run_bench() {
    local mode="$1"
    local duration=2
    local min_msgs=10000
    echo "==== $mode ====" | tee -a "$RESULTS"
    ./launch.sh restart
    sleep 2
    echo "[BENCHMARK] Running TCP..." | tee -a "$RESULTS"
    ./build/benchmark tcp $duration $min_msgs | tee -a "$RESULTS"
    echo "[BENCHMARK] Running SHM..." | tee -a "$RESULTS"
    ./build/benchmark shm $duration $min_msgs | tee -a "$RESULTS"
}

# Untuned
run_bench "Untuned"

# Tuned
if [ -f ./tune.sh ]; then
    echo "[TUNING] Applying system tuning..." | tee -a "$RESULTS"
    sudo ./tune.sh
fi
run_bench "Tuned"

echo "\nAll end-to-end benchmarks complete. See $RESULTS for details."
