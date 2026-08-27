#!/bin/bash

set -e

MESSAGE_SIZE=64
TRIALS=3
LOAD_LEVELS=(0 1 2 4 6 8 10 12 14 16 20 24)
RESULT_DIR="results/busy_poll"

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

if [ ! -x "./cpu_worker" ]; then
    echo "ERROR: ./cpu_worker not found or not executable"
    echo "Build it with: cc -O2 cpu_worker.c -o cpu_worker"
    exit 1
fi

start_workers() {
    COUNT=$1
    WORKER_PIDS=()
    for ((i = 0; i < COUNT; i++)); do
        ./cpu_worker &
        WORKER_PIDS+=($!)
    done
    sleep 1
}

run_mode() {
    MODE_NAME=$1
    SERVER_FLAG=$2

    echo
    echo "================================"
    echo "$MODE_NAME"
    echo "================================"

    for LOAD in "${LOAD_LEVELS[@]}"; do
        echo
        echo "$MODE_NAME | workers=$LOAD"

        mkdir -p "$RESULT_DIR/$MODE_NAME/load_$LOAD"

        for ((TRIAL = 1; TRIAL <= TRIALS; TRIAL++)); do
            echo "trial=$TRIAL"

            cleanup
            start_workers "$LOAD"

            ./build/tcp_server "$MESSAGE_SIZE" $SERVER_FLAG > /dev/null 2> "$RESULT_DIR/$MODE_NAME/load_$LOAD/trial_${TRIAL}_server.log" &
            SERVER_PID=$!

            sleep 0.2

            if ! kill -0 "$SERVER_PID" 2>/dev/null; then
                echo "ERROR: server failed to start"
                exit 1
            fi

            ./build/tcp_client "$MESSAGE_SIZE" \
                > "$RESULT_DIR/$MODE_NAME/load_$LOAD/trial_${TRIAL}.txt" \
                2> "$RESULT_DIR/$MODE_NAME/load_$LOAD/trial_${TRIAL}_client.log"

            wait "$SERVER_PID" 2>/dev/null || true
            SERVER_PID=""

            cleanup_workers
            sleep 1
        done
    done
}

run_mode "blocking" ""
run_mode "busy" "--busy-poll"

echo
echo "Busy-poll benchmark complete."