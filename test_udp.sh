#!/bin/bash

set -e
set -m

SERVER_PID=""

cleanup() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi

    SERVER_PID=""
}

trap cleanup EXIT

run_test() {
    ./build/udp_server 8 > /dev/null &
    SERVER_PID=$!

    sleep 0.2

    ./build/udp_client 8 > /tmp/udp_function.txt

    cleanup
}

run_test

python3 analyze.py /tmp/udp_function.txt UDP 8