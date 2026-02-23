#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

typedef struct {
    node_t *prev;
    message_t *message;
    node_t *next;
} node_t;

typedef struct {
    node_t *head;
    node_t *tail;
    size_t count;
} message_queue_t;

message_queue_t *message_queue_create();
void message_queue_free(message_queue_t *mq);

void message_queue_push_back(message_queue_t *mq, message_t *msg);
message_t *message_queue_pop_front(message_queue_t *mq);

//message_queue_filter_out_by_filename(message_queue_t *mq, char *dirname, char *relpath);

#endif //__MESSAGE_QUEUE_H__
