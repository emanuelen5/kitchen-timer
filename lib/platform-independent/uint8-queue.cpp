
#include "uint8-queue.h"

void init_queue(uint8_queue_t *queue, uint8_t *buffer, uint8_t buffer_size)
{
    queue->init(buffer, buffer_size);
}

void add_to_queue(uint8_queue_t *queue, uint8_t value)
{
    queue->push(value);
}

dequeue_return_t dequeue(uint8_queue_t *queue)
{
    dequeue_return_t result = {};
    result.is_valid = queue->pop(result.value);
    return result;
}

bool has_queue_overflowed(uint8_queue_t *queue)
{
    const bool overflowed = queue->has_overflowed();
    queue->clear_overflow();
    return overflowed;
}

bool queue_is_empty(uint8_queue_t *queue)
{
    return queue->is_empty();
}

uint8_t queue_count(uint8_queue_t *queue)
{
    return queue->count();
}

bool queue_is_full(uint8_queue_t *queue)
{
    return queue->is_full();
}
