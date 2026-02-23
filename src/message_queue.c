#include "message_queue.h"

message_queue_t *message_queue_create() {
    message_queue_t *mq = malloc(sizeof(message_queue_t));
    mq->head = NULL;
    mq->tail = NULL;
    mq->count = 0;
    return mq;
}
void message_queue_free(message_queue_t *mq);

void message_queue_push_back(message_queue_t *mq, message_t *msg) {
    node_t *n = node_create(msg);
    if (0 == mq->count) {
        mq->head = n;
        mq->tail = n;
    } else {
        mq->tail->next = n;
        n->prev = mq->tail->next;
        mq->tail = n;
    }
    mq->count += 1;
}

message_t *message_queue_pop_front(message_queue_t *mq) {
    node_t *node;

    if (0 == mq->count) {
        return NULL;
    } else if (1 == mq->count) {
        node = mq->head;
        mq->head = NULL;
        mq->tail = NULL;
    } else {
        node = mq->head;
        node->next->prev = NULL;
        mq->head = node->next;
    }

    mq->count -= 1;
    message_t *ret = node_take(node);
    node_free(node);
    return ret;
}
