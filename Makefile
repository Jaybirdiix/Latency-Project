CC = cc

CFLAGS = -Wall -Wextra -Wpedantic -std=c11

TRANSPORT ?= TRANSPORT_TCP

MESSAGE_SIZE ?= 8

CPPFLAGS = -Isrc -DTRANSPORT=$(TRANSPORT) -DMESSAGE_SIZE=$(MESSAGE_SIZE)

all: server client

server: src/server.c src/socket_io.c src/socket_io.h src/transport.h

	mkdir -p build
	$(CC) $(CFLAGS) $(CPPFLAGS) src/server.c src/socket_io.c -o build/server

client: src/client.c src/socket_io.c src/socket_io.h src/transport.h

	mkdir -p build
	$(CC) $(CFLAGS) $(CPPFLAGS) src/client.c src/socket_io.c -o build/client

clean:

	rm -f build/server build/client