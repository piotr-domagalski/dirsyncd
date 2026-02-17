#ifndef __DIRWATCHER_H__
#define __DIRWATCHER_H__

#include "hashmap.h"
#include "consts.h"
#include "config.h"

#include <limits.h>

typedef struct {
    hashmap_t *file_hashes;
    int infd;
    char inotify_event_buf[INOTIFY_BUFSIZE];
    char *wd2path[_POSIX_OPEN_MAX];
} dirwatcher_t;

typedef struct {
    int temp;
} dirwatcher_change_t;

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf);
void dirwatcher_free(dirwatcher_t *dirwatcher);

dirwatcher_change_t *dirwatcher_next_event(dirwatcher_t *dw);

void hash_file_contents(const char *dir, const char *path, unsigned char hash_dest[HASH_SIZE]);
void dirwatcher_add_dirs_recursively(dirwatcher_t* dw, int dirfd);

#endif //__DIRWATCHER_H__
