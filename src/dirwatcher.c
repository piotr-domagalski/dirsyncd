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

#include "serialisation.h"
#include "consts.h"
#include "networking.h"

void _hash_file_contents(const char *filepath, unsigned char hash_dest[HASH_SIZE]);
void _sprint_filepath(const char *dir, const char *name, char *filepath);

void _dirwatcher_add_dir_recurse(dirwatcher_t* dw, int dirfd, char *dirname);
void _dirwatcher_dbg_print_inotify_event(const struct inotify_event *event);

int _dirwatcher_next_event(dirwatcher_t *dw, dirwatcher_event_t *dw_event);

dirwatcher_t *dirwatcher_create(conf_watched_dir_t *dir_conf) {
    dirwatcher_t *new_dw = malloc(sizeof(dirwatcher_t));

    new_dw->file_hashes = hashmap_create(HASHMAP_SIZE_EXP_DEFAULT);

    memset(new_dw->event_buf, 0, sizeof(new_dw->event_buf));
    new_dw->event_ptr = NULL;
    new_dw->event_buf_size = 0;

    memset(new_dw->wd2path, 0, sizeof(new_dw->wd2path));
    memset(new_dw->wd2dirname, 0, sizeof(new_dw->wd2dirname));

    new_dw->infd = inotify_init();
    if (-1 == new_dw->infd) {
        perror("inotify_init() failed");
        exit(EXIT_FAILURE);
    }

    set_nonblock(new_dw->infd);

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

    _dirwatcher_add_dir_recurse(dw, dirfd, dir_conf->name);

    close(dirfd);
}

int dirwatcher_next_event(dirwatcher_t *dw, dirwatcher_event_t *dw_event) {
    dw_event->type = DWET_NONE;

    int ret = 0;
    while (DWET_NONE == dw_event->type && 0 == ret) {
        ret = _dirwatcher_next_event(dw, dw_event);
    }

    return ret;
}

int _dirwatcher_next_event(dirwatcher_t *dw, dirwatcher_event_t *dw_event) {
    if (NULL == dw->event_ptr ||
        0 == dw->event_buf_size ||
        -1 == dw->event_buf_size ||
        dw->event_buf_size == dw->event_ptr - dw->event_buf) {
        //ran out of events, read from the inotify instance
        errno=0;
        dw->event_buf_size = read(dw->infd, dw->event_buf, sizeof(dw->event_buf));
        if (-1 == dw->event_buf_size && EAGAIN == errno) {
            return -1;
        } else if (-1 == dw->event_buf_size) {
            perror("read() failed");
            exit(EXIT_FAILURE);
        } else {
            dw->event_ptr = dw->event_buf;
        }
    }

    const struct inotify_event *event = (const struct inotify_event *)dw->event_ptr;
    dw->event_ptr += sizeof(struct inotify_event) + event->len;

    //_dirwatcher_dbg_print_inotify_event(event);

    /*
    record_t * file_hash_record = hashmap_lookup(dw->file_hashes, filepath);
    if (NULL == file_hash_record) {
        printf("AAAAAAAAAAAAAAAAAAAAA: CREATED FILE %s WITH HASH ", filepath);
        hash_dbg_print(hash);
        printf("\n");
    } else if (0 != memcmp(hash, file_hash_record->value_hash, HASH_SIZE)) {
        printf("AAAAAAAAAAAAAAAAAAAAA: CHANGED FILE %s WITH HASH OLD ", filepath);
        hash_dbg_print(file_hash_record->value_hash);
        printf(" NEW ");
        hash_dbg_print(hash);
        printf("\n");
    } else {
        printf("AAAAAAAAAAAAAAAAAAAAA: FILE %s UNCHANGED\n", filepath);
    }
    printf("\n");
    */

    if (event->mask & IN_ATTRIB) {
        //TODO: check for changes
        //dw_event->type = DWET_ATTRIBS;
    }
    else if (event->mask & IN_CLOSE_WRITE || event->mask & IN_MODIFY ||
             event->mask & IN_CREATE || event->mask & IN_MOVED_TO) {
        char filepath[PATH_MAX];
        _sprint_filepath(dw->wd2path[event->wd], event->name, filepath);
        unsigned char hash[HASH_SIZE];
        _hash_file_contents(filepath, hash);

        record_t * file_hash_record = hashmap_lookup(dw->file_hashes, filepath);
        //printf("possible change of file %s:\n", filepath);
        if (NULL == file_hash_record) {
            //printf("no record - created\n");
            dw_event->type = DWET_CREATED;
        } else if (0 != memcmp(hash, file_hash_record->value_hash, HASH_SIZE)) {
            //printf("record: "); record_dbg_print(file_hash_record); printf("\n");
            dw_event->type = DWET_CHANGED;
        } else {
            //printf("record: "); record_dbg_print(file_hash_record); printf("\n");
            //printf("no change\n");
            dw_event->type = DWET_NONE;
        }

        hashmap_insert(dw->file_hashes, filepath, hash);
    } else if (event->mask & IN_DELETE || event->mask & IN_MOVED_FROM) {
        dw_event->type = DWET_DELETED;
        char filepath[PATH_MAX];
        _sprint_filepath(dw->wd2path[event->wd], event->name, filepath);
        hashmap_delete(dw->file_hashes, filepath);
    } else if (event->mask & IN_DELETE_SELF) { printf("IN_DELETE_SELF: "); }
    //TODO: fix move handling (currently handled as separate create and delete events)
    //else if (event->mask & IN_MOVED_FROM) {  printf("IN_MOVED_FROM:  "); }
    //else if (event->mask & IN_MOVED_TO) {    printf("IN_MOVED_TO:    "); }

    if(DWET_NONE != dw_event->type) {
        char *filepath = malloc(PATH_MAX);
        _sprint_filepath(dw->wd2path[event->wd], event->name, filepath);
        dw_event->dirname = dw->wd2dirname[event->wd];
        dw_event->file_realpath = filepath;
    }

    return 0;
}

