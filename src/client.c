#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#include "client.h"
#include "networking.h"
//#include "lib.h"
#include "consts.h"

#include "hashmap.h"
#include "dirwatcher.h"
#include "proto.h"

#include <fcntl.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h> // MAX_PATH
#include <time.h>
#include <openssl/sha.h>

void dbg_print(char *buf, size_t len) {
    for(int i = 0; i < len; ++i) {
        printf("%hhx (%c)   ", buf[i], buf[i]);
    }
    printf("\n");
}

void client_main(conf_client_config_t *client_conf) {

    dirwatcher_t *dw = dirwatcher_create(&(client_conf->dirs[0]));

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

    proto_socket_t *protosock = proto_socket_create(sock);
    message_t *hello = hello_message_create(client_conf->client.name);
    ssize_t msglen = proto_socket_write_message(protosock, hello, client_conf->dirs, client_conf->dirs_count);
    if (-1 == msglen) {
        perror("proto_socket_write_message() failed");
        exit(EXIT_FAILURE);
    }

    char readbuf[FILE_READ_BUFSIZE];
    dirwatcher_event_t dw_event;
    while (1) {
        while (0 == dirwatcher_next_event(dw, &dw_event)) {
            message_t *change_msg = change_message_create(&dw_event);

            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

            printf("%s ", time_buf);
            message_dbg_print(change_msg);
            printf("\n");

            ssize_t sent_len = proto_socket_write_message(protosock,
                                                          change_msg,
                                                          client_conf->dirs,
                                                          client_conf->dirs_count);
            free(change_msg);

            if(DWET_CREATED == dw_event.type || DWET_CHANGED == dw_event.type) {
                int fd = open(dw_event.file_realpath, O_RDONLY);
                ssize_t bytes = read(fd, readbuf, FILE_READ_BUFSIZE);
                message_t *data_msg = data_message_create(69420, readbuf, bytes);
                ssize_t sent_len = proto_socket_write_message(protosock,
                                                              data_msg,
                                                              client_conf->dirs,
                                                              client_conf->dirs_count);

                printf("%s ", time_buf);
                message_dbg_print(data_msg);
                printf("\n");
                free(data_msg);
                close(fd);
            }
        }
        //dbg_print(writebuf, bufend-writebuf);
        //printf("."); fflush(stdout); sleep(1);
    };
}
