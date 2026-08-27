#include "socket_io.h"

#include <sys/socket.h>
#include <unistd.h>

int send_all(
    int fd,
    const char *buffer,
    size_t length,
    size_t *syscall_count
)
{
    size_t total_sent = 0;
    size_t calls = 0;

    while (total_sent < length) {

        ssize_t bytes_sent = send(
            fd,
            buffer + total_sent,
            length - total_sent,
            0
        );

        calls++;

        if (bytes_sent == -1) {
            return -1;
        }

        total_sent += (size_t)bytes_sent;
    }

    if (syscall_count != NULL) {
        *syscall_count = calls;
    }

    return 0;
}


int receive_all(
    int fd,
    char *buffer,
    size_t length,
    size_t *syscall_count
)
{
    size_t total_received = 0;
    size_t calls = 0;

    while (total_received < length) {

        ssize_t bytes_received = recv(
            fd,
            buffer + total_received,
            length - total_received,
            0
        );

        calls++;

        if (bytes_received == -1) {
            return -1;
        }

        if (bytes_received == 0) {
            return 1;
        }

        total_received += (size_t)bytes_received;
    }

    if (syscall_count != NULL) {
        *syscall_count = calls;
    }

    return 0;
}

#include <errno.h>

int receive_all_busy(
    int fd,
    char *buffer,
    size_t length,
    size_t *syscall_count
)
{
    size_t total_received = 0;
    size_t calls = 0;

    while (total_received < length) {

        ssize_t bytes_received = recv(
            fd,
            buffer + total_received,
            length - total_received,
            MSG_DONTWAIT
        );

        calls++;

        if (bytes_received > 0) {
            total_received += (size_t)bytes_received;
            continue;
        }

        if (bytes_received == 0) {
            return 1;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // Nothing available yet.
            // Do not sleep — immediately try again.
            continue;
        }

        if (errno == EINTR) {
            continue;
        }

        return -1;
    }

    if (syscall_count != NULL) {
        *syscall_count = calls;
    }

    return 0;
}