void _sprint_filepath(const char *dir, const char *name, char *filepath) {
    sprintf(filepath, "%s/%s", dir, name);
}

void _hash_file_contents(const char *filepath, unsigned char hash_dest[HASH_SIZE]) {
    //TODO: switch to EVP_Digest* Functions
    //printf("path: %s\n", filepath);

    int fd = open(filepath, O_RDONLY);
    char contents[FILE_READ_BUFSIZE];
    ssize_t buflen = read(fd, contents, FILE_READ_BUFSIZE-1);
    contents[buflen] = '\0';
    //printf("contents:\n%s\n", contents);

    SHA256((const unsigned char *)contents, buflen, hash_dest);
    //printf("hash: "); hash_dbg_print(hash_dest); printf("\n");
}

void _dirwatcher_add_dir_recurse(dirwatcher_t* dw, int dirfd, char *dirname) {
    DIR *dir = fdopendir(dirfd);
    if(NULL == dir) {
        perror("fdopendir() failed");
        exit(EXIT_FAILURE);
    } else {
        printf("fdopendir(%d) success\n", dirfd);
    }

    char fd_path[PATH_MAX];
    sprintf(fd_path, "/proc/self/fd/%d", dirfd);
    char *dirpath = malloc(PATH_MAX);
    readlink(fd_path, dirpath, PATH_MAX);

    errno = 0;
    struct dirent *dir_ent;
    while(NULL != (dir_ent = readdir(dir))) {
        if (0 == strcmp(dir_ent->d_name, "..")) { continue; }
        if (0 == strcmp(dir_ent->d_name, ".")) { continue; }
        if (DT_DIR == dir_ent->d_type) {
            int childfd = openat(dirfd, dir_ent->d_name, O_DIRECTORY);
            if(-1 == childfd) {
                perror("openat() failed");
                exit(EXIT_FAILURE);
            } else {
                printf("openat(%d, %s) success\n", dirfd, dir_ent->d_name);
            }
            _dirwatcher_add_dir_recurse(dw, childfd, dirname);
            close(childfd);
        } else if (DT_REG == dir_ent->d_type) {
            char filepath[PATH_MAX];
            _sprint_filepath(dirpath, dir_ent->d_name, filepath);
            unsigned char hash[HASH_SIZE];
            _hash_file_contents(filepath, hash);
            hashmap_insert(dw->file_hashes, filepath, hash);
            printf("added hashmap record for %s\n", filepath);
        }
    }

    if(0 != errno) {
        perror("readdir() failed");
        exit(EXIT_FAILURE);
    }

    int watch_mask = IN_ATTRIB | IN_CLOSE_WRITE | IN_CREATE |
                     IN_DELETE | IN_DELETE_SELF | IN_MODIFY |
                     IN_MOVED_TO | IN_MOVED_FROM;
    int wd = inotify_add_watch(dw->infd, dirpath, watch_mask);
    dw->wd2path[wd] = dirpath;
    dw->wd2dirname[wd] = dirname;
    if (-1 == wd) {
        perror("inotify_add_watch() failed");
        exit(EXIT_FAILURE);
    } else {
        printf("inotify_add_watch() successful on \"%s\"\n", dirpath);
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

dirwatcher_event_t *dirwatcher_event_create(dirwatcher_event_type_t type, char *dirname, char *file_realpath) {
    dirwatcher_event_t *dw_event = malloc(sizeof(dirwatcher_event_t));
    dw_event->type = type;
    dw_event->dirname = dirname;
    dw_event->file_realpath = file_realpath;
    return dw_event;
}

void dirwatcher_event_dbg_print(dirwatcher_event_t *event) {
    char *enumstr;
    switch (event->type) {
        case DWET_NONE: printf("dirwatcher_event_t { no event }"); return;
        case DWET_CHANGED: enumstr = "changed"; break;
        case DWET_DELETED: enumstr = "deleted"; break;
        case DWET_CREATED: enumstr = "created"; break;
        case DWET_ATTRIBS: enumstr = "attributes changed"; break;
        case DWET_MOVED: enumstr = "moved"; break;
    }
    printf("dirwatcher_event_t { file %s (dir %s): %s }", enumstr, event->dirname, event->file_realpath);
}

char *serialise_dirwatcher_event(dirwatcher_event_t *event, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    buf = serialise_u8(event->type, buf);
    buf = serialise_string(event->dirname, buf);
    char dirpath[PATH_MAX];
    realpath(find_dirconf_by_name(event->dirname, dirs, dirs_len)->path, dirpath);
    char *relpath = event->file_realpath+strlen(dirpath)+1;
    buf = serialise_string(relpath, buf);
    return buf;
}

char *deserialise_dirwatcher_event(dirwatcher_event_t *event, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    event->dirname = malloc(PATH_MAX);
    event->file_realpath = malloc(PATH_MAX);
    buf = deserialise_u8((int *) &event->type, buf);
    buf = deserialise_string(event->dirname, buf);
    char dirpath[PATH_MAX];
    realpath(find_dirconf_by_name(event->dirname, dirs, dirs_len)->path, dirpath);
    char *dirend = stpcpy(event->file_realpath, dirpath);
    *dirend = '/'; ++dirend;
    buf = deserialise_string(dirend, buf);
    return buf;
}

void dirwatcher_event_free(dirwatcher_event_t *event) {
    free(event->dirname);
    free(event->file_realpath);
    free(event);
}
