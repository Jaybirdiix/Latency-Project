#ifndef SOCKET_IO_H
#define SOCKET_IO_H

#include <stddef.h>

int send_all(
    int fd,
    const char *buffer,
    size_t length,
    size_t *syscall_count
);

int receive_all(
    int fd,
    char *buffer,
    size_t length,
    size_t *syscall_count
);

int receive_all_busy(
    int fd,
    char *buffer,
    size_t length,
    size_t *syscall_count
);

#endif