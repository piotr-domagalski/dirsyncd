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


void debug_loop(dirwatcher_t *dw) {
    char buf[INOTIFY_BUFSIZE]
        __attribute__ ((aligned(__alignof__(struct inotify_event))));

    while(1) {
        int buflen = read(dw->infd, buf, INOTIFY_BUFSIZE);
        if (-1 == buflen) {
            perror("read() failed");
            exit(EXIT_FAILURE);
        }

        for (char *ptr = buf; ptr < buf + buflen;) {
            const struct inotify_event *event = (const struct inotify_event *)ptr;

            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof buf, "%H:%M:%S", &time);
            printf("%s ", time_buf);

            if (event->mask & IN_ATTRIB) {      printf("IN_ATTRIB:      "); }
            if (event->mask & IN_CLOSE_WRITE) { printf("IN_CLOSE_WRITE: "); }
            if (event->mask & IN_CREATE) {      printf("IN_CREATE:      "); }
            if (event->mask & IN_DELETE) {      printf("IN_DELETE:      "); }
            if (event->mask & IN_DELETE_SELF) { printf("IN_DELETE_SELF: "); }
            if (event->mask & IN_MODIFY) {      printf("IN_MODIFY:      "); }
            if (event->mask & IN_MOVED_FROM) {  printf("IN_MOVED_FROM:  "); }
            if (event->mask & IN_MOVED_TO) {    printf("IN_MOVED_TO:    "); }
            printf("\n");

            printf("mask=%x wd=%x cookie=%x", event->mask, event->wd, event->cookie);

            if(0 == event->len) { printf(" no name given\n"); }
            else { printf(" name=%s\n", event->name); }

            unsigned char hash[HASH_SIZE];
            hash_file_contents(dw->wd2path[event->wd], event->name, hash);

            record_t * file_hash_record = hashmap_lookup(dw->file_hashes, event->name);
            if (NULL == file_hash_record) {
                printf("AAAAAAAAAAAAAAAAAAAAA: CREATED FILE %s WITH HASH ", event->name);
                hash_dbg_print(hash);
                printf("\n");
            } else if (0 != memcmp(hash, file_hash_record->value_hash, HASH_SIZE)) {
                printf("AAAAAAAAAAAAAAAAAAAAA: CHANGED FILE %s WITH HASH OLD ", event->name);
                hash_dbg_print(file_hash_record->value_hash);
                printf(" NEW ");
                hash_dbg_print(hash);
                printf("\n");
            } else {
                printf("AAAAAAAAAAAAAAAAAAAAA: FILE %s UNCHANGED\n", event->name);
            }
            hashmap_insert(dw->file_hashes, event->name, hash);
            printf("\n\n\n");

            ptr += sizeof(struct inotify_event) + event->len;
        }
    }
}

void client_main(conf_client_config_t *client_conf) {

    dirwatcher_t *dw = dirwatcher_create(&(client_conf->dirs[0]));
    debug_loop(dw);
    return;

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
