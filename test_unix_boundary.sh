#!/bin/bash

set -e

SIZES=(
    8191
    8192
    8193
    8200
    8256
    8448
    8704
    8960
    9216
)

RESULT_DIR="results/unix_boundary"
SUMMARY="$RESULT_DIR/summary.csv"

mkdir -p "$RESULT_DIR"

echo \
"size,p50_us,p99_us,client_send_avg,client_recv_avg,server_send_avg,server_recv_avg" \
> "$SUMMARY"

SERVER_PID=""

cleanup() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    SERVER_PID=""
}

trap cleanup EXIT INT TERM


for SIZE in "${SIZES[@]}"; do

    echo
    echo "Testing $SIZE bytes..."

    RAW_FILE="$RESULT_DIR/unix_${SIZE}.txt"
    CLIENT_LOG="$RESULT_DIR/client_${SIZE}.log"
    SERVER_LOG="$RESULT_DIR/server_${SIZE}.log"
    ANALYSIS_LOG="$RESULT_DIR/analysis_${SIZE}.txt"

    # Start server.
    ./build/unix_server "$SIZE" \
        > /dev/null \
        2> "$SERVER_LOG" &

    SERVER_PID=$!

    sleep 0.2

    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        echo "ERROR: server failed to start"
        exit 1
    fi

    # Run benchmark.
    ./build/unix_client "$SIZE" \
        > "$RAW_FILE" \
        2> "$CLIENT_LOG"

    # Unix server should exit after the client disconnects.
    wait "$SERVER_PID" 2>/dev/null || true
    SERVER_PID=""

    # Analyze latency.
    python3 analyze.py \
        "$RAW_FILE" \
        UNIX \
        "$SIZE" \
        | tee "$ANALYSIS_LOG"

    # Extract latency statistics.
    P50=$(
        awk '/^p50:/ {print $2}' "$ANALYSIS_LOG"
    )

    P99=$(
        awk '/^p99:/ {print $2}' "$ANALYSIS_LOG"
    )

    # Extract syscall counts.
    CLIENT_SEND=$(
        sed -n \
        's/.*avg send calls\/request = \([0-9.]*\),.*/\1/p' \
        "$CLIENT_LOG"
    )

    CLIENT_RECV=$(
        sed -n \
        's/.*avg recv calls\/request = \([0-9.]*\),.*/\1/p' \
        "$CLIENT_LOG"
    )

    SERVER_SEND=$(
        sed -n \
        's/.*avg send calls\/request = \([0-9.]*\),.*/\1/p' \
        "$SERVER_LOG"
    )

    SERVER_RECV=$(
        sed -n \
        's/.*avg recv calls\/request = \([0-9.]*\),.*/\1/p' \
        "$SERVER_LOG"
    )

    echo \
"$SIZE,$P50,$P99,$CLIENT_SEND,$CLIENT_RECV,$SERVER_SEND,$SERVER_RECV" \
>> "$SUMMARY"

done


echo
echo "Boundary experiment complete."
echo "Summary:"
column -s, -t "$SUMMARY"