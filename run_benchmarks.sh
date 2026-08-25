#!/bin/bash

set -e
set -m

STREAM_SIZES=(
    8 16 32 64 128 256 512
    1024 2048 4096 8192
    16384 32768 65536
)

UDP_SIZES=(
    8 16 32 64 128 256 512
    1024 2048 4096 8192
)

mkdir -p build
mkdir -p results/tcp
mkdir -p results/udp
mkdir -p results/unix

rm -f results/message_size_results.csv

SERVER_PID=""

cleanup() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    SERVER_PID=""
}

trap cleanup EXIT
trap 'cleanup; exit 130' INT
trap 'cleanup; exit 143' TERM


# --------------------------------------------------
# Phase 1: compile everything
# --------------------------------------------------

echo "Compiling TCP..."
make -B TRANSPORT=TRANSPORT_TCP server client > /dev/null
cp server build/tcp_server
cp client build/tcp_client

echo "Compiling UDP..."
make -B TRANSPORT=TRANSPORT_UDP server client > /dev/null
cp server build/udp_server
cp client build/udp_client

echo "Compiling Unix..."
make -B TRANSPORT=TRANSPORT_UNIX server client > /dev/null
cp server build/unix_server
cp client build/unix_client

echo "Compilation complete."

# No compiler activity during benchmarking.
sleep 2


# --------------------------------------------------
# Run one transport
# --------------------------------------------------

run_transport() {
    NAME=$1
    SERVER=$2
    CLIENT=$3
    shift 3

    SIZES=("$@")

    echo
    echo "===================="
    echo "$NAME"
    echo "===================="

    for SIZE in "${SIZES[@]}"; do
        cleanup

        echo
        echo "Running $NAME, ${SIZE} bytes..."

        "$SERVER" "$SIZE" > /dev/null &
        SERVER_PID=$!

        sleep 0.2

        if ! kill -0 "$SERVER_PID" 2>/dev/null; then
            echo "ERROR: server failed to start"
            wait "$SERVER_PID" || true
            SERVER_PID=""
            exit 1
        fi

        "$CLIENT" "$SIZE" > "results/$NAME/${NAME}_${SIZE}.txt"

        cleanup

        python3 analyze.py \
            "results/$NAME/${NAME}_${SIZE}.txt" \
            "$NAME" \
            "$SIZE"
    done
}


# --------------------------------------------------
# Benchmark phase
# --------------------------------------------------

run_transport \
    udp \
    ./build/udp_server \
    ./build/udp_client \
    "${UDP_SIZES[@]}"

run_transport \
    tcp \
    ./build/tcp_server \
    ./build/tcp_client \
    "${STREAM_SIZES[@]}"
    
run_transport \
    unix \
    ./build/unix_server \
    ./build/unix_client \
    "${STREAM_SIZES[@]}"

echo
echo "All benchmarks complete."