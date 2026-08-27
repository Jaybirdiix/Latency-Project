#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <time.h>
#include "socket_io.h"
#include <sys/un.h>
#include <stdlib.h>
#include <netinet/tcp.h> // for nodelay disable / enable

#define PORT 8080
#define WARMUP 1000
#define NUM_REQUESTS 10000

#include "transport.h"

uint64_t current_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);

    return (uint64_t)ts.tv_sec * 1000000000ULL +
           (uint64_t)ts.tv_nsec;
}

int main(int argc, char *argv[])
{
    if (argc < 2 || argc > 5) {
        fprintf(
            stderr,
            "Usage: %s <message_size> [--nodelay] [--split-write] [--busy-poll]\n",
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
    int split_write = 0;
    int busy_poll = 0;

    for (int i = 2; i < argc; i++) {

        if (strcmp(argv[i], "--nodelay") == 0) {
            nodelay = 1;

        } else if (strcmp(argv[i], "--split-write") == 0) {
            split_write = 1;

        } else if (strcmp(argv[i], "--busy-poll") == 0) {
            busy_poll = 1;

        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 1;
        }
    }


    // end parsing


    // 1. socket()
    int client_filedescriptor;

    if (TRANSPORT == TRANSPORT_UNIX) {
        struct sockaddr_un address;

        memset(&address, 0, sizeof(address));

        client_filedescriptor = socket(AF_UNIX, SOCK_STREAM, 0);

        if (client_filedescriptor == -1) {
            perror("socket failed");
            return 1;
        }

        address.sun_family = AF_UNIX;

        strncpy(
            address.sun_path,
            "/tmp/latency_lab.sock",
            sizeof(address.sun_path) - 1
        );

        // 3. connect()
        if (connect(client_filedescriptor, (struct sockaddr *)&address, sizeof(address)) == -1) {
            perror("connect failed");
            close(client_filedescriptor);
            return 1;
        }

    } else if (TRANSPORT == TRANSPORT_TCP) {
        struct sockaddr_in address;
        client_filedescriptor = socket(AF_INET, SOCK_STREAM, 0);
        if (client_filedescriptor == -1) {
            perror("socket failed");
            return 1;
        }
        // 2. create sockaddr_in for:
        //       127.0.0.1
        //       port 8080
        memset(&address, 0, sizeof(address));
        address.sin_family = AF_INET;
        inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
        address.sin_port = htons(PORT);

        // 3. connect()
        if (connect(client_filedescriptor, (struct sockaddr *)&address, sizeof(address)) == -1) {
            perror("connect failed");
            close(client_filedescriptor);
            return 1;
        }

        if (setsockopt(
            client_filedescriptor,
            IPPROTO_TCP, // ??
            TCP_NODELAY, // disables it
            &nodelay,
            sizeof(nodelay)
        ) == -1) {
            perror("setsockopt TCP_NODELAY");
            close(client_filedescriptor);
            return 1;
        }

    } else if (TRANSPORT == TRANSPORT_UDP) {
        struct sockaddr_in address; // like tcp loopbakc

        memset(&address, 0, sizeof(address));

        address.sin_family = AF_INET;
        address.sin_port = htons(PORT);

        if (inet_pton(
                AF_INET,
                "127.0.0.1",
                &address.sin_addr
            ) != 1) {

            perror("inet_pton");
            return 1;
        }

        client_filedescriptor = socket(AF_INET, SOCK_DGRAM, 0); // here we use datagrams instead of sock_stream

        if (client_filedescriptor == -1) {
            perror("socket failed");
            return 1;
        }

        if (connect(client_filedescriptor, (struct sockaddr *)&address, sizeof(address)) == -1) {
            perror("connect failed");
            close(client_filedescriptor);
            return 1;
        }
    }

    fprintf(
        stderr,
        "Running %d warmup + %d measured requests\n",
        WARMUP,
        NUM_REQUESTS
    );


    
    // 4. send x bytes
    char *buffer = malloc(message_size);

    if (buffer == NULL) {
        perror("malloc");
        close(client_filedescriptor);
        return 1;
    }

    memset(buffer, 'A', message_size);

    size_t total_send_calls = 0;
    size_t total_recv_calls = 0;

    size_t max_send_calls = 0;
    size_t max_recv_calls = 0;

    uint64_t latencies[NUM_REQUESTS];

    for (int i = 0; i < NUM_REQUESTS + WARMUP; i++) {
        // start timer
        size_t send_calls = 1;
        size_t recv_calls = 1;
        uint64_t start = current_time();

        if (TRANSPORT == TRANSPORT_UDP) {

            ssize_t bytes_sent =
                send(
                    client_filedescriptor,
                    buffer,
                    message_size,
                    0
                );

            if (bytes_sent == -1) {
                perror("send failed");
                close(client_filedescriptor);
                return 1;
            }

            if ((size_t)bytes_sent != message_size) {
                fprintf(stderr, "unexpected UDP send size\n");
                close(client_filedescriptor);
                return 1;
            }

            ssize_t bytes_received =
                recv(
                    client_filedescriptor,
                    buffer,
                    message_size,
                    0
                );

            if (bytes_received == -1) {
                perror("recv failed");
                close(client_filedescriptor);
                return 1;
            }

            if ((size_t)bytes_received != message_size) {
                fprintf(stderr, "unexpected UDP packet size\n");
                close(client_filedescriptor);
                return 1;
            }

        } else {

            if (TRANSPORT == TRANSPORT_TCP && split_write) {
                size_t first_send_calls = 0;
                size_t second_send_calls = 0;

                if (send_all(
                        client_filedescriptor,
                        buffer,
                        1,
                        &first_send_calls
                    ) == -1) {
                    // error
                    perror("first send failed");
                    free(buffer);
                    close(client_filedescriptor);
                    return 1;
                }

                if (send_all(
                        client_filedescriptor,
                        buffer + 1,
                        message_size - 1,
                        &second_send_calls
                    ) == -1) {
                    // error
                    perror("second send failed");
                    free(buffer);
                    close(client_filedescriptor);
                    return 1;
                }

                send_calls =
                    first_send_calls +
                    second_send_calls;
            } else {

                if (send_all(
                        client_filedescriptor,
                        buffer,
                        message_size,
                        &send_calls
                    ) == -1) {

                    perror("send failed");
                    free(buffer);
                    close(client_filedescriptor);
                    return 1;
                }

            }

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

            if (result != 0) {
                fprintf(stderr, "receive failed\n");
                free(buffer);
                close(client_filedescriptor);
                return 1;
            }

        }

        uint64_t end = current_time();

        // 6. print what came back
        // printf("Received %d bytes: %.*s\n", bytes_received, bytes_received, buffer);
        if (i >= WARMUP) {
            
            latencies[i - WARMUP] = end - start;
            // printf("%llu\n", (unsigned long long)(end - start));
            total_send_calls += send_calls;
            total_recv_calls += recv_calls;

            if (send_calls > max_send_calls) {
                max_send_calls = send_calls;
            }

            if (recv_calls > max_recv_calls) {
                max_recv_calls = recv_calls;
            }
        }
        // 7. close()
    }
    for (int i = 0; i < NUM_REQUESTS; i++) {
        printf("%llu\n",
            (unsigned long long)latencies[i]);
    }
    fprintf(
        stderr,
        "CLIENT I/O: avg send calls/request = %.3f, max = %zu\n",
        (double)total_send_calls / NUM_REQUESTS,
        max_send_calls
    );

    fprintf(
        stderr,
        "CLIENT I/O: avg recv calls/request = %.3f, max = %zu\n",
        (double)total_recv_calls / NUM_REQUESTS,
        max_recv_calls
    );


    free(buffer);
    close(client_filedescriptor);

    return 0;
}