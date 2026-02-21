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

    char buf[64];
    sprintf(buf, "Hello from %s!", client_conf->client.name);
    ssize_t msglen = send(sock, buf, strlen(buf), 0);
    if (-1 == msglen) {
        perror("send() failed");
        exit(EXIT_FAILURE);
    }

    char dirpath[PATH_MAX];
    realpath(client_conf->dirs[0].path, dirpath);

    char readbuf[FILE_READ_BUFSIZE];
    char writebuf[BUFSIZE];
    dirwatcher_event_t *dw_event = dirwatcher_event_init();
    while (1) {
        dirwatcher_next_event(dw, dw_event);
        message_t *msg = change_message_create(dw_event);

        time_t now = time(NULL);
        struct tm time;
        gmtime_r(&now, &time);
        char time_buf[64];
        strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

        printf("%s ", time_buf);
        message_dbg_print(msg);
        printf("\n");

        char *bufend = serialise_message(msg, writebuf, client_conf->dirs, client_conf->dirs_count);
        send(sock, writebuf, bufend-writebuf, 0);

        //dbg_print(writebuf, bufend-writebuf);

        message_t *msg2 = malloc(sizeof(message_t));
        deserialise_message(msg2, writebuf, client_conf->dirs, client_conf->dirs_count);
        printf("Deserialised: "); message_dbg_print(msg); printf("\n");

        free(msg2->message_union.change.event);
        free(msg2);

        free(msg);

        if(DWET_CREATED == dw_event->type || DWET_CHANGED == dw_event->type) {
            int fd = open(dw_event->file_realpath, O_RDONLY);
            ssize_t bytes = read(fd, readbuf, FILE_READ_BUFSIZE);
            message_t *msg3 = data_message_create(69420, readbuf, bytes);
            bufend = serialise_message(msg3, writebuf, client_conf->dirs, client_conf->dirs_count);
            send(sock, writebuf, bufend-writebuf, 0);

            free(msg3);
        }
    };
}
