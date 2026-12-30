#include "packet_internal.h"

cobs_status_t cobs_encode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length)
{
    if (!output_length) {
        return COBS_ERR_NULL_ARGUMENT;
    }
    *output_length = 0;
    if (!output || (!input && input_length != 0)) {
        return COBS_ERR_NULL_ARGUMENT;
    }
    if (output_capacity == 0) {
        return COBS_ERR_BUFFER_TOO_SMALL;
    }

    size_t code_index = 0;
    size_t written = 1;  /* Reserve the first code byte. */
    uint8_t code = 1;
    for (size_t i = 0; i < input_length; ++i) {
        if (input[i] != 0) {
            if (written == output_capacity) {
                return COBS_ERR_BUFFER_TOO_SMALL;
            }
            output[written++] = input[i];
            ++code;
            if (code != 0xFF || i + 1 == input_length) {
                continue;
            }
        }
        /* A zero or a full nonterminal block starts another code. */
        output[code_index] = code;
        if (written == output_capacity) {
            return COBS_ERR_BUFFER_TOO_SMALL;
        }
        code_index = written++;
        code = 1;
    }
    output[code_index] = code;
    *output_length = written;
    return COBS_OK;
}

cobs_status_t cobs_decode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length)
{
    if (!output_length) {
        return COBS_ERR_NULL_ARGUMENT;
    }
    *output_length = 0;
    if (!input || !output) {
        return COBS_ERR_NULL_ARGUMENT;
    }
    if (input_length == 0) {
        return COBS_ERR_INVALID_ENCODING;
    }

    size_t read = 0;
    size_t written = 0;
    while (read < input_length) {
        uint8_t code = input[read++];
        if (code == 0 || code - 1u > input_length - read) {
            return COBS_ERR_INVALID_ENCODING;
        }
        for (unsigned int i = 1; i < code; ++i) {
            if (input[read] == 0) {
                return COBS_ERR_INVALID_ENCODING;
            }
            if (written == output_capacity) {
                return COBS_ERR_BUFFER_TOO_SMALL;
            }
            output[written++] = input[read++];
        }
        if (code != 0xFF && read < input_length) {
            if (written == output_capacity) {
                return COBS_ERR_BUFFER_TOO_SMALL;
            }
            output[written++] = 0;
        }
    }
    *output_length = written;
    return COBS_OK;
}
