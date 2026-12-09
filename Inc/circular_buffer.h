#ifndef CIRCULAR_BUFFER_H_
#define CIRCULAR_BUFFER_H_

#include <stdint.h>
#include <stdbool.h>

/* Buffer size MUST be a power of 2 (e.g., 64, 128, 256, 512) for fast atomic masking */
#define CIRC_BUF_SIZE   256U
#define CIRC_BUF_MASK   (CIRC_BUF_SIZE - 1U)

typedef struct
{
    uint8_t buffer[CIRC_BUF_SIZE];
    volatile uint16_t head;     /* Write index (modified by producer) */
    volatile uint16_t tail;     /* Read index  (modified by consumer) */
} CircularBuffer_t;

/* Function Prototypes */
void CircBuf_Init(CircularBuffer_t *cb);
bool CircBuf_Write(CircularBuffer_t *cb, uint8_t data);
bool CircBuf_Read(CircularBuffer_t *cb, uint8_t *data);
bool CircBuf_IsEmpty(const CircularBuffer_t *cb);
bool CircBuf_IsFull(const CircularBuffer_t *cb);
uint16_t CircBuf_Available(const CircularBuffer_t *cb);
void CircBuf_Flush(CircularBuffer_t *cb);

#endif /* CIRCULAR_BUFFER_H_ */
