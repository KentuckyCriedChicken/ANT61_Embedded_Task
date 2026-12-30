#include "packet_internal.h"

#define CRC16_POLYNOMIAL 0x1021u
#define CRC16_INITIAL    0xFFFFu

uint16_t crc16_compute(const uint8_t *data, size_t length)
{
    uint16_t crc = CRC16_INITIAL;

    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((unsigned int)data[i] << 8);
        for (unsigned int bit = 0; bit < 8; ++bit) {
            unsigned int shifted = (unsigned int)crc << 1;
            if ((crc & 0x8000u) != 0u) {
                shifted ^= CRC16_POLYNOMIAL;
            }
            crc = (uint16_t)shifted;
        }
    }
    return crc;
}
