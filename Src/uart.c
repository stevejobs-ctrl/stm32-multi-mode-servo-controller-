#include "uart.h"
#include "circular_buffer.h"

/* Separate RX and TX ring buffers for full-duplex interrupt operation */
static CircularBuffer_t rx_buf;
static CircularBuffer_t tx_buf;

/**
 * @brief  Initializes USART1 with interrupt-driven RX and TX circular buffers.
 *         Note: Pinset_USART1_Init() must be called before this function.
 * @param  baudrate: Target baud rate (e.g., 9600).
 */
void UART1_Init(uint32_t baudrate)
{
    /* 1. Initialize RX and TX circular buffers */
    CircBuf_Init(&rx_buf);
    CircBuf_Init(&tx_buf);

    /* 2. Enable USART1 peripheral clock (USART1 sits on APB2 = 96 MHz) */
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

    /* 3. Disable USART1 before configuring registers */
    USART1->CR1 &= ~USART_CR1_UE;

    /* 4. Configure word length (8 data bits), parity (none), 1 stop bit */
    USART1->CR1 &= ~(USART_CR1_M | USART_CR1_PCE);
    USART1->CR2 &= ~USART_CR2_STOP;

    /* 5. Calculate and set Baud Rate Register (OVER8 = 0 -> 16x oversampling)
     *    USARTDIV = APB2_CLOCK_HZ / baudrate
     *    At 96 MHz and 9600 baud: 96,000,000 / 9600 = 10000 (0x2710) */
    USART1->BRR = (APB2_CLOCK_HZ + (baudrate / 2UL)) / baudrate;

    /* 6. Enable Transmitter, Receiver, and RX Not Empty Interrupt (RXNEIE)
     *    TXEIE is enabled dynamically only when data is queued in tx_buf */
    USART1->CR1 |= USART_CR1_TE
                |  USART_CR1_RE
                |  USART_CR1_RXNEIE;

    /* 7. Configure NVIC for USART1 interrupts */
    NVIC_SetPriority(USART1_IRQn, 2U);
    NVIC_EnableIRQ(USART1_IRQn);

    /* 8. Enable USART1 peripheral */
    USART1->CR1 |= USART_CR1_UE;
}

/**
 * @brief  Queues a single byte into the TX circular buffer and triggers TXE interrupt.
 * @param  byte: Byte to transmit.
 * @return true if queued successfully, false if TX buffer is full.
 */
bool UART1_SendByte(uint8_t byte)
{
    bool queued = CircBuf_Write(&tx_buf, byte);

    if (queued)
    {
        /* Enable TXE interrupt so ISR transmits the queued byte */
        USART1->CR1 |= USART_CR1_TXEIE;
    }

    return queued;
}

/**
 * @brief  Queues a null-terminated string for non-blocking interrupt transmission.
 * @param  str: Pointer to C-string.
 * @return Number of bytes successfully queued.
 */
uint16_t UART1_SendString(const char *str)
{
    uint16_t count = 0U;

    while (*str != '\0')
    {
        if (!UART1_SendByte((uint8_t)(*str)))
        {
            break; /* Stop if TX buffer fills up */
        }
        str++;
        count++;
    }

    return count;
}

/**
 * @brief  Queues a byte array of known length for interrupt transmission.
 * @param  buf: Pointer to data array.
 * @param  len: Number of bytes to send.
 * @return Number of bytes successfully queued.
 */
uint16_t UART1_SendBuffer(const uint8_t *buf, uint16_t len)
{
    uint16_t count = 0U;

    for (uint16_t i = 0U; i < len; i++)
    {
        if (!UART1_SendByte(buf[i]))
        {
            break;
        }
        count++;
    }

    return count;
}

/**
 * @brief  Reads one received byte from the RX circular buffer.
 * @param  byte: Pointer to store the read byte.
 * @return true if a byte was retrieved, false if RX buffer is empty.
 */
bool UART1_ReadByte(uint8_t *byte)
{
    return CircBuf_Read(&rx_buf, byte);
}

/**
 * @brief  Returns how many unread bytes are waiting in the RX buffer.
 */
uint16_t UART1_Available(void)
{
    return CircBuf_Available(&rx_buf);
}

/**
 * @brief  Clears all unread bytes from the RX circular buffer.
 */
void UART1_FlushRX(void)
{
    CircBuf_Flush(&rx_buf);
}

/**
 * @brief  USART1 Interrupt Service Routine.
 *         Handles error clearing, incoming RX bytes, and outgoing TX bytes.
 */
void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;

    /* 1. Clear Overrun (ORE), Noise (NE), or Framing (FE) errors if present
     *    Sequence on STM32F4: Read SR (already done above), then read DR */
    if (sr & (USART_SR_ORE | USART_SR_NE | USART_SR_FE))
    {
        volatile uint32_t dummy = USART1->DR;
        (void)dummy;
    }

    /* 2. Handle Received Data (RXNE flag set) */
    if ((sr & USART_SR_RXNE) != 0U)
    {
        uint8_t received_byte = (uint8_t)(USART1->DR & 0xFFU);
        (void)CircBuf_Write(&rx_buf, received_byte);
    }

    /* 3. Handle Transmit Data Register Empty (TXE flag set and TXEIE enabled) */
    if (((sr & USART_SR_TXE) != 0U) && ((USART1->CR1 & USART_CR1_TXEIE) != 0U))
    {
        uint8_t next_byte;

        if (CircBuf_Read(&tx_buf, &next_byte))
        {
            /* Load next byte into Data Register */
            USART1->DR = next_byte;
        }
        else
        {
            /* TX buffer is empty; disable TXE interrupt until more data is queued */
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

