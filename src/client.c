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

#include <fcntl.h>
#include <sys/fanotify.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h> // MAX_PATH
#include <time.h>

void watch_dirs_recursively(int dirfd, int fanfd) {
    DIR *dir = fdopendir(dirfd);
    if(NULL == dir) {
        perror("fdopendir() failed");
        exit(EXIT_FAILURE);
    } else {
        printf("fdopendir(%d) success\n", dirfd);
    }

    errno = 0;
    struct dirent *dir_ent;
    while(NULL != (dir_ent = readdir(dir))) {
        if (0 == strcmp(dir_ent->d_name, "..")) { continue; }
        if (0 == strcmp(dir_ent->d_name, ".")) { continue; }
        if (DT_DIR == dir_ent->d_type) {
            //recurse
            int childfd = openat(dirfd, dir_ent->d_name, O_DIRECTORY);
            if(-1 == childfd) {
                perror("openat() failed");
                exit(EXIT_FAILURE);
            } else {
                printf("openat(%d, %s) success\n", dirfd, dir_ent->d_name);
            }
            watch_dirs_recursively(childfd, fanfd);
            close(childfd);
        }
    }

    if(0 != errno) {
        perror("readdir() failed");
        exit(EXIT_FAILURE);
    }

    int watch_mask = FAN_ATTRIB | FAN_CLOSE_WRITE | FAN_CREATE |
                     FAN_DELETE | FAN_DELETE_SELF | FAN_MODIFY |
                     FAN_MOVED_TO | FAN_MOVED_FROM;
    int fanflags = FAN_MARK_ADD | FAN_MARK_DONT_FOLLOW | FAN_MARK_ONLYDIR;
    int wd = fanotify_mark(fanfd, fanflags, watch_mask, dirfd, NULL);
    if (-1 == wd) {
        perror("fanotify_mark() failed");
        exit(EXIT_FAILURE);
    }
}

void debug_loop(int fanfd) {
    char buf[INOTIFY_BUFSIZE]
        __attribute__ ((aligned(__alignof__(struct fanotify_event_metadata))));

    while(1) {
        int buflen = read(fanfd, buf, INOTIFY_BUFSIZE);
        if (-1 == buflen) {
            perror("read() failed");
            exit(EXIT_FAILURE);
        }

        for (char *ptr = buf; ptr < buf + buflen;) {
            const struct fanotify_event_metadata *event = (const struct fanotify_event_metadata *)ptr;

            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof buf, "%H:%M:%S", &time);
            printf("%s ", time_buf);

            if (event->mask & FAN_ATTRIB) {      printf("FAN_ATTRIB:      "); }
            if (event->mask & FAN_CLOSE_WRITE) { printf("FAN_CLOSE_WRITE: "); }
            if (event->mask & FAN_CREATE) {      printf("FAN_CREATE:      "); }
            if (event->mask & FAN_DELETE) {      printf("FAN_DELETE:      "); }
            if (event->mask & FAN_DELETE_SELF) { printf("FAN_DELETE_SELF: "); }
            if (event->mask & FAN_MODIFY) {      printf("FAN_MODIFY:      "); }
            if (event->mask & FAN_MOVED_FROM) {  printf("FAN_MOVED_FROM:  "); }
            if (event->mask & FAN_MOVED_TO) {    printf("FAN_MOVED_TO:    "); }
            printf("\n");

            /*
            printf("mask=%x wd=%x cookie=%x", event->mask, event->wd, event->cookie);

            if(0 == event->len) { printf(" no name given\n"); }
            else { printf(" name=%s\n", event->name); }
            */

            /*
            unsigned char hash[HASH_SIZE];
            hash_file_contents(dir_path, event->name, hash);

            record_t * file_hash_record = hashmap_lookup(file_hashes, event->name);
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
            hashmap_insert(file_hashes, event->name, hash);

            printf("\n\n\n");
            */
            ptr += event->event_len;
            printf("incrementing ptr by %d\n", event->event_len);
        }
    }
}

void client_main(conf_client_config_t *client_conf) {

    //hashmap_t *file_hashes = hashmap_create(2);

    int fanfd = fanotify_init(FAN_CLASS_NOTIF | FAN_REPORT_FID, 0);
    if (-1 == fanfd) {
        perror("fanotify_init() failed");
        exit(EXIT_FAILURE);
    }

    conf_watched_dir_t *dir_conf = &(client_conf->dirs[0]);

    int dirfd = open(dir_conf->path, O_DIRECTORY | O_RDONLY);
    if (-1 == dirfd) {
        perror("open() failed");
        exit(EXIT_FAILURE);
    } else {
        char buf[PATH_MAX+1];
        realpath(dir_conf->path, buf);
        printf("opened dir \"%s\" successfully\n", buf);
    }

    watch_dirs_recursively(dirfd, fanfd);

    debug_loop(fanfd);

    //dirwatcher_init(client_conf->dirs[0]);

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
