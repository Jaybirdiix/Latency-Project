#!/bin/bash

set -e

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 <number_of_workers>"
    exit 1
fi

COUNT=$1

if ! [[ "$COUNT" =~ ^[0-9]+$ ]]; then
    echo "Worker count must be a non-negative integer"
    exit 1
fi

PIDS=()

cleanup() {
    echo
    echo "Stopping workers..."

    for PID in "${PIDS[@]}"; do
        kill "$PID" 2>/dev/null || true
    done

    for PID in "${PIDS[@]}"; do
        wait "$PID" 2>/dev/null || true
    done
}

trap cleanup EXIT INT TERM

echo "Starting $COUNT CPU workers..."

for ((i = 0; i < COUNT; i++)); do
    yes > /dev/null &
    PIDS+=($!)
done

echo "Workers running."
echo "PIDs: ${PIDS[*]}"
echo "Press Ctrl-C to stop them."

# Keep this script alive until you Ctrl-C.
wait