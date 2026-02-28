#include "hashmap.h"
#include <stdio.h>
#include <openssl/sha.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include "consts.h"
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

file_info_t *file_info_create(char *dirname, char *abspath) {
    file_info_t *fi = malloc(sizeof(file_info_t));

    fi->dirname = malloc(strlen(dirname)+1);
    strcpy(fi->dirname, dirname);

    fi->abspath = malloc(strlen(abspath)+1);
    strcpy(fi->abspath, abspath);

    fi->relpath = 0;

    hash_file_contents(abspath, fi->content_hash);

    struct stat st;
    errno = 0;
    int stat_ret = stat(abspath, &st);
    if (-1 == stat_ret && ENOENT == errno) {
        fi->attribs = 0;
    } else if (-1 == stat_ret) {
        perror("file_info_create: stat() failed");
        exit(EXIT_FAILURE);
    } else {
        fi->attribs = st.st_mode;
    }
    return fi;
}

void file_info_free(file_info_t *fi) {
    if (NULL != fi) {
        free(fi->dirname);
        free(fi->abspath);
        free(fi);
    }
}

int file_info_hash_cmp(file_info_t *fi1, file_info_t *fi2) {
    return memcmp(fi1->content_hash, fi2->content_hash, HASH_SIZE);
}

record_t *_hashmap_lookup_backend(record_t *records, unsigned int size_exp, const char *key);
record_t *_hashmap_lookup_backend_hash(record_t *records, unsigned int size_exp, const unsigned char key[HASH_SIZE]);

record_t *_hashmap_next(record_t *records, unsigned int size_exp, record_t *record);
record_t *_hashmap_prev(record_t *records, unsigned int size_exp, record_t *record);


hashmap_t *hashmap_create(size_t size_exp) {
    size_t size = 1 << size_exp;
    size_t records_size = size * sizeof(record_t);
    record_t *records = malloc(records_size);
    memset(records, 0, records_size);
    hashmap_t *map = malloc(sizeof(hashmap_t));
    map->count = 0;
    map->size_exp = size_exp;
    map->records=records;
    return map;
}

void hashmap_free(hashmap_t *map) {
    free(map->records);
    free(map);
}

void hashmap_resize(hashmap_t *map, size_t new_size_exp) {
    //gotta recalculate the placements
    size_t new_size = 1 << new_size_exp;
    size_t new_records_size = new_size * sizeof(record_t);
    record_t *new_records = malloc(new_records_size);
    for (record_t *record = map->records;
         record-map->records < 1 << map->size_exp;
         ++record) {
        record_t *new_record = _hashmap_lookup_backend_hash(new_records, new_size_exp, record->key_hash);
        memcpy(new_record, record, sizeof(record_t));
    }
    free(map->records);
    map->records = new_records;
    map->size_exp = new_size_exp;
}

record_t *hashmap_insert(hashmap_t *map, const char *key, file_info_t *file_info, unsigned char dirty) {
    //if(map->count > (1 << (map->size_exp-3))) {
    //    hashmap_resize(map, map->size_exp+1);
    //}
    record_t *record = _hashmap_lookup_backend(map->records, map->size_exp, key);
    if(record == NULL) {
        hashmap_resize(map, map->size_exp+1);
        record = _hashmap_lookup_backend(map->records, map->size_exp, key);
        if (record == NULL) {
            fprintf(stderr, "Error: failed to allocate more space for a hashmap (this should never happen)\n");
            exit(EXIT_FAILURE);
        }
    }
    unsigned char key_hash[HASH_SIZE];
    SHA256((const unsigned char *)key, strlen(key), key_hash);
    memcpy(record->key_hash, key_hash, HASH_SIZE);
    file_info_free(record->file_info);
    record->file_info = file_info;
    record->dirty = dirty;
    ++map->count;
    return record;
}

record_t *hashmap_lookup(hashmap_t *map, const char *key) {
    record_t *record = _hashmap_lookup_backend(map->records, map->size_exp, key);
    if (record == NULL) { return NULL; }
    else { return record_is_empty(record) ? NULL : record; }
}

int hashmap_delete(hashmap_t *map, const char *key) {
    record_t *record = _hashmap_lookup_backend(map->records, map->size_exp, key);
    if(record != NULL && !record_is_empty(record)) {
        file_info_free(record->file_info);
        memset(record, 0, sizeof(record_t));
        --map->count;
        record = _hashmap_next(map->records, map->size_exp, record);
        for(; !record_is_empty(record); record = _hashmap_next(map->records, map->size_exp, record)) {
            record_t *newpos = _hashmap_lookup_backend_hash(map->records, map->size_exp, record->key_hash);
            if(newpos != record) {
                if(record_is_empty(newpos)) {
                    memcpy(newpos, record, sizeof(record_t));
                } else {
                    fprintf(stderr, "Error: hashmap_delete() attempted to override another record while recalculating positions");
                    exit(EXIT_FAILURE);
                }
            }
        }
        return 1;
    }
    return 0;
}

