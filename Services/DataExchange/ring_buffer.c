#include "ring_buffer.h"

#define RING_MASK (RING_CAPACITY - 1U)

#if (RING_CAPACITY == 0U) || ((RING_CAPACITY & RING_MASK) != 0U)
#error RING_CAPACITY must be a power of two
#endif

uint32_t RingBuffer_Free(const RingBuffer_t *r)
{
    return RING_CAPACITY - (r->head - r->tail);
}

bool RingBuffer_Write(RingBuffer_t *r, const uint8_t *src, uint32_t len)
{
    if (len > RingBuffer_Free(r)) return false;

    for (uint32_t i = 0; i < len; ++i)
        r->data[(r->head + i) & RING_MASK] = src[i];

    r->head += len;
    return true;
}

uint32_t RingBuffer_Read(RingBuffer_t *r, uint8_t *dst, uint32_t len)
{
    uint32_t used = r->head - r->tail;

    if (len > used) len = used;

    for (uint32_t i = 0; i < len; ++i)
        dst[i] = r->data[(r->tail + i) & RING_MASK];

    r->tail += len;
    return len;
}
