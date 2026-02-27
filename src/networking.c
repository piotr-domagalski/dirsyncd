#include "networking.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <unistd.h>
#include <fcntl.h>

in_port_t parse_port(unsigned int port) {
    if (port >= 1<<16) {
        fprintf(stderr, "ERROR: Invalid port number: %u", port);
        exit(EXIT_FAILURE);
    }

    return (uint16_t)port;
}

struct in_addr parse_addr(char *buf) {
    struct in_addr address;
    memset(&address, 0, sizeof(struct in_addr));

    if (0 == strcmp(buf, "INADDR_ANY")) {
        address.s_addr = INADDR_ANY;
        return address;
    }

    if (0 == inet_aton(buf, &address)) {
        fprintf(stderr, "Invalid address: %s", buf);
        exit(EXIT_FAILURE);
    }
    return address;
}

void set_nonblock(int fd) {
    int flag = fcntl(0, F_GETFL, 0);
    fcntl(fd, F_SETFL, flag | O_NONBLOCK, 0);
}
void set_block(int fd) {
    int flag = fcntl(0, F_GETFL, 0);
    fcntl(fd, F_SETFL, flag & (~O_NONBLOCK), 0);
}
