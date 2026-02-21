#include "proto.h"
#include "dirwatcher.h"
#include "serialisation.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

char *_serialise_change_message(change_message_t *message, char *buf, char *dirpath) {
    return serialise_dirwatcher_event(message->event, buf, dirpath);
}
char *_deserialise_change_message(change_message_t *message, char *buf, char *dirpath) {
    message->event = dirwatcher_event_init();
    return deserialise_dirwatcher_event(message->event, buf, dirpath);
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

char *serialise_message(message_t *message, char *buf, char *dirpath) {
    char *lenstart = serialise_u8(message->type, buf);
    char *lenend = serialise_int(0, lenstart);
    char *msgend = NULL;
    switch(message->type) {
        case MT_CHANGE:
            msgend = _serialise_change_message(&message->message_union.change, lenend, dirpath);
            break;
        case MT_DATA:
            msgend = _serialise_data_message(&message->message_union.data, lenend);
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

char *deserialise_message(message_t *message, char *buf, char *dirpath) {
    buf = deserialise_u8((int *) &message->type, buf);
    buf = deserialise_int(&message->length, buf);
    switch(message->type) {
        case MT_CHANGE:
            buf = _deserialise_change_message(&message->message_union.change, buf, dirpath);
            break;
        case MT_DATA:
            buf = _deserialise_data_message(&message->message_union.data, buf);
            break;
        default:
            fprintf(stderr, "Error: attempted to deserialise unimplemented message type (%u)\n", message->type);
            exit(EXIT_FAILURE);
            break;
    }
    return buf;
}

void _data_message_dbg_print(data_message_t *msg) {
    printf ("data_msg_t { id=%u data_len=%lu data=%s }\n", msg->id, msg->data_len, msg->data);
}

void _change_message_dbg_print(change_message_t *msg) {
    printf ("change_msg_t { ");
    dirwatcher_event_dbg_print(msg->event);
    printf (" }");
}

void message_dbg_print(message_t *message) {
    switch(message->type) {
        case MT_CHANGE:
            _change_message_dbg_print(&message->message_union.change);
            break;
        case MT_DATA:
            _data_message_dbg_print(&message->message_union.data);
            break;
        default:
            fprintf(stderr, "Error: attempted to debug print unimplemented message type (%u)\n", message->type);
            break;
    }
}

void message_pretty_print(message_t *message) {
    printf("message_pretty_print() unimplemented\n");
}

message_t *change_message_create(dirwatcher_event_t *event) {
    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_CHANGE;
    msg->length = -1; //TODO
    msg->message_union.change.event = event;
    return msg;
}

message_t *data_message_create(unsigned int id, char *data, size_t data_len) {
    char *msg_data = malloc(data_len);
    memcpy(msg_data, data, data_len);

    message_t *msg = malloc(sizeof(message_t));
    msg->type = MT_DATA;
    msg->length = -1; //TODO
    msg->message_union.data.id = id;
    msg->message_union.data.data_len = data_len;
    msg->message_union.data.data = msg_data;
    return msg;
}

void message_free(message_t *msg) {
    switch(msg->type) {
        case MT_CHANGE:
            free(msg->message_union.change.event);
            break;
        case MT_DATA:
            free(msg->message_union.data.data);
            break;
        default:
            fprintf(stderr, "Error: attempted to free unimplemented message type (%u)\n", msg->type);
            exit(EXIT_FAILURE);
            break;
    }
}
