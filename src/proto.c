#include "proto.h"
#include "dirwatcher.h"
#include "serialisation.h"

#include <stdlib.h>
#include <stdio.h>

char *_serialise_change_message(change_message_t *message, char *buf, char *dirpath) {
    return serialise_dirwatcher_event(message->event, buf, dirpath);
}
char *_deserialise_change_message(change_message_t *message, char *buf, char *dirpath) {
    message->event = dirwatcher_event_init();
    return deserialise_dirwatcher_event(message->event, buf, dirpath);
}

char *serialise_message(message_t *message, char *buf, char *dirpath) {
    char *lenstart = serialise_u8(message->type, buf);
    char *lenend = serialise_int(0, lenstart);
    char *msgend = NULL;
    switch(message->type) {
        case MT_CHANGE:
            msgend = _serialise_change_message(&message->message_union.change, lenend, dirpath);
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
        default:
            fprintf(stderr, "Error: attempted to deserialise unimplemented message type (%u)\n", message->type);
            exit(EXIT_FAILURE);
            break;
    }
    return buf;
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
