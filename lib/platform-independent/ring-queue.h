#ifndef LIB_RING_QUEUE_H
#define LIB_RING_QUEUE_H

#include <stdint.h>

// Concurrent access must be synchronized by the caller.
template <typename Item>
struct RingQueue
{
    void init(Item *buffer, uint8_t buffer_size)
    {
        data = buffer;
        size = buffer_size;
        front = 0;
        rear = 0;
        overflowed = false;
    }

    bool push(const Item &item)
    {
        const uint8_t write_index = rear;
        const uint8_t next_write = next(write_index);
        if (size < 2 || front == next_write)
        {
            overflowed = true;
            return false;
        }

        data[write_index] = item;
        rear = next_write;
        return true;
    }

    bool pop(Item &item)
    {
        const uint8_t read_index = front;
        if (read_index == rear)
            return false;

        item = data[read_index];
        front = next(read_index);
        return true;
    }

    bool has_overflowed() const { return overflowed; }
    void clear_overflow() { overflowed = false; }
    bool is_empty() const { return front == rear; }
    bool is_full() const { return size < 2 || front == next(rear); }

    uint8_t count() const
    {
        const uint8_t read_index = front;
        const uint8_t write_index = rear;
        return write_index >= read_index ? write_index - read_index : size - (read_index - write_index);
    }

private:
    uint8_t next(uint8_t index) const
    {
        return index + 1 == size ? 0 : index + 1;
    }

    Item *data = nullptr;
    uint8_t size = 0;
    uint8_t front = 0;
    uint8_t rear = 0;
    bool overflowed = false;
};

#endif // LIB_RING_QUEUE_H