#include "packet_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int contract_tests(void)
{
    uint8_t byte = 1;
    uint8_t out = 0;
    size_t length = 99;
    if (cobs_encode(NULL, 0, &out, 1, &length) != COBS_OK ||
        length != 1 || out != 1) {
        return 1;
    }

    for (int decode = 0; decode <= 1; ++decode) {
        const uint8_t *input = &byte;
        for (int missing = 0; missing < 3; ++missing) {
            length = 99;
            cobs_status_t status = (decode ? cobs_decode : cobs_encode)(
                missing == 0 ? NULL : input, 1, missing == 1 ? NULL : &out,
                1, missing == 2 ? NULL : &length);
            if (status != COBS_ERR_NULL_ARGUMENT || (missing != 2 && length != 0)) {
                return 1;
            }
        }
    }
    length = 99;
    if (cobs_decode(NULL, 0, &out, 0, &length) != COBS_ERR_NULL_ARGUMENT || length != 0) {
        return 1;
    }
    puts("8 pointer contract cases passed");
    return 0;
}

/* One request per line: E or D, decimal capacity, then hex bytes. */
static int run_bridge(void)
{
    static const char *const names[] = {
        "COBS_OK", "COBS_ERR_NULL_ARGUMENT", "COBS_ERR_BUFFER_TOO_SMALL",
        "COBS_ERR_INVALID_ENCODING"
    };
    char line[8192];
    uint8_t original[4096];
    uint8_t guarded[4098];
    while (fgets(line, sizeof line, stdin)) {
        char op;
        unsigned int capacity;
        int offset;
        if (sscanf(line, "%c %4u %n", &op, &capacity, &offset) != 2 ||
            (op != 'E' && op != 'D') || capacity > sizeof guarded - 2) {
            return 1;
        }
        size_t count = 0;
        char *cursor = line + offset;
        while (*cursor) {
            unsigned int byte;
            if (sscanf(cursor, "%2x %n", &byte, &offset) != 1 ||
                byte > 255 || count == sizeof original) {
                return 1;
            }
            original[count++] = (uint8_t)byte;
            cursor += offset;
        }

        /* Exact input allocation exposes overreads to ASan. */
        uint8_t *input = malloc(count ? count : 1);
        if (!input) {
            return 1;
        }
        memcpy(input, original, count);
        memset(guarded, 0xA5, sizeof guarded);
        size_t length = SIZE_MAX;
        cobs_status_t status = (op == 'E' ? cobs_encode : cobs_decode)(
            input, count, guarded + 1, capacity, &length);
        int modified = memcmp(input, original, count);
        free(input);
        if (modified || guarded[0] != 0xA5 || guarded[capacity + 1] != 0xA5 ||
            length > capacity || (status != COBS_OK && length != 0) ||
            (unsigned int)status > COBS_ERR_INVALID_ENCODING) {
            fprintf(stderr, "Buffer, status or length contract violated\n");
            return 1;
        }
        printf("%s %zu", names[status], length);
        for (size_t i = 0; i < length; ++i) {
            printf(" %02X", (unsigned int)guarded[i + 1]);
        }
        putchar('\n');
    }
    return ferror(stdin) ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--hex") == 0) {
        return run_bridge();
    }
    return contract_tests();
}
