#!/bin/bash

set -e

./build/udp_server 8 > /dev/null &
SERVER_PID=$!

cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
    wait "$SERVER_PID" 2>/dev/null || true
}

trap cleanup EXIT

echo "NONINTERACTIVE SHELL:"
ps -o pid,ppid,pgid,tpgid,stat,pri,nice,command -p $$

echo "NONINTERACTIVE SERVER:"
ps -o pid,ppid,pgid,tpgid,stat,pri,nice,command -p "$SERVER_PID"

sleep 0.2

./build/udp_client 8 > /tmp/udp_noninteractive.txt

cleanup
trap - EXIT

python3 analyze.py /tmp/udp_noninteractive.txt UDP 8