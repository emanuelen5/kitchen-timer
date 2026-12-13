
#include "uint8-queue.h"

#ifdef __AVR__
#include <util/atomic.h>
#define BYTE_QUEUE_ATOMIC ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
#else
#define BYTE_QUEUE_ATOMIC
#endif

void init_queue(uint8_queue_t *queue, uint8_t *buffer, uint8_t buffer_size)
{
    BYTE_QUEUE_ATOMIC
    {
        queue->init(buffer, buffer_size);
    }
}

void add_to_queue(uint8_queue_t *queue, uint8_t value)
{
    BYTE_QUEUE_ATOMIC
    {
        queue->push(value);
    }
}

dequeue_return_t dequeue(uint8_queue_t *queue)
{
    dequeue_return_t result = {};
    BYTE_QUEUE_ATOMIC
    {
        result.is_valid = queue->pop(result.value);
    }
    return result;
}

bool has_queue_overflowed(uint8_queue_t *queue)
{
    bool overflowed = false;
    BYTE_QUEUE_ATOMIC
    {
        overflowed = queue->has_overflowed();
        queue->clear_overflow();
    }
    return overflowed;
}

bool queue_is_empty(uint8_queue_t *queue)
{
    bool empty = false;
    BYTE_QUEUE_ATOMIC
    {
        empty = queue->is_empty();
    }
    return empty;
}

uint8_t queue_count(uint8_queue_t *queue)
{
    uint8_t count = 0;
    BYTE_QUEUE_ATOMIC
    {
        count = queue->count();
    }
    return count;
}

bool queue_is_full(uint8_queue_t *queue)
{
    bool full = false;
    BYTE_QUEUE_ATOMIC
    {
        full = queue->is_full();
    }
    return full;
}
