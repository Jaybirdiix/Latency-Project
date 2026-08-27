#!/bin/bash

set -e

SIZES=(8 16 32 64 128 256 512 1024)

RESULT_DIR="results/tcp_nodelay"

mkdir -p "$RESULT_DIR/single_off"
mkdir -p "$RESULT_DIR/single_on"
mkdir -p "$RESULT_DIR/split_off"
mkdir -p "$RESULT_DIR/split_on"

SERVER_PID=""

cleanup() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    SERVER_PID=""
}

trap cleanup EXIT INT TERM


run_test() {
    SIZE=$1
    NODELAY=$2
    SPLIT=$3

    # Build command-line flags
    SERVER_FLAGS=()
    CLIENT_FLAGS=()

    if [ "$NODELAY" = "on" ]; then
        SERVER_FLAGS+=("--nodelay")
        CLIENT_FLAGS+=("--nodelay")
    fi

    if [ "$SPLIT" = "on" ]; then
        CLIENT_FLAGS+=("--split-write")
    fi

    # Pick output directory
    if [ "$SPLIT" = "on" ] && [ "$NODELAY" = "on" ]; then
        MODE="split_on"

    elif [ "$SPLIT" = "on" ]; then
        MODE="split_off"

    elif [ "$NODELAY" = "on" ]; then
        MODE="single_on"

    else
        MODE="single_off"
    fi

    echo \
        "size=$SIZE, NODELAY=$NODELAY, split=$SPLIT"

    ./build/tcp_server \
        "$SIZE" \
        "${SERVER_FLAGS[@]}" \
        > /dev/null &

    SERVER_PID=$!

    sleep 0.2

    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        echo "ERROR: TCP server failed to start"
        wait "$SERVER_PID" || true
        SERVER_PID=""
        exit 1
    fi

    ./build/tcp_client \
        "$SIZE" \
        "${CLIENT_FLAGS[@]}" \
        > "$RESULT_DIR/$MODE/tcp_${SIZE}.txt"

    wait "$SERVER_PID" 2>/dev/null || true
    SERVER_PID=""

    cleanup
}


echo
echo "================================"
echo "Single write — NODELAY OFF"
echo "================================"

for SIZE in "${SIZES[@]}"; do
    run_test "$SIZE" off off
done


echo
echo "================================"
echo "Single write — NODELAY ON"
echo "================================"

for SIZE in "${SIZES[@]}"; do
    run_test "$SIZE" on off
done


echo
echo "================================"
echo "Split write — NODELAY OFF"
echo "================================"

for SIZE in "${SIZES[@]}"; do
    run_test "$SIZE" off on
done


echo
echo "================================"
echo "Split write — NODELAY ON"
echo "================================"

for SIZE in "${SIZES[@]}"; do
    run_test "$SIZE" on on
done


echo
echo "Benchmark complete."