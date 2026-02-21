#ifndef __PROTO_H__
#define __PROTO_H__ 1

#include "dirwatcher.h"

typedef enum {
    MT_HELLO,
    MT_ACK,
    MT_CHANGE,
    MT_REQ,
    MT_DATA,
    MT_ERROR
} message_type_t;

typedef enum {
    EC_IDC,
} error_code_t;

typedef struct {
    int temp;
} hello_message_t;

typedef struct {
    unsigned int id;
} ack_message_t;

typedef struct {
    dirwatcher_event_t *event;
} change_message_t;

typedef struct {
    char *dirname;
    char *path;
} req_message_t;

typedef struct {
    unsigned int id;
    size_t data_len;
    char *data;
} data_message_t;

typedef struct {
    error_code_t code;
} error_message_t;

typedef union {
    hello_message_t hello;
    ack_message_t ack;
    change_message_t change;
    req_message_t req;
    data_message_t data;
    error_message_t error;
} message_union_t;

typedef struct {
    message_type_t type;
    int length;
    message_union_t message_union;
} message_t;

char *serialise_message(message_t *message, char *buf, char *dirpath);
char *deserialise_message(message_t *message, char *buf, char *dirpath);

void message_dbg_print(message_t *message);
void message_pretty_print(message_t *message);


message_t *change_message_create(dirwatcher_event_t *event);
message_t *data_message_create(unsigned int id, char *data, size_t data_len);

void message_free(message_t *msg);

#endif //__PROTO_H__
