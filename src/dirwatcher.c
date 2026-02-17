#include "dirwatcher.h"
#include "hashmap.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h>
#include <time.h>
#include <openssl/sha.h>
#include <errno.h>

void _hash_file_contents(const char *dir, const char *path, unsigned char hash_dest[HASH_SIZE]);
void _dirwatcher_add_dir_recurse(dirwatcher_t* dw, int dirfd);

void _dirwatcher_dbg_print_inotify_event(const struct inotify_event *event);

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf) {
    dirwatcher_t *new_dw = malloc(sizeof(dirwatcher_t));

    new_dw->file_hashes = hashmap_create(2);

    memset(new_dw->event_buf, 0, sizeof(new_dw->event_buf));
    new_dw->event_ptr = NULL;
    new_dw->event_buf_size = 0;

    memset(new_dw->wd2path, 0, sizeof(new_dw->wd2path));

    new_dw->infd = inotify_init();
    if (-1 == new_dw->infd) {
        perror("inotify_init() failed");
        exit(EXIT_FAILURE);
    }

    dirwatcher_add_dir(new_dw, dir_conf);

    return new_dw;
}

void dirwatcher_free(dirwatcher_t *dw) {
    return;
}

void dirwatcher_add_dir(dirwatcher_t *dw, conf_watched_dir_t *dir_conf) {
    int dirfd = open(dir_conf->path, O_DIRECTORY | O_RDONLY);
    if (-1 == dirfd) {
        perror("open() failed");
        exit(EXIT_FAILURE);
    } else {
        char buf[PATH_MAX+1];
        realpath(dir_conf->path, buf);
        printf("opened dir \"%s\" successfully\n", buf);
    }

    _dirwatcher_add_dir_recurse(dw, dirfd);

    close(dirfd);
}

dirwatcher_change_t *dirwatcher_next_event(dirwatcher_t *dw) {
    if (NULL == dw->event_ptr ||
        0 == dw->event_buf_size ||
        dw->event_buf_size == dw->event_ptr - dw->event_buf) {
        //ran out of events, read from the inotify instance
        dw->event_buf_size = read(dw->infd, dw->event_buf, sizeof(dw->event_buf));
        if (-1 == dw->event_buf_size) {
            perror("read() failed");
            exit(EXIT_FAILURE);
        } else {
            dw->event_ptr = dw->event_buf;
        }
    }

    const struct inotify_event *event = (const struct inotify_event *)dw->event_ptr;

    _dirwatcher_dbg_print_inotify_event(event);

    unsigned char hash[HASH_SIZE];
    _hash_file_contents(dw->wd2path[event->wd], event->name, hash);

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
    printf("\n");

    dw->event_ptr += sizeof(struct inotify_event) + event->len;

    return NULL;
}

void _hash_file_contents(const char *dir, const char *path, unsigned char hash_dest[HASH_SIZE]) {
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

void _dirwatcher_add_dir_recurse(dirwatcher_t* dw, int dirfd) {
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
            _dirwatcher_add_dir_recurse(dw, childfd);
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
    int wd = inotify_add_watch(dw->infd, path, watch_mask);
    dw->wd2path[wd] = path;
    if (-1 == wd) {
        perror("inotify_add_watch() failed");
        exit(EXIT_FAILURE);
    } else {
        printf("inotify_add_watch() successful on \"%s\"\n", path);
    }
}

void _dirwatcher_dbg_print_inotify_event(const struct inotify_event *event) {
    time_t now = time(NULL);
    struct tm time;
    gmtime_r(&now, &time);
    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);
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
}
