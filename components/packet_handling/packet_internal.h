#ifndef PACKET_INTERNAL_H
#define PACKET_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* CRC-16/IBM-3740. Supply length readable bytes. NULL is valid only
 * for length zero, which returns 0xFFFF. The caller validates the buffer. */
uint16_t crc16_compute(const uint8_t *data, size_t length);

typedef enum {
    COBS_OK = 0,
    COBS_ERR_NULL_ARGUMENT,
    COBS_ERR_BUFFER_TOO_SMALL,
    COBS_ERR_INVALID_ENCODING
} cobs_status_t;

/* Delimiter-free COBS. Supply disjoint buffers and a separate length pointer.
 * Output is required even at zero capacity. Only encoding zero bytes permits
 * NULL input. On error discard partial output. A valid length is reset to zero. */
cobs_status_t cobs_encode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length);

cobs_status_t cobs_decode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length);

#endif
