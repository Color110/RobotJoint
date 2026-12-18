#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdint.h>
#include <stdbool.h>

#define RING_CAPACITY 1024U

typedef struct {
    uint8_t data[RING_CAPACITY];
    uint32_t head;
    uint32_t tail;
} RingBuffer_t;

uint32_t RingBuffer_Free(const RingBuffer_t *r);
bool RingBuffer_Write(RingBuffer_t *r, const uint8_t *src, uint32_t len);
uint32_t RingBuffer_Read(RingBuffer_t *r, uint8_t *dst, uint32_t len);

#endif
