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
    char *wd2dirname[_POSIX_OPEN_MAX];
} dirwatcher_t;

typedef enum {
    DWET_NONE,
    DWET_CHANGED,
    DWET_DELETED,
    DWET_CREATED,
    DWET_ATTRIBS,
    DWET_MOVED
} dirwatcher_event_type_t;

typedef struct {
    dirwatcher_event_type_t type;
    char *dirname;
    char *file_realpath;
    mode_t attribs; //for attrib change only
    /*
    char *new_dirname; //for moves only
    char *new_realpath;
    */
} dirwatcher_event_t;

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf);
void dirwatcher_free(dirwatcher_t *dirwatcher);

//returns -1 when there are no events left, 0 otherwise
int dirwatcher_next_event(dirwatcher_t *dw, dirwatcher_event_t *dw_event);

void dirwatcher_add_dir(dirwatcher_t *dw, conf_watched_dir_t *dir_conf);

dirwatcher_event_t *dirwatcher_event_create(dirwatcher_event_type_t type, char *dirname, char *file_realpath, mode_t attribs);
void dirwatcher_event_dbg_print(dirwatcher_event_t *event);

char *serialise_dirwatcher_event(dirwatcher_event_t *event, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);
//copies the data from buf into message, allocating when necessary - always use message_free(), not free()
//message must be uninitialised to avoid leaks
char *deserialise_dirwatcher_event(dirwatcher_event_t *event, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);

void dirwatcher_event_free(dirwatcher_event_t *event);

#endif //__DIRWATCHER_H__