record_t *_hashmap_lookup_backend(record_t *records, unsigned int size_exp, const char *key) {
    unsigned char key_hash[HASH_SIZE];
    SHA256((const unsigned char *)key, strlen(key), key_hash);
    return _hashmap_lookup_backend_hash(records, size_exp, key_hash);
}

record_t *_hashmap_lookup_backend_hash(record_t *records, unsigned int size_exp, const unsigned char key_hash[HASH_SIZE]) {
    // copy lower bytes of key_hash to position
    size_t position = 0;
    for (int i = 0; i*8 < size_exp && i < sizeof(size_t); i++) {
        position += (size_t)(key_hash[HASH_SIZE-1-i]) << (8*i);
    }
    // discarding the ones that won't affect the final position
    position &= ((1 << (size_exp)) - 1);

    record_t *record = records + position;
    record_t *last = _hashmap_prev(records, size_exp, record);
    while(!record_is_empty(record) && 
          0 != memcmp(record->key_hash, key_hash, HASH_SIZE)) {
        record = _hashmap_next(records, size_exp, record);
        if(record == last) {
            if (!record_is_empty(record)) { return NULL; }
            else { break; }
        }
    }

    return record;
}

record_t *_hashmap_next(record_t *records, unsigned int size_exp, record_t *record) {
    return record - records < (1 << size_exp) - 1 ? record + 1 : records;
}
record_t *_hashmap_prev(record_t *records, unsigned int size_exp, record_t *record) {
    return record - records == 0 ? records+(1 << size_exp) - 1 : record - 1;
}

int record_is_empty(record_t *record){
    for(int i = 0; i < HASH_SIZE; ++i) {
        if (0 != record->key_hash[i]) {
            return 0;
        }
    }
    return 1;
}

void hash_dbg_print(unsigned char hash[HASH_SIZE]) {
    for(int i = 0; i < HASH_SIZE; ++i) {
        printf("%hhx", hash[i]);
    }
}

void file_info_dbg_print(file_info_t *fi) {
    printf("{ dirname=%s path=%s hash=", fi->dirname, fi->abspath);
    hash_dbg_print(fi->content_hash);
    printf(" }");
}

void record_dbg_print(record_t *record) {
    printf("{");
    hash_dbg_print(record->key_hash);
    printf(": file_info=");
    file_info_dbg_print(record->file_info);
    printf(", dirty=%d }", record->dirty);
}

void hashmap_dbg_print(hashmap_t *map) {
    printf("Hashmap { count=%ld size_exp=%d size=%d }:\n", map->count, map->size_exp, 1 << map->size_exp);
    for (int i = 0; i < (1 << map->size_exp); ++i) {
        if(record_is_empty(&map->records[i])) {
            printf("EMPTY\n");
        } else {
            record_dbg_print(&map->records[i]);
            printf("\n");
        }
    }
}

void sprint_filepath(const char *dir, const char *name, char *filepath) {
    sprintf(filepath, "%s/%s", dir, name);
}

void hash_file_contents(const char *filepath, unsigned char hash_dest[HASH_SIZE]) {
    //TODO: switch to EVP_Digest* Functions
    //printf("path: %s\n", filepath);
    memset(hash_dest, 0, HASH_SIZE);

    errno = 0;
    int fd = open(filepath, O_RDONLY);
    if (-1 == fd && ENOENT == errno) {
        memset(hash_dest, 0, HASH_SIZE);
        return;
    } else if (-1 == fd) {
        perror("hash_file_contents: open() failed");
        exit(EXIT_FAILURE);
    }

    char contents[FILE_READ_BUFSIZE+1+HASH_SIZE];
    ssize_t buflen = read(fd, contents, FILE_READ_BUFSIZE);
    while (0 < buflen) {
        //contents[buflen] = '\0';
        //printf("contents:\n%s\n", contents);
        memcpy(contents+buflen, hash_dest, HASH_SIZE);
        SHA256((const unsigned char *)contents, buflen+HASH_SIZE, hash_dest);
        buflen = read(fd, contents, FILE_READ_BUFSIZE);
    }
    if (-1 == buflen) {
        perror("hash_file_contents: read() failed");
        exit(EXIT_FAILURE);
    }
    //printf("hash: "); hash_dbg_print(hash_dest); printf("\n");
}
