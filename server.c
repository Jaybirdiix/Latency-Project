

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdbool.h> // for true / false

#include <arpa/inet.h> // for inet_pton()
#include <sys/un.h> // for unix domain sockets

#include "socket_io.h"

#include "transport.h"
#include <stdlib.h>

#include <netinet/tcp.h> // for NODELAY

#define PORT 8080 // why 8080? 
#define WARMUP 1000


int main(int argc, char *argv[])
{
    if (argc < 2 || argc > 4) {
        fprintf(
            stderr,
            "Usage: %s <message_size> [--nodelay] [--busy-poll]\n",
            argv[0]
        );
        return 1;
    }

    size_t message_size = strtoul(argv[1], NULL, 10);

    if (message_size == 0) {
        fprintf(stderr, "Invalid message size\n");
        return 1;
    }

    int nodelay = 0;
    int busy_poll = 0;

    for (int i = 2; i < argc; i++) {

        if (strcmp(argv[i], "--nodelay") == 0) {
            nodelay = 1;

        } else if (strcmp(argv[i], "--busy-poll") == 0) {
            busy_poll = 1;

        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    // 1. socket()
    int server_filedescriptor;
    
    // domain, type, protocol
    // domain is af_inet which means ipv4 address space
    // type is sock_stream which is a reliable, connection-oriented, sequential and bidirectional byte stream
    // can replace with SOCK_DGRAM for udp
    // 0 means tell the os to automatically choose the default protocol appropriate for the requested address. family and socket type. For example, for AF_INET and SOCK_STREAM, the default protocol is TCP. For AF_INET and SOCK_DGRAM, the default protocol is UDP.

    if (TRANSPORT == TRANSPORT_UNIX) {
        struct sockaddr_un address;

        memset(&address, 0, sizeof(address));
        address.sun_family = AF_UNIX;

        strncpy(
            address.sun_path,
            "/tmp/latency_lab.sock",
            sizeof(address.sun_path) - 1
        );

        unlink(address.sun_path);

        server_filedescriptor =
            socket(AF_UNIX, SOCK_STREAM, 0);

        if (server_filedescriptor == -1) {
            perror("socket");
            return 1;
        }

        if (bind(
                server_filedescriptor,
                (struct sockaddr *)&address,
                sizeof(address)
            ) == -1) {
            perror("bind");
            close(server_filedescriptor);
            return 1;
        }

    } else if (TRANSPORT == TRANSPORT_TCP) {

        struct sockaddr_in address;

        memset(&address, 0, sizeof(address));

        address.sin_family = AF_INET;
        address.sin_port = htons(PORT);

        inet_pton(
            AF_INET,
            "127.0.0.1",
            &address.sin_addr
        );

        server_filedescriptor =
            socket(AF_INET, SOCK_STREAM, 0);

        if (server_filedescriptor == -1) {
            perror("socket");
            return 1;
        }

        int reuse = 1;

        if (setsockopt(
                server_filedescriptor,
                SOL_SOCKET,
                SO_REUSEADDR,
                &reuse,
                sizeof(reuse)
            ) == -1) {

            perror("setsockopt SO_REUSEADDR");
            close(server_filedescriptor);
            return 1;
        }

        if (bind(
                server_filedescriptor,
                (struct sockaddr *)&address,
                sizeof(address)
            ) == -1) {
            perror("bind");
            close(server_filedescriptor);
            return 1;
        }

    } else if (TRANSPORT == TRANSPORT_UDP) {
        struct sockaddr_in address;

        memset(&address, 0, sizeof(address));

        address.sin_family = AF_INET;
        address.sin_port = htons(PORT);

        inet_pton(
            AF_INET,
            "127.0.0.1",
            &address.sin_addr
        );

        server_filedescriptor =
            socket(AF_INET, SOCK_DGRAM, 0);

        if (server_filedescriptor == -1) {
            perror("socket");
            return 1;
        }

        if (bind(
                server_filedescriptor,
                (struct sockaddr *)&address,
                sizeof(address)
            ) == -1) {

            perror("bind");
            close(server_filedescriptor);
            return 1;
        }
    } else {
        fprintf(stderr, "No transport selected\n");
        return 1;
    }
    if (TRANSPORT == TRANSPORT_TCP) {
        printf("Socket bound to port %d\n", PORT);
    }
    
    char *buffer = malloc(message_size);

    if (buffer == NULL) {
        perror("malloc");
        close(server_filedescriptor);
        return 1;
    }

    size_t total_recv_calls = 0;
    size_t total_send_calls = 0;
    size_t max_recv_calls = 0;
    size_t max_send_calls = 0;
    size_t request_count = 0;
    size_t measured_request_count = 0;

    if (TRANSPORT == TRANSPORT_UDP) {
        while (1) {

            struct sockaddr_in client_address;
            socklen_t client_address_length =
                sizeof(client_address);

            ssize_t bytes_received =
                recvfrom(
                    server_filedescriptor,
                    buffer,
                    message_size,
                    0,
                    (struct sockaddr *)&client_address,
                    &client_address_length
                );

            if (bytes_received == -1) {
                perror("recvfrom");
                break;
            }
            if ((size_t)bytes_received != message_size) {
                fprintf(stderr,
                        "Unexpected UDP datagram size: %zd bytes\n",
                        bytes_received);
                continue;
            }

            ssize_t bytes_sent =
                sendto(
                    server_filedescriptor,
                    buffer,
                    bytes_received,
                    0,
                    (struct sockaddr *)&client_address,
                    client_address_length
                );

            if (bytes_sent == -1) {
                perror("sendto");
                break;
            }

            if (bytes_sent != bytes_received) {
                fprintf(stderr, "Incomplete UDP send\n");
                break;
            }
        }
    } else {
        // 3. listen()
        // make listening socket
        // backlog - max num of pending connections that can queue up before the server startrs rejecting new requests
        if (listen(server_filedescriptor, 5) == -1) {
            perror("listen failed");
            free(buffer);
            close(server_filedescriptor);
            return 1;
        }

        // 4. accept()
        int client_filedescriptor = accept(server_filedescriptor, NULL, NULL);
        if (client_filedescriptor == -1) {
            perror("accept failed");
            free(buffer);
            close(server_filedescriptor);
            return 1;
        }

        if (TRANSPORT == TRANSPORT_TCP) {

            if (setsockopt(
                    client_filedescriptor,
                    IPPROTO_TCP,
                    TCP_NODELAY,
                    &nodelay,
                    sizeof(nodelay)
                ) == -1) {

                perror("setsockopt TCP_NODELAY");
                close(client_filedescriptor);
                return 1;
            }
        }

        while (1) {

            size_t recv_calls = 0;
            size_t send_calls = 0;

            int result;

            if (busy_poll) {
                result =
                    receive_all_busy(
                        client_filedescriptor,
                        buffer,
                        message_size,
                        &recv_calls
                    );
            } else {
                result =
                    receive_all(
                        client_filedescriptor,
                        buffer,
                        message_size,
                        &recv_calls
                    );
            }

            if (result == -1) {
                perror("recv");
                break;
            }

            if (result == 1) {
                break;
            }

            if (send_all(
                    client_filedescriptor,
                    buffer,
                    message_size,
                    &send_calls
                ) == -1) {

                perror("send");
                break;
            }

            if (request_count >= WARMUP) {

                total_recv_calls += recv_calls;
                total_send_calls += send_calls;

                if (recv_calls > max_recv_calls) {
                    max_recv_calls = recv_calls;
                }

                if (send_calls > max_send_calls) {
                    max_send_calls = send_calls;
                }

                measured_request_count++;
            }

            request_count++;
        }
        close(client_filedescriptor);
    }

    // close everything
    free(buffer);
    close(server_filedescriptor);
    
    
    if (measured_request_count > 0) {
        fprintf(
            stderr,
            "SERVER I/O: avg recv calls/request = %.3f, max = %zu\n",
            (double)total_recv_calls / measured_request_count,
            max_recv_calls
        );

        fprintf(
            stderr,
            "SERVER I/O: avg send calls/request = %.3f, max = %zu\n",
            (double)total_send_calls / measured_request_count,
            max_send_calls
        );
    }

    if (TRANSPORT == TRANSPORT_UNIX) {
        unlink("/tmp/latency_lab.sock");
    }
    return 0;
}