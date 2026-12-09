#include "circular_buffer.h"

/**
 * @brief  Initializes or resets a circular buffer structure.
 * @param  cb: Pointer to CircularBuffer_t instance.
 */
void CircBuf_Init(CircularBuffer_t *cb)
{
    cb->head = 0U;
    cb->tail = 0U;
}

/**
 * @brief  Pushes one byte into the circular buffer.
 * @param  cb:   Pointer to CircularBuffer_t instance.
 * @param  data: Byte to store.
 * @return true if stored, false if buffer is full.
 */
bool CircBuf_Write(CircularBuffer_t *cb, uint8_t data)
{
    uint16_t next_head = (cb->head + 1U) & CIRC_BUF_MASK;

    if (next_head == cb->tail)
    {
        return false; /* Buffer full */
    }

    cb->buffer[cb->head] = data;
    cb->head = next_head;
    return true;
}

/**
 * @brief  Pops one byte from the circular buffer.
 * @param  cb:   Pointer to CircularBuffer_t instance.
 * @param  data: Pointer where the retrieved byte will be stored.
 * @return true if a byte was read, false if buffer is empty.
 */
bool CircBuf_Read(CircularBuffer_t *cb, uint8_t *data)
{
    if (cb->head == cb->tail)
    {
        return false; /* Buffer empty */
    }

    *data = cb->buffer[cb->tail];
    cb->tail = (cb->tail + 1U) & CIRC_BUF_MASK;
    return true;
}

/**
 * @brief  Checks if the circular buffer has no unread bytes.
 */
bool CircBuf_IsEmpty(const CircularBuffer_t *cb)
{
    return (cb->head == cb->tail);
}

/**
 * @brief  Checks if the circular buffer cannot accept more bytes.
 */
bool CircBuf_IsFull(const CircularBuffer_t *cb)
{
    return (((cb->head + 1U) & CIRC_BUF_MASK) == cb->tail);
}

/**
 * @brief  Returns the number of unread bytes currently in the buffer.
 */
uint16_t CircBuf_Available(const CircularBuffer_t *cb)
{
    return (cb->head - cb->tail) & CIRC_BUF_MASK;
}

/**
 * @brief  Discards all unread data in the buffer.
 */
void CircBuf_Flush(CircularBuffer_t *cb)
{
    cb->tail = cb->head;
}

