#ifndef __HASHMAP_H__
#define __HASHMAP_H__ 1

#include <stddef.h>
#include <sys/types.h>

#define HASH_SIZE (256/8)

typedef struct {
    char *dirname;
    char *abspath;
    char *relpath;
    mode_t attribs;
    unsigned char content_hash[HASH_SIZE];
} file_info_t;

file_info_t *file_info_create(char *dirname, char *abspath);
void file_info_free(file_info_t *fi);
void file_info_dbg_print(file_info_t *fi);
int file_info_hash_cmp(file_info_t *fi1, file_info_t *fi2);

typedef struct {
    unsigned char key_hash[HASH_SIZE];
    file_info_t *file_info;
    unsigned char dirty;
} record_t;

typedef struct {
    size_t count;
    unsigned int size_exp;
    record_t *records;
} hashmap_t;

hashmap_t *hashmap_create(size_t size_exp);
void hashmap_free(hashmap_t *map);

void hashmap_resize(hashmap_t *map, size_t new_size_exp);

record_t *hashmap_insert(hashmap_t *map, const char *abspath, file_info_t *file_info, unsigned char dirty);
record_t *hashmap_lookup(hashmap_t *map, const char *abspath);
int hashmap_delete(hashmap_t *map, const char *abspath);

int record_is_empty(record_t *record);

void hash_dbg_print(unsigned char hash[HASH_SIZE]);
void record_dbg_print(record_t *record);
void hashmap_dbg_print(hashmap_t *map);

void hash_file_contents(const char *filepath, unsigned char hash_dest[HASH_SIZE]);
void sprint_filepath(const char *dir, const char *name, char *filepath);

#endif //__HASHMAP_H__
