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

    char writebuf[BUFSIZE];
    while (1) {
        dirwatcher_event_t *dw_event = dirwatcher_next_event(dw);

        time_t now = time(NULL);
        struct tm time;
        gmtime_r(&now, &time);
        char time_buf[64];
        strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

        printf("%s ", time_buf);
        dirwatcher_event_dbg_print(dw_event);
        printf("\n");

        char *bufend = serialise_dirwatcher_event(dw_event, writebuf, dirpath);
        send(sock, writebuf, bufend-writebuf, 0);

        dirwatcher_event_free(dw_event);

        dbg_print(writebuf, bufend-writebuf);

        dirwatcher_event_t *dw_event2 = dirwatcher_event_init();
        dw_event2->dirname = malloc(PATH_MAX);
        deserialise_dirwatcher_event(dw_event2, writebuf, dirpath);
        printf("Deserialised: "); dirwatcher_event_dbg_print(dw_event2); printf("\n");
    };
}
