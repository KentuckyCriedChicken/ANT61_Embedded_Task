#include "packet_handling.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int contract_tests(void)
{
    uint8_t input[PACKET_MIN_ENCODED_SIZE] = {0};
    packet_t packet;
    unsigned char before[sizeof packet];
    memset(&packet, 0xCC, sizeof packet);
    memcpy(before, &packet, sizeof packet);
    if (packet_decode(NULL, 0, &packet) != PACKET_ERR_NULL_ARGUMENT ||
        memcmp(before, &packet, sizeof packet) ||
        packet_decode(input, sizeof input, NULL) != PACKET_ERR_NULL_ARGUMENT) {
        return 1;
    }
    puts("2 null argument cases passed");
    return 0;
}

/* Each input line is one delimiter-free hex frame. Reuse the same destination. */
static int run_bridge(void)
{
    static const char *const names[] = {
        "PACKET_OK", "PACKET_ERR_NULL_ARGUMENT", "PACKET_ERR_BUFFER_TOO_SMALL",
        "PACKET_ERR_FRAME_LENGTH", "PACKET_ERR_COBS", "PACKET_ERR_CRC",
        "PACKET_ERR_VERSION", "PACKET_ERR_MESSAGE_TYPE", "PACKET_ERR_PAYLOAD_LENGTH",
        "PACKET_ERR_PAYLOAD_FORMAT"
    };
    struct {
        uint32_t left;
        packet_t packet;
        uint32_t right;
    } guarded;
    memset(&guarded, 0xA5, sizeof guarded);
    packet_t *packet = &guarded.packet;
    char line[1024];
    while (fgets(line, sizeof line, stdin)) {
        uint8_t input[514];
        memset(input, 0xCC, sizeof input);
        size_t digits = strcspn(line, "\r\n");
        if (!line[digits] || digits % 2 || strspn(line, "0123456789abcdefABCDEF") != digits) {
            return 1;
        }
        for (size_t i = 0; i < digits / 2; ++i) {
            unsigned int byte;
            if (sscanf(line + 2 * i, "%2x", &byte) != 1) {
                return 1;
            }
            input[i + 1] = (uint8_t)byte;
        }
        unsigned char original[sizeof input];
        unsigned char before[sizeof *packet];
        memcpy(original, input, sizeof input);
        memcpy(before, packet, sizeof *packet);
        packet_status_t status = packet_decode(input + 1, digits / 2, packet);
        if (memcmp(original, input, sizeof input) || guarded.left != 0xA5A5A5A5u ||
            guarded.right != 0xA5A5A5A5u || (unsigned int)status > PACKET_ERR_PAYLOAD_FORMAT) {
            fprintf(stderr, "Input, guard or status violation\n");
            return 1;
        }
        if (status != PACKET_OK) {
            if (memcmp(before, packet, sizeof *packet)) {
                fprintf(stderr, "Failure changed the destination\n");
                return 1;
            }
            printf("%s unchanged\n", names[status]);
            continue;
        }
        if (packet->payload_length > sizeof packet->payload) {
            return 1;
        }
        for (size_t i = packet->payload_length; i < sizeof packet->payload; ++i) {
            if (packet->payload[i] != 0) {
                fprintf(stderr, "Uncleared payload tail\n");
                return 1;
            }
        }
        printf("PACKET_OK %02X %02X %08" PRIX32 " %04X %u",
               (unsigned int)packet->version, (unsigned int)packet->message_type,
               packet->session_id, (unsigned int)packet->request_id,
               (unsigned int)packet->payload_length);
        for (size_t i = 0; i < packet->payload_length; ++i) {
            printf(" %02X", (unsigned int)packet->payload[i]);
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
