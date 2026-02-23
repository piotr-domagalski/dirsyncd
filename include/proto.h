#ifndef __PROTO_H__
#define __PROTO_H__ 1

#include "dirwatcher.h"

typedef enum {
    MT_HELLO,
    MT_ACK,
    MT_CHANGE,
    MT_REQ,
    MT_DATA,
    MT_ERROR,
    MT_FIN
} message_type_t;

typedef enum {
    EC_IDC,
} error_code_t;

typedef struct {
    char *client_name;
} hello_message_t;

typedef struct {
    unsigned int id;
} ack_message_t;

typedef struct {
    dirwatcher_event_t *event;
} change_message_t;

typedef struct {
    unsigned char dl;
    char *dirname;
    char *relpath;
} req_message_t;

typedef struct {
    unsigned int id;
    size_t data_len;
    char *data;
} data_message_t;

typedef struct {
    error_code_t code;
} error_message_t;

typedef struct {
    unsigned int id;
} fin_message_t;

typedef union {
    hello_message_t hello;
    ack_message_t ack;
    change_message_t change;
    req_message_t req;
    data_message_t data;
    error_message_t error;
    fin_message_t fin;
} message_union_t;

typedef struct {
    message_type_t type;
    int length;
    message_union_t message_union;
} message_t;

char *serialise_message(message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);
//copies the data from buf into message, allocating when necessary - always use message_free(), not free()
//message must be uninitialised to avoid leaks
char *deserialise_message(message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);

void message_dbg_print(message_t *message);
//void message_pretty_print(message_t *message);

//These do not copy their arguments, only references to them
//Use free(), not message_free() if keeping the args around is desirable
message_t *hello_message_create(char *client_name);
message_t *ack_message_create(unsigned int id);
message_t *change_message_create(dirwatcher_event_t *event);
message_t *req_message_create(unsigned char dl, char *dirname, char* relpath);
message_t *data_message_create(unsigned int id, char *data, size_t data_len);
message_t *error_message_create(error_code_t code);
message_t *fin_message_create(unsigned int id);

//recursively frees all members depending on message type
void message_free(message_t *msg);

typedef struct {
    int sockfd;
    char recv_buf[SOCK_BUFSIZE];
    char send_buf[SOCK_BUFSIZE];
    char *next_msg_ptr;
    ssize_t recv_buf_size;
} proto_socket_t;

proto_socket_t *proto_socket_create(int sockfd);
void proto_socket_free(proto_socket_t *sock);

//returns:
//  0 when client disconnects,
//  -1 on recv error (incl. EAGAIN),
//  length of read message otherwise
ssize_t proto_socket_read_message(
    proto_socket_t *sock,
    message_t *msg,
    conf_watched_dir_t *dirs,
    size_t dirs_len);
//returns: send() return value (passed through as-is)
ssize_t proto_socket_write_message(
    proto_socket_t *sock,
    message_t *msg,
    conf_watched_dir_t *dirs,
    size_t dirs_len);

#endif //__PROTO_H__
