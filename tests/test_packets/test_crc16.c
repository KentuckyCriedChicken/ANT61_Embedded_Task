#include "packet_internal.h"

#include <stdio.h>
#include <string.h>

/* The reference runner sends one hex string per line, including empty lines. */
static int run_bridge(void)
{
    char line[1024];
    uint8_t data[512];
    while (fgets(line, sizeof line, stdin) != NULL) {
        size_t digits = strcspn(line, "\r\n");
        if (line[digits] == '\0' || digits % 2 != 0 ||
            strspn(line, "0123456789abcdef") != digits) {
            return 1;
        }
        for (size_t i = 0; i < digits / 2; ++i) {
            unsigned int byte;
            if (sscanf(line + 2 * i, "%2x", &byte) != 1) {
                return 1;
            }
            data[i] = (uint8_t)byte;
        }
        printf("%04x\n", (unsigned int)crc16_compute(data, digits / 2));
    }
    return ferror(stdin) ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--hex") == 0) {
        return run_bridge();
    }
    uint8_t data[137];
    uint8_t original[sizeof data];
    for (size_t i = 0; i < sizeof data; ++i) {
        data[i] = (uint8_t)i;
    }
    memcpy(original, data, sizeof data);
    if (crc16_compute(NULL, 0) != 0xFFFFu) {
        fprintf(stderr, "CRC-003 failed\n");
        return 1;
    }
    uint16_t first = crc16_compute(data, sizeof data);
    if (crc16_compute(data, sizeof data) != first) {
        fprintf(stderr, "CRC-010 failed\n");
        return 1;
    }
    if (memcmp(original, data, sizeof data) != 0) {
        fprintf(stderr, "CRC-015 failed\n");
        return 1;
    }
    puts("CRC-003, CRC-010, CRC-015 passed");
    return 0;
}
