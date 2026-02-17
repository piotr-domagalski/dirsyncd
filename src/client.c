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
#include <sys/inotify.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h> // MAX_PATH
#include <time.h>
#include <openssl/sha.h>

void hash_file_contents(const char *dir, const char *path, unsigned char hash_dest[HASH_SIZE]) {
    //TODO: switch to EVP_Digest* Functions
    char full_path[PATH_MAX];
    sprintf(full_path, "%s/%s", dir, path);
    printf("path: %s\n", full_path);

    int fd = open(full_path, O_RDONLY);
    char contents[FILE_READ_BUFSIZE];
    ssize_t buflen = read(fd, contents, FILE_READ_BUFSIZE-1);
    contents[buflen] = '\0';
    printf("contents:\n%s\n", contents);

    SHA256(contents, buflen, hash_dest);
    printf("hash: "); hash_dbg_print(hash_dest); printf("\n");
}

char *wd2path[_POSIX_OPEN_MAX];

void watch_dirs_recursively(int dirfd, int infd) {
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
            watch_dirs_recursively(childfd, infd);
            close(childfd);
        }
    }

    if(0 != errno) {
        perror("readdir() failed");
        exit(EXIT_FAILURE);
    }

    char fd_path[PATH_MAX];
    sprintf(fd_path, "/proc/self/fd/%d", dirfd);
    char *path = malloc(PATH_MAX);
    readlink(fd_path, path, PATH_MAX);
    int watch_mask = IN_ATTRIB | IN_CLOSE_WRITE | IN_CREATE |
                     IN_DELETE | IN_DELETE_SELF | IN_MODIFY |
                     IN_MOVED_TO | IN_MOVED_FROM;
    int wd = inotify_add_watch(infd, path, watch_mask);
    wd2path[wd] = path;
    if (-1 == wd) {
        perror("inotify_add_watch() failed");
        exit(EXIT_FAILURE);
    } else {
        printf("inotify_add_watch() successful on \"%s\"\n", path);
    }
}

void debug_loop(int infd, hashmap_t *file_hashes) {
    char buf[INOTIFY_BUFSIZE]
        __attribute__ ((aligned(__alignof__(struct inotify_event))));

    while(1) {
        int buflen = read(infd, buf, INOTIFY_BUFSIZE);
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
            hash_file_contents(wd2path[event->wd], event->name, hash);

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

            ptr += sizeof(struct inotify_event) + event->len;
        }
    }
}

void client_main(conf_client_config_t *client_conf) {

    hashmap_t *file_hashes = hashmap_create(2);

    int infd = inotify_init();
    if (-1 == infd) {
        perror("inotify_init() failed");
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

    watch_dirs_recursively(dirfd, infd);

    debug_loop(infd, file_hashes);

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
