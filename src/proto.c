#include "proto.h"
#include "dirwatcher.h"
#include "serialisation.h"
#include "networking.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>

char *_serialise_hello_message(hello_message_t *message, char *buf);
char *_deserialise_hello_message(hello_message_t *message, char *buf);

char *_serialise_change_message(change_message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);
char *_deserialise_change_message(change_message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len);

char *_serialise_data_message(data_message_t *message, char *buf);
char *_deserialise_data_message(data_message_t *message, char *buf);

char *_serialise_ack_message(ack_message_t *message, char *buf);
char *_deserialise_ack_message(ack_message_t *message, char *buf);

char *_serialise_error_message(error_message_t *message, char *buf);
char *_deserialise_error_message(error_message_t *message, char *buf);

char *_serialise_req_message(req_message_t *message, char *buf);
char *_deserialise_req_message(req_message_t *message, char *buf);

char *_serialise_fin_message(fin_message_t *message, char *buf);
char *_deserialise_fin_message(fin_message_t *message, char *buf);

char *serialise_message(message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    char *lenstart = serialise_u8(message->type, buf);
    char *lenend = serialise_int(0, lenstart);
    char *msgend = NULL;
    switch(message->type) {
        case MT_HELLO:
            msgend = _serialise_hello_message(&message->message_union.hello, lenend);
            break;
        case MT_ACK:
            msgend = _serialise_ack_message(&message->message_union.ack, lenend);
            break;
        case MT_CHANGE:
            msgend = _serialise_change_message(&message->message_union.change, lenend, dirs, dirs_len);
            break;
        case MT_REQ:
            msgend = _serialise_req_message(&message->message_union.req, lenend);
            break;
        case MT_DATA:
            msgend = _serialise_data_message(&message->message_union.data, lenend);
            break;
        case MT_ERROR:
            msgend = _serialise_error_message(&message->message_union.error, lenend);
            break;
        case MT_FIN:
            msgend = _serialise_fin_message(&message->message_union.fin, lenend);
            break;
        default:
            fprintf(stderr, "Error: attempted to serialise unimplemented message type (%u)\n", message->type);
            exit(EXIT_FAILURE);
            break;
    }
    size_t len = msgend-buf;
    serialise_int(len, lenstart);
    return msgend;
}

char *deserialise_message(message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    buf = deserialise_u8((int *) &message->type, buf);
    buf = deserialise_int(&message->length, buf);
    switch(message->type) {
        case MT_HELLO:
            buf = _deserialise_hello_message(&message->message_union.hello, buf);
            break;
        case MT_ACK:
            buf = _deserialise_ack_message(&message->message_union.ack, buf);
            break;
        case MT_CHANGE:
            buf = _deserialise_change_message(&message->message_union.change, buf, dirs, dirs_len);
            break;
        case MT_REQ:
            buf = _deserialise_req_message(&message->message_union.req, buf);
            break;
        case MT_DATA:
            buf = _deserialise_data_message(&message->message_union.data, buf);
            break;
        case MT_ERROR:
            buf = _deserialise_error_message(&message->message_union.error, buf);
            break;
        case MT_FIN:
            buf = _deserialise_fin_message(&message->message_union.fin, buf);
            break;
        default:
            fprintf(stderr, "Error: attempted to deserialise unimplemented message type (%u)\n", message->type);
            exit(EXIT_FAILURE);
            break;
    }
    return buf;
}

void _hello_message_dbg_print(hello_message_t *msg);
void _ack_message_dbg_print(ack_message_t *msg);
void _change_message_dbg_print(change_message_t *msg);
void _req_message_dbg_print(req_message_t *msg);
void _data_message_dbg_print(data_message_t *msg);
void _error_message_dbg_print(error_message_t *msg);
void _fin_message_dbg_print(fin_message_t *msg);

void message_dbg_print(message_t *message) {
    switch(message->type) {
        case MT_HELLO:
            _hello_message_dbg_print(&message->message_union.hello);
            break;
        case MT_ACK:
            _ack_message_dbg_print(&message->message_union.ack);
            break;
        case MT_CHANGE:
            _change_message_dbg_print(&message->message_union.change);
            break;
        case MT_REQ:
            _req_message_dbg_print(&message->message_union.req);
            break;
        case MT_DATA:
            _data_message_dbg_print(&message->message_union.data);
            break;
        case MT_ERROR:
            _error_message_dbg_print(&message->message_union.error);
            break;
        case MT_FIN:
            _fin_message_dbg_print(&message->message_union.fin);
            break;
        default:
            fprintf(stderr, "Error: attempted to debug print unimplemented message type (%u)\n", message->type);
            break;
    }
}

//builders
message_t *hello_message_create(char *client_name) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_HELLO;
    msg->length = -1; //TODO
    msg->message_union.hello.client_name = client_name;
    return msg;
}

