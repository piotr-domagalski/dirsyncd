#include <stdio.h>
#include <stdlib.h>

#include "config.h"

#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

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

#define BUFSIZE 512

void server(conf_server_config_t *server_conf) {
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

void client(conf_client_config_t *client_conf) {
    in_port_t port = parse_port(client_conf->server.port);
    struct in_addr server_addr = parse_addr(client_conf->server.address);

    struct sockaddr_in server_sockaddr;
    memset(&server_sockaddr, 0, sizeof(struct sockaddr_in));
    server_sockaddr.sin_family = AF_INET;
    server_sockaddr.sin_port = htons(port);
    server_sockaddr.sin_addr = server_addr;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == sock) {
        perror("socket() failed");
        exit(EXIT_FAILURE);
    }

    if (-1 == connect(sock, (struct sockaddr*) &server_sockaddr, sizeof(struct sockaddr_in))) {
        perror("connect() failed");
        exit(EXIT_FAILURE);
    }

    char buf[64];
    sprintf(buf, "Hello from %s!", client_conf->client.name);
    ssize_t msglen = send(sock, buf, strlen(buf), 0);
    if (-1 == msglen) {
        perror("send() failed");
        exit(EXIT_FAILURE);
    }
};

int main(int argc, char *argv[]) {
    enum RUN_AS run_as = RUN_AS_UNKNOWN;
    conf_server_config_t *server_conf;
    conf_client_config_t *client_conf;

    // parse config file
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <config file>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    run_as = config_parse(argv[1], &server_conf, &client_conf);

    printf("run_as: %u\n", run_as);
    if(RUN_AS_SERVER == run_as) {
        schema_dbg_print_server_config(server_conf, 0);
        server(server_conf);
    } else if (RUN_AS_CLIENT == run_as) {
        schema_dbg_print_client_config(client_conf, 0);
        client(client_conf);
    } else {
        fprintf(stderr, "ERROR: run_as shouldn't be uninitialised at this point");
        exit(EXIT_FAILURE);
    }
    // initialise file hashmaps
    // if server:
    // - listen on provided ip
    // - initialise global state
    // - fork threads: tui, network-ctrl, network-data
    // - on connection:
    //   - fork
    // if client:
    // - connect to server
    // - fork threads: tui, network-ctrl, network-data
    // - for each dir:
    //   - fork watcher
    //   - initialise file hashmap
    // - connect
}
