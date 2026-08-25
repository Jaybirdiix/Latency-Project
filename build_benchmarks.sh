#!/bin/bash

set -e

mkdir -p build

echo "Building TCP..."
make -B TRANSPORT=TRANSPORT_TCP server client > /dev/null
cp server build/tcp_server
cp client build/tcp_client

echo "Building UDP..."
make -B TRANSPORT=TRANSPORT_UDP server client > /dev/null
cp server build/udp_server
cp client build/udp_client

echo "Building Unix..."
make -B TRANSPORT=TRANSPORT_UNIX server client > /dev/null
cp server build/unix_server
cp client build/unix_client

echo "Done."