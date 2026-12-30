#ifndef PACKET_HANDLING_H
#define PACKET_HANDLING_H

#include <stddef.h>
#include <stdint.h>

enum {
    PACKET_VERSION = 0x01,
    PACKET_HEADER_SIZE = 9,
    PACKET_MAX_PAYLOAD_SIZE = 128,
    PACKET_CRC_SIZE = 2,
    PACKET_MAX_PROTECTED_SIZE = PACKET_HEADER_SIZE + PACKET_MAX_PAYLOAD_SIZE,
    PACKET_MIN_DECODED_SIZE = PACKET_HEADER_SIZE + PACKET_CRC_SIZE,
    PACKET_MAX_DECODED_SIZE = PACKET_MAX_PROTECTED_SIZE + PACKET_CRC_SIZE,
    PACKET_MIN_ENCODED_SIZE = PACKET_MIN_DECODED_SIZE + 1,
    PACKET_MAX_ENCODED_SIZE = PACKET_MAX_DECODED_SIZE + 1,
    PACKET_MIN_WIRE_SIZE = PACKET_MIN_DECODED_SIZE + 2,
    PACKET_MAX_WIRE_SIZE = PACKET_MAX_ENCODED_SIZE + 1,
    PACKET_RECOMMENDED_BUFFER_SIZE = 160,
    PACKET_DELIMITER = 0x00
};

enum {
    PACKET_HELLO = 0x01,
    PACKET_HELLO_ACK = 0x02,
    PACKET_EXPR_REQUEST = 0x10,
    PACKET_EXPR_RESULT = 0x11,
    PACKET_EXPR_ERROR = 0x12,
    PACKET_BUSY = 0x13,
    PACKET_PROTOCOL_ERROR = 0x14,
    PACKET_HEALTH_REQUEST = 0x20,  /* Reserved */
    PACKET_HEALTH_RESPONSE = 0x21  /* Reserved */
};

/* Provisional expression error codes. */
enum {
    EXPR_ERR_SYNTAX = 1,
    EXPR_ERR_UNSUPPORTED = 2,
    EXPR_ERR_DIVISION_BY_ZERO = 3,
    EXPR_ERR_DOMAIN = 4,
    EXPR_ERR_OVERFLOW = 5,
    EXPR_ERR_CAPACITY = 6,
    EXPR_ERR_INTERNAL = 7
};

typedef struct {
    uint8_t version;
    uint8_t message_type;
    uint32_t session_id;
    uint16_t request_id;
    uint8_t payload_length;
    uint8_t payload[PACKET_MAX_PAYLOAD_SIZE];
} packet_t;

typedef enum {
    PACKET_OK = 0,
    PACKET_ERR_NULL_ARGUMENT,
    PACKET_ERR_BUFFER_TOO_SMALL,
    PACKET_ERR_FRAME_LENGTH,
    PACKET_ERR_COBS,
    PACKET_ERR_CRC,
    PACKET_ERR_VERSION,
    PACKET_ERR_MESSAGE_TYPE,
    PACKET_ERR_PAYLOAD_LENGTH,
    PACKET_ERR_PAYLOAD_FORMAT
} packet_status_t;

/* Supply disjoint packet, output and length storage. Results must already
 * contain big-endian binary64 bytes. Success includes the zero delimiter.
 * On failure discard output. A valid output_length is reset to zero. */
packet_status_t packet_encode(const packet_t *packet, uint8_t *output,
                              size_t output_capacity, size_t *output_length);

/* Supply a delimiter-free COBS frame and a disjoint output object. Only use
 * the result on PACKET_OK. Failure preserves the entire previous object.
 * Success clears unused payload bytes and makes no promise about padding. */
packet_status_t packet_decode(const uint8_t *encoded_frame, size_t frame_length,
                              packet_t *packet);

#endif
