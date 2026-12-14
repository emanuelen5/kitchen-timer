#ifndef UINT8_QUEUE_H
#define UINT8_QUEUE_H

#include "ring-queue.h"

using uint8_queue_t = RingQueue<uint8_t>;

typedef struct
{
    uint8_t value;
    bool is_valid;
} dequeue_return_t;

// AVR calls preserve the interrupt state and protect the complete operation.
// For queues shared with interrupts, direct access requires interrupts disabled.
void init_queue(uint8_queue_t *queue, uint8_t *buffer, uint8_t buffer_size);
void add_to_queue(uint8_queue_t *queue, uint8_t value);
dequeue_return_t dequeue(uint8_queue_t *queue);
bool has_queue_overflowed(uint8_queue_t *queue);

bool queue_is_empty(uint8_queue_t *queue);
bool queue_is_full(uint8_queue_t *queue);
uint8_t queue_count(uint8_queue_t *queue);

#endif //UINT8_QUEUE
