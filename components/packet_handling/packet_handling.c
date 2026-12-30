#include "packet_handling.h"
#include "packet_internal.h"

#include <string.h>

_Static_assert(PACKET_MAX_DECODED_SIZE < 254, "Recalculate COBS overhead for longer packets");

static packet_status_t validate_packet(uint8_t version, uint8_t type,
                                       uint8_t length, const uint8_t *payload,
                                       size_t available)
{
    if (version != PACKET_VERSION) {
        return PACKET_ERR_VERSION;
    }

    size_t minimum;
    size_t maximum;
    switch (type) {
    case PACKET_HELLO:
    case PACKET_HELLO_ACK:
    case PACKET_BUSY:
        minimum = maximum = 0;
        break;
    case PACKET_EXPR_REQUEST:
        minimum = 1;
        maximum = PACKET_MAX_PAYLOAD_SIZE;
        break;
    case PACKET_EXPR_RESULT:
        minimum = maximum = 8;
        break;
    case PACKET_EXPR_ERROR:
        minimum = 1;
        maximum = 2;
        break;
    case PACKET_PROTOCOL_ERROR:
        /* The protocol-error registry is pending. */
        minimum = maximum = 1;
        break;
    default:
        return PACKET_ERR_MESSAGE_TYPE;
    }
    if (length > PACKET_MAX_PAYLOAD_SIZE || length != available ||
        length < minimum || length > maximum) {
        return PACKET_ERR_PAYLOAD_LENGTH;
    }

    if (type == PACKET_EXPR_REQUEST) {
        for (size_t i = 0; i < length; ++i) {
            uint8_t ch = payload[i];
            if ((ch < 0x20 || ch > 0x7E) && ch != '\t' && ch != '\r' && ch != '\n') {
                return PACKET_ERR_PAYLOAD_FORMAT;
            }
        }
    } else if (type == PACKET_EXPR_RESULT) {
        /* All eleven exponent bits set denotes infinity or NaN. */
        if ((payload[0] & 0x7F) == 0x7F && (payload[1] & 0xF0) == 0xF0) {
            return PACKET_ERR_PAYLOAD_FORMAT;
        }
    } else if (type == PACKET_EXPR_ERROR) {
        if (payload[0] < EXPR_ERR_SYNTAX || payload[0] > EXPR_ERR_INTERNAL ||
            (length == 2 && payload[1] >= PACKET_MAX_PAYLOAD_SIZE)) {
            return PACKET_ERR_PAYLOAD_FORMAT;
        }
    }
    return PACKET_OK;
}

packet_status_t packet_encode(const packet_t *packet, uint8_t *output,
                              size_t output_capacity, size_t *output_length)
{
    if (!output_length) {
        return PACKET_ERR_NULL_ARGUMENT;
    }
    *output_length = 0;
    if (!packet || !output) {
        return PACKET_ERR_NULL_ARGUMENT;
    }

    packet_status_t status = validate_packet(packet->version, packet->message_type,
                                             packet->payload_length, packet->payload,
                                             packet->payload_length);
    if (status != PACKET_OK) {
        return status;
    }
    const size_t wire_size = PACKET_MIN_WIRE_SIZE + packet->payload_length;
    if (output_capacity < wire_size) {
        return PACKET_ERR_BUFFER_TOO_SMALL;
    }

    uint8_t raw[PACKET_MAX_DECODED_SIZE];
    raw[0] = packet->version;
    raw[1] = packet->message_type;
    raw[2] = (uint8_t)(packet->session_id >> 24);
    raw[3] = (uint8_t)(packet->session_id >> 16);
    raw[4] = (uint8_t)(packet->session_id >> 8);
    raw[5] = (uint8_t)packet->session_id;
    raw[6] = (uint8_t)(packet->request_id >> 8);
    raw[7] = (uint8_t)packet->request_id;
    raw[8] = packet->payload_length;
    memcpy(raw + PACKET_HEADER_SIZE, packet->payload, packet->payload_length);

    const size_t protected_size = PACKET_HEADER_SIZE + packet->payload_length;
    uint16_t crc = crc16_compute(raw, protected_size);
    raw[protected_size] = (uint8_t)(crc >> 8);
    raw[protected_size + 1] = (uint8_t)crc;

    size_t encoded_size;
    if (cobs_encode(raw, protected_size + PACKET_CRC_SIZE, output,
                    wire_size - 1, &encoded_size) != COBS_OK) {
        return PACKET_ERR_COBS;
    }
    output[encoded_size] = PACKET_DELIMITER;
    *output_length = encoded_size + 1;
    return PACKET_OK;
}

packet_status_t packet_decode(const uint8_t *encoded_frame, size_t frame_length,
                              packet_t *packet)
{
    if (!encoded_frame || !packet) {
        return PACKET_ERR_NULL_ARGUMENT;
    }
    if (frame_length < PACKET_MIN_ENCODED_SIZE || frame_length > PACKET_MAX_ENCODED_SIZE) {
        return PACKET_ERR_FRAME_LENGTH;
    }

    uint8_t raw[PACKET_MAX_DECODED_SIZE];
    size_t decoded_length;
    cobs_status_t result = cobs_decode(encoded_frame, frame_length, raw,
                                       sizeof raw, &decoded_length);
    if (result == COBS_ERR_BUFFER_TOO_SMALL) {
        return PACKET_ERR_FRAME_LENGTH;
    }
    if (result != COBS_OK) {
        return PACKET_ERR_COBS;
    }
    if (decoded_length < PACKET_MIN_DECODED_SIZE || decoded_length > sizeof raw) {
        return PACKET_ERR_FRAME_LENGTH;
    }

    /* Only the measured length can locate the trailer before verification. */
    const size_t protected_length = decoded_length - PACKET_CRC_SIZE;
    uint16_t received_crc = (uint16_t)(((uint32_t)raw[protected_length] << 8) |
                                       (uint32_t)raw[protected_length + 1]);
    if (received_crc != crc16_compute(raw, protected_length)) {
        return PACKET_ERR_CRC;
    }

    const uint8_t *payload = raw + PACKET_HEADER_SIZE;
    const size_t length = protected_length - PACKET_HEADER_SIZE;
    packet_status_t status = validate_packet(raw[0], raw[1], raw[8], payload, length);
    if (status != PACKET_OK) {
        return status;
    }

    /* All rejection paths precede the first write to caller storage. */
    packet->version = raw[0];
    packet->message_type = raw[1];
    packet->session_id = ((uint32_t)raw[2] << 24) | ((uint32_t)raw[3] << 16) |
                         ((uint32_t)raw[4] << 8) | (uint32_t)raw[5];
    packet->request_id = (uint16_t)(((uint32_t)raw[6] << 8) | (uint32_t)raw[7]);
    packet->payload_length = raw[8];
    memcpy(packet->payload, payload, length);
    memset(packet->payload + length, 0, sizeof packet->payload - length);
    return PACKET_OK;
}
