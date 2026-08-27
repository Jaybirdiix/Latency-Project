#!/bin/bash

set -e

MESSAGE_SIZE=64
TRIALS=3

# Number of competing CPU-burning processes.
LOAD_LEVELS=(0 1 2 4 6 8 9 10 11 12 13 14 16 20 24)

RESULT_DIR="results/cpu_contention"

mkdir -p "$RESULT_DIR"

SERVER_PID=""
WORKER_PIDS=()

cleanup_server() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    SERVER_PID=""
}

cleanup_workers() {
    for PID in "${WORKER_PIDS[@]}"; do
        kill "$PID" 2>/dev/null || true
    done

    for PID in "${WORKER_PIDS[@]}"; do
        wait "$PID" 2>/dev/null || true
    done

    WORKER_PIDS=()
}

cleanup() {
    cleanup_server
    cleanup_workers
}

trap cleanup EXIT INT TERM


start_workers() {
    COUNT=$1

    WORKER_PIDS=()

    for ((i = 0; i < COUNT; i++)); do
        yes > /dev/null &
        WORKER_PIDS+=($!)
    done

    # Give macOS a moment to schedule the workers.
    sleep 1
}


LOGICAL_CPUS=$(sysctl -n hw.logicalcpu)

echo "Logical CPUs: $LOGICAL_CPUS"
echo "Message size: $MESSAGE_SIZE bytes"
echo


for LOAD in "${LOAD_LEVELS[@]}"; do

    echo
    echo "================================"
    echo "CPU contention: $LOAD workers"
    echo "================================"

    mkdir -p "$RESULT_DIR/load_${LOAD}"

    for ((TRIAL = 1; TRIAL <= TRIALS; TRIAL++)); do

        echo "Trial $TRIAL / $TRIALS"

        cleanup

        start_workers "$LOAD"

        ./build/tcp_server "$MESSAGE_SIZE" > /dev/null 2>/dev/null &
        SERVER_PID=$!

        sleep 0.2

        if ! kill -0 "$SERVER_PID" 2>/dev/null; then
            echo "ERROR: server failed to start"
            exit 1
        fi

        ./build/tcp_client "$MESSAGE_SIZE" \
            > "$RESULT_DIR/load_${LOAD}/trial_${TRIAL}.txt" \
            2> "$RESULT_DIR/load_${LOAD}/trial_${TRIAL}_client.log"

        wait "$SERVER_PID" 2>/dev/null || true
        SERVER_PID=""

        cleanup_workers

        sleep 1

    done
done


echo
echo "CPU contention benchmark complete."