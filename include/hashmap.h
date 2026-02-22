#ifndef __HASHMAP_H__
#define __HASHMAP_H__ 1

#include <stddef.h>

#define HASH_SIZE (256/8)

typedef struct {
    unsigned char key_hash[HASH_SIZE];
    unsigned char value_hash[HASH_SIZE];
} record_t;

typedef struct {
    size_t count;
    unsigned int size_exp;
    record_t *records;
} hashmap_t;

hashmap_t *hashmap_create(size_t size_exp);
void hashmap_free(hashmap_t *map);

void hashmap_resize(hashmap_t *map, size_t new_size_exp);

record_t * hashmap_insert(hashmap_t *map, const char *key, const unsigned char value[HASH_SIZE]);
record_t *hashmap_lookup(hashmap_t *map, const char *key);
int hashmap_delete(hashmap_t *map, const char *key);

int record_is_empty(record_t *record);

void hash_dbg_print(unsigned char hash[HASH_SIZE]);
void record_dbg_print(record_t *record);
void hashmap_dbg_print(hashmap_t *map);

void hash_file_contents(const char *filepath, unsigned char hash_dest[HASH_SIZE]);
void sprint_filepath(const char *dir, const char *name, char *filepath);

#endif //__HASHMAP_H__
