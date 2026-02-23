#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>

#include "server.h"
#include "networking.h"
#include "consts.h"
#include "dirwatcher.h"
#include "proto.h"

typedef struct {
    int sock;
    conf_server_config_t *conf;
} rploop_args_t;

void *receive_print_loop(void *arg) {
    rploop_args_t *args = (rploop_args_t *)arg;

    int sock = args->sock;
    conf_server_config_t *conf = args->conf;

    proto_socket_t *protosock = proto_socket_create(sock);

    message_t *hello_msg = malloc(sizeof(message_t));
    ssize_t msglen = proto_socket_read_message(protosock, hello_msg, conf->dirs, conf->dirs_count);
    if(0 < msglen) {
        printf("Received: ");
        message_dbg_print(hello_msg);
        printf("\n");
    } else if (0 > msglen) {
        perror("proto_socket_read_message() failed");
    }
    message_free(hello_msg);

    while(1) {
        message_t *msg = malloc(sizeof(message_t));
        ssize_t read_return = proto_socket_read_message(protosock, msg, conf->dirs, conf->dirs_count);
        if(0 < read_return) {
            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

            printf("%s ", time_buf);
            message_dbg_print(msg);
            printf("\n");

            //printf("msg_len=%d recv_return=%ld\n", msg->length, read_return);

            message_free(msg);
        } else if (0 == read_return) {
            fprintf(stdout, "Client disconnected\n");
            break;
        } else if (0 > read_return && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            //printf(".");
            //fflush(stdout);
            //sleep(1);
        } else {
            perror("proto_socket_read_message() failed");
            break;
        }
    }
    close(sock);
    pthread_exit(NULL);
}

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

    int conn_sock = accept(sock, NULL, NULL);
    if (-1 == conn_sock) {
        perror("accept() failed");
        goto cleanup;
    }

    rploop_args_t args;
    args.sock = conn_sock;
    args.conf = server_conf;
    pthread_t receive_print_loop_handle;
    if (0 != pthread_create(&receive_print_loop_handle, NULL, receive_print_loop, &args)) {
        perror("pthread_create() failed");
        exit(1);
    }

    pthread_join(receive_print_loop_handle, NULL);

cleanup:
    close(sock);
    config_free(RUN_AS_SERVER, server_conf, NULL);
    exit(EXIT_FAILURE);
};