message_t *ack_message_create(unsigned int id) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_ACK;
    msg->length = -1; //TODO
    msg->message_union.ack.id = id;
    return msg;
}

message_t *change_message_create(dirwatcher_event_t *event) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_CHANGE;
    msg->length = -1; //TODO
    msg->message_union.change.event = event;
    return msg;
}

message_t *req_message_create(unsigned char dl, char *dirname, char* relpath) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_REQ;
    msg->length = -1; //TODO
    msg->message_union.req.dl = dl;
    msg->message_union.req.dirname = dirname;
    msg->message_union.req.relpath = relpath;
    return msg;
}

message_t *data_message_create(unsigned int id, char *data, size_t data_len) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_DATA;
    msg->length = -1; //TODO
    msg->message_union.data.id = id;
    msg->message_union.data.data_len = data_len;
    msg->message_union.data.data = data;
    return msg;
}

message_t *error_message_create(error_code_t code) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_ERROR;
    msg->length = -1; //TODO
    msg->message_union.error.code = code;
    return msg;
}

message_t *fin_message_create(unsigned int id) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_FIN;
    msg->length = -1; //TODO
    msg->message_union.fin.id = id;
    return msg;
}

void _hello_message_free(hello_message_t *msg);
void _ack_message_free(ack_message_t *msg);
void _change_message_free(change_message_t *msg);
void _req_message_free(req_message_t *msg);
void _data_message_free(data_message_t *msg);
void _error_message_free(error_message_t *msg);
void _fin_message_free(fin_message_t *msg);

void message_free(message_t *msg) {
    switch(msg->type) {
        case MT_HELLO:
            _hello_message_free(&msg->message_union.hello);
             break;
        case MT_ACK:
            _ack_message_free(&msg->message_union.ack);
             break;
        case MT_CHANGE:
            _change_message_free(&msg->message_union.change);
             break;
        case MT_REQ:
            _req_message_free(&msg->message_union.req);
             break;
        case MT_DATA:
            _data_message_free(&msg->message_union.data);
             break;
        case MT_ERROR:
            _error_message_free(&msg->message_union.error);
             break;
        case MT_FIN:
            _fin_message_free(&msg->message_union.fin);
             break;
        default:
            fprintf(stderr, "Error: attempted to free unimplemented message type (%u)\n", msg->type);
            exit(EXIT_FAILURE);
            break;
    }
    free(msg);
}

proto_socket_t *proto_socket_create(int sockfd) {
    set_nonblock(sockfd);
    proto_socket_t *sock = malloc(sizeof(proto_socket_t));
    sock->sockfd = sockfd;
    sock->next_msg_ptr = sock->recv_buf;
    sock->recv_buf_size = 0;
    return sock;
}

void proto_socket_free(proto_socket_t *sock) {
    free(sock);
}

ssize_t _peek_next_msg_len(proto_socket_t *sock) {
    int type;
    int length;
    char *buf = deserialise_u8(&type, sock->next_msg_ptr);
    deserialise_int(&length, buf);
    return length;
}

ssize_t proto_socket_read_message(
    proto_socket_t *sock,
    message_t *msg,
    conf_watched_dir_t *dirs,
    size_t dirs_len
) {
    //ensure there is a whole message in the buffer
    ssize_t buf_bytes_left = sock->recv_buf_size - (sock->next_msg_ptr - sock->recv_buf);
    if (buf_bytes_left < 5 ||
        buf_bytes_left < _peek_next_msg_len(sock)) {
        if(sock->next_msg_ptr != sock->recv_buf) {
            memcpy(sock->recv_buf, sock->next_msg_ptr, buf_bytes_left);
            sock->next_msg_ptr = sock->recv_buf;
            sock->recv_buf_size = buf_bytes_left;
        }
        ssize_t recv_len = recv(sock->sockfd,
                                sock->recv_buf + sock->recv_buf_size,
                                SOCK_BUFSIZE - sock->recv_buf_size,
                                0);
        if (0 == recv_len) {
            return 0;
        } else if (-1 == recv_len && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            return -1;
        } else {
            sock->recv_buf_size += recv_len;
        }
    }

    //deserialise it and update next_msg_ptr
    char *old_msg_ptr = sock->next_msg_ptr;
    sock->next_msg_ptr = deserialise_message(msg, sock->next_msg_ptr, dirs, dirs_len);
    printf("read message from fd=%d: ", sock->sockfd);
    message_dbg_print(msg);
    printf("\n");
    return sock->next_msg_ptr - old_msg_ptr;
}

