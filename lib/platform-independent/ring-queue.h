#ifndef LIB_RING_QUEUE_H
#define LIB_RING_QUEUE_H

#include <stdint.h>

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
        if (is_full())
        {
            overflowed = true;
            return false;
        }

        data[rear] = item;
        rear = next(rear);
        return true;
    }

    bool pop(Item &item)
    {
        if (is_empty())
            return false;

        item = data[front];
        front = next(front);
        return true;
    }

    bool has_overflowed() const { return overflowed; }
    void clear_overflow() { overflowed = false; }
    bool is_empty() const { return front == rear; }
    bool is_full() const { return size < 2 || front == next(rear); }

    uint8_t count() const
    {
        return rear >= front ? rear - front : size - (front - rear);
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