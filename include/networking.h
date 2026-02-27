#ifndef __NETWORKING_H__
#define __NETWORKING_H__ 1

#include <sys/socket.h>
#include <arpa/inet.h>

in_port_t parse_port(unsigned int port);
struct in_addr parse_addr(char *buf);

void set_nonblock(int fd);
void set_block(int fd);

#endif // __NETWORKING_H__