ssize_t proto_socket_write_message(
    proto_socket_t *sock,
    message_t *msg,
    conf_watched_dir_t *dirs,
    size_t dirs_len
) {
    char *msgend = serialise_message(msg, sock->send_buf, dirs, dirs_len);
    printf("writing message to fd=%d: ", sock->sockfd);
    message_dbg_print(msg);
    printf("\n");
    return send(sock->sockfd, sock->send_buf, msgend-sock->send_buf, 0);
}

//(de)serialisation helpers
char *_serialise_hello_message(hello_message_t *message, char *buf) {
    return serialise_string(message->client_name, buf);
}
char *_deserialise_hello_message(hello_message_t *message, char *buf) {
    message->client_name = malloc(CLIENT_NAME_MAX);
    return deserialise_string(message->client_name, buf);
}

char *_serialise_change_message(change_message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    return serialise_dirwatcher_event(message->event, buf, dirs, dirs_len);
}
char *_deserialise_change_message(change_message_t *message, char *buf, conf_watched_dir_t *dirs, size_t dirs_len) {
    message->event = malloc(sizeof(dirwatcher_event_t));
    return deserialise_dirwatcher_event(message->event, buf, dirs, dirs_len);
}

char *_serialise_data_message(data_message_t *message, char *buf) {
    buf = serialise_uint(message->id, buf);
    buf = serialise_size_t(message->data_len, buf);
    buf = serialise_char_arr(message->data, buf, message->data_len);
    return buf;
}
char *_deserialise_data_message(data_message_t *message, char *buf) {
    buf = deserialise_uint(&message->id, buf);
    buf = deserialise_size_t(&message->data_len, buf);
    message->data = malloc(message->data_len);
    buf = deserialise_char_arr(message->data, buf, message->data_len);
    return buf;
}

char *_serialise_ack_message(ack_message_t *message, char *buf) {
    return serialise_uint(message->id, buf);
}
char *_deserialise_ack_message(ack_message_t *message, char *buf) {
    return deserialise_uint(&message->id, buf);
}

char *_serialise_error_message(error_message_t *message, char *buf) {
    return serialise_u8(message->code, buf);
}
char *_deserialise_error_message(error_message_t *message, char *buf) {
    return deserialise_u8((int *) &message->code, buf);
}

char *_serialise_req_message(req_message_t *message, char *buf) {
    buf = serialise_u8(message->dl, buf);
    buf = serialise_string(message->dirname, buf);
    buf = serialise_string(message->relpath, buf);
    return buf;
}
char *_deserialise_req_message(req_message_t *message, char *buf) {
    message->dirname = malloc(PATH_MAX);
    message->relpath = malloc(PATH_MAX);
    buf = deserialise_u8((int *)&message->dl, buf);
    buf = deserialise_string(message->dirname, buf);
    buf = deserialise_string(message->relpath, buf);
    return buf;
}

char *_serialise_fin_message(fin_message_t *message, char *buf) {
    return serialise_uint(message->id, buf);
}
char *_deserialise_fin_message(fin_message_t *message, char *buf) {
    return deserialise_uint(&message->id, buf);
}

//message_dbg_print helpers
void _data_message_dbg_print(data_message_t *msg) {
    printf("data_msg_t { id=%u data_len=%lu ", msg->id, msg->data_len);
    if (msg->data_len != 0) {
        char *str = malloc(msg->data_len+1);
        memcpy(str, msg->data, msg->data_len);
        str[msg->data_len]='\0';
        printf("data=%s ", str);
        free(str);
    }
    printf("}");
}

void _change_message_dbg_print(change_message_t *msg) {
    printf("change_msg_t { ");
    dirwatcher_event_dbg_print(msg->event);
    printf(" }");
}

void _ack_message_dbg_print(ack_message_t *msg) {
    printf("ack_msg_t { id=%u }", msg->id);
}

void _error_message_dbg_print(error_message_t *msg) {
    printf("error_msg_t { code=%u }", msg->code);
}

void _req_message_dbg_print(req_message_t *msg) {
    printf("req_msg_t { dl=%u dirname=%s relpath=%s }", msg->dl, msg->dirname, msg->relpath);
}

void _hello_message_dbg_print(hello_message_t *msg) {
    printf("hello_msg_t { client_name=%s }", msg->client_name);
}

void _fin_message_dbg_print(fin_message_t *msg) {
    printf("fin_msg_t { id=%u }", msg->id);
}

//message_free helpers
void _hello_message_free(hello_message_t *msg){
    free(msg->client_name);
}

void _ack_message_free(ack_message_t *msg) {
    return;
}

void _change_message_free(change_message_t *msg) {
    dirwatcher_event_free(msg->event);
}

void _req_message_free(req_message_t *msg) {
    free(msg->dirname);
    free(msg->relpath);
}

void _data_message_free(data_message_t *msg) {
    free(msg->data);
}

void _error_message_free(error_message_t *msg) {
    return;
}

void _fin_message_free(fin_message_t *msg) {
    return;
}
