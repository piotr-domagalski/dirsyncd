#ifndef __DIRWATCHER_H__
#define __DIRWATCHER_H__

#include "hashmap.h"
#include "consts.h"
#include "config.h"

#include <limits.h>
#include <sys/inotify.h>
#include <unistd.h>

typedef struct {
    hashmap_t *file_hashes;
    int infd;
    char event_buf[INOTIFY_BUFSIZE]
        __attribute__ ((aligned(__alignof__(struct inotify_event))));
    char *event_ptr;
    ssize_t event_buf_size;
    char *wd2path[_POSIX_OPEN_MAX];
} dirwatcher_t;

typedef struct {
    int temp;
} dirwatcher_change_t;

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf);
void dirwatcher_free(dirwatcher_t *dirwatcher);

dirwatcher_change_t *dirwatcher_next_event(dirwatcher_t *dw);

void dirwatcher_add_dir(dirwatcher_t *dw, conf_watched_dir_t *dir_conf);

#endif //__DIRWATCHER_H__
