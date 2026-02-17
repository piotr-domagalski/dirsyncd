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

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf) {
    dirwatcher_t *new_dw = malloc(sizeof(dirwatcher_t));

    new_dw->file_hashes = hashmap_create(2);
    memset(new_dw->wd2path, 0, sizeof(new_dw->wd2path));

    new_dw->infd = inotify_init();
    if (-1 == new_dw->infd) {
        perror("inotify_init() failed");
        exit(EXIT_FAILURE);
    }

    int dirfd = open(dir_conf->path, O_DIRECTORY | O_RDONLY);
    if (-1 == dirfd) {
        perror("open() failed");
        exit(EXIT_FAILURE);
    } else {
        char buf[PATH_MAX+1];
        realpath(dir_conf->path, buf);
        printf("opened dir \"%s\" successfully\n", buf);
    }

    dirwatcher_add_dirs_recursively(new_dw, dirfd);

    close(dirfd);

    return new_dw;
}

void dirwatcher_free(dirwatcher_t *dirwatcher) {
    return;
}

dirwatcher_change_t *dirwatcher_next_event(dirwatcher_t *dw) {
    return NULL;
}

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

void dirwatcher_add_dirs_recursively(dirwatcher_t* dw, int dirfd) {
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
            dirwatcher_add_dirs_recursively(dw, childfd);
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
