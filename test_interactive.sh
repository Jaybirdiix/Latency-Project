#!/bin/bash

set -e

bash -ic '
set -m

./build/udp_server 8 > /dev/null &
SERVER_PID=$!

echo "INTERACTIVE SUBSHELL:"
ps -o pid,ppid,pgid,tpgid,stat,pri,nice,command -p $$

echo "INTERACTIVE SERVER:"
ps -o pid,ppid,pgid,tpgid,stat,pri,nice,command -p "$SERVER_PID"

sleep 0.2

./build/udp_client 8 > /tmp/udp_interactive.txt

kill "$SERVER_PID" 2>/dev/null || true
wait "$SERVER_PID" 2>/dev/null || true
'

python3 analyze.py /tmp/udp_interactive.txt UDP 8