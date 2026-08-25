#ifndef TRANSPORT_H
#define TRANSPORT_H

#define TRANSPORT_TCP  1
#define TRANSPORT_UNIX 2
#define TRANSPORT_UDP  3

#ifndef TRANSPORT
#define TRANSPORT TRANSPORT_TCP
#endif

#ifndef MESSAGE_SIZE
#define MESSAGE_SIZE 8
#endif

#endif
// #define MESSAGE_SIZE 64
// #define MESSAGE_SIZE 256
// #define MESSAGE_SIZE 1024
// #define MESSAGE_SIZE 4096
// #define MESSAGE_SIZE 16384
// #define MESSAGE_SIZE 65536

