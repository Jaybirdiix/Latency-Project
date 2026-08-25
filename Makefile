CC = cc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11

TRANSPORT ?= TRANSPORT_TCP
MESSAGE_SIZE ?= 8

CPPFLAGS = -DTRANSPORT=$(TRANSPORT) -DMESSAGE_SIZE=$(MESSAGE_SIZE)

all: server client

server: server.c socket_io.c socket_io.h transport.h
	$(CC) $(CFLAGS) $(CPPFLAGS) server.c socket_io.c -o server

client: client.c socket_io.c socket_io.h transport.h
	$(CC) $(CFLAGS) $(CPPFLAGS) client.c socket_io.c -o client

clean:
	rm -f server client