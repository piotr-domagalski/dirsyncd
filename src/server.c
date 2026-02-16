#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

#include "server.h"
#include "networking.h"
#include "consts.h"

void server_main(conf_server_config_t *server_conf) {
    in_port_t port = parse_port(server_conf->server.port);
    struct in_addr listen_addr = parse_addr(server_conf->server.address);

    struct sockaddr_in listen_sockaddr;
    memset(&listen_sockaddr, 0, sizeof(struct sockaddr_in));
    listen_sockaddr.sin_family = AF_INET;
    listen_sockaddr.sin_port = htons(port);
    listen_sockaddr.sin_addr = listen_addr;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == sock) {
        perror("socket() failed");
        exit(EXIT_FAILURE);
    }

    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int));

    if (-1 == bind(sock, (struct sockaddr*) &listen_sockaddr, sizeof(struct sockaddr_in))) {
        perror("bind() failed");
        goto cleanup;
    }

    if (-1 == listen(sock, 10)) {
        perror("listen() failed");
        goto cleanup;
    }

    char buf[BUFSIZE];
    memset(buf, 0, BUFSIZE);

    for(;;) {
        int conn_sock = accept(sock, NULL, NULL);
        if (-1 == conn_sock) {
            perror("accept() failed");
            goto cleanup;
        }
        ssize_t msglen = recv(conn_sock, buf, BUFSIZE-1, 0);
        buf[msglen]='\0';
        if(0 < msglen) {
            printf("Received: %s\n", buf);
        } else if (0 > msglen) {
            perror("recv() failed");
        }
        close(conn_sock);
    }

cleanup:
    close(sock);
    config_free(RUN_AS_SERVER, server_conf, NULL);
    exit(EXIT_FAILURE);
};
