#include "packet_handling.h"

#include <stdio.h>
#include <string.h>

static int contract_tests(void)
{
    packet_t packet = {.version = PACKET_VERSION, .message_type = PACKET_HELLO};
    uint8_t output[PACKET_MAX_WIRE_SIZE];
    size_t length = SIZE_MAX;
    if (packet_encode(NULL, output, sizeof output, &length) != PACKET_ERR_NULL_ARGUMENT ||
        length != 0) {
        return 1;
    }
    length = SIZE_MAX;
    if (packet_encode(&packet, NULL, sizeof output, &length) != PACKET_ERR_NULL_ARGUMENT ||
        length != 0 || packet_encode(&packet, output, sizeof output, NULL) != PACKET_ERR_NULL_ARGUMENT) {
        return 1;
    }
    puts("3 null argument cases passed");
    return 0;
}

/* Decimal capacity, hex version/type/session/request, decimal length, hex payload. */
static int run_bridge(void)
{
    static const char *const names[] = {
        "PACKET_OK", "PACKET_ERR_NULL_ARGUMENT", "PACKET_ERR_BUFFER_TOO_SMALL",
        "PACKET_ERR_FRAME_LENGTH", "PACKET_ERR_COBS", "PACKET_ERR_CRC",
        "PACKET_ERR_VERSION", "PACKET_ERR_MESSAGE_TYPE", "PACKET_ERR_PAYLOAD_LENGTH",
        "PACKET_ERR_PAYLOAD_FORMAT"
    };
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        unsigned int capacity, version, type, session, request, declared;
        int offset;
        if (sscanf(line, "%3u %2x %2x %8x %4x %3u %n", &capacity, &version, &type,
                   &session, &request, &declared, &offset) != 6 ||
            capacity > PACKET_RECOMMENDED_BUFFER_SIZE || declared > UINT8_MAX) {
            return 1;
        }
        packet_t packet = {
            .version = (uint8_t)version, .message_type = (uint8_t)type,
            .session_id = session, .request_id = (uint16_t)request,
            .payload_length = (uint8_t)declared
        };
        if (declared <= sizeof packet.payload) {
            if (strcspn(line + offset, "\r\n") != 2 * declared) {
                return 1;
            }
            for (size_t i = 0; i < declared; ++i) {
                unsigned int byte;
                if (sscanf(line + offset + 2 * i, "%2x", &byte) != 1) {
                    return 1;
                }
                packet.payload[i] = (uint8_t)byte;
            }
        }

        /* Repeat identical calls, then poison unused payload storage. */
        uint8_t first[PACKET_RECOMMENDED_BUFFER_SIZE];
        size_t first_length = 0;
        packet_status_t first_status = PACKET_OK;
        for (int pass = 0; pass < 3; ++pass) {
            if (pass == 2 && declared < sizeof packet.payload) {
                memset(packet.payload + declared, 0xCC, sizeof packet.payload - declared);
            }
            unsigned char snapshot[sizeof packet];
            memcpy(snapshot, &packet, sizeof packet);
            uint8_t guarded[PACKET_RECOMMENDED_BUFFER_SIZE + 2];
            memset(guarded, 0xA5, sizeof guarded);
            size_t length = SIZE_MAX;
            packet_status_t status = packet_encode(&packet, guarded + 1, capacity, &length);
            if (memcmp(snapshot, &packet, sizeof packet) || guarded[0] != 0xA5 ||
                guarded[capacity + 1] != 0xA5 || length > capacity ||
                (status != PACKET_OK && length != 0) ||
                (unsigned int)status > PACKET_ERR_PAYLOAD_FORMAT) {
                fprintf(stderr, "Memory or length contract failed for %s", line);
                return 1;
            }
            if (pass == 0) {
                first_status = status;
                first_length = length;
                memcpy(first, guarded + 1, length);
            } else if (status != first_status || length != first_length ||
                       memcmp(first, guarded + 1, length)) {
                fprintf(stderr, "Inconsistent encoding for %s", line);
                return 1;
            }
        }
        printf("%s %zu", names[first_status], first_length);
        for (size_t i = 0; i < first_length; ++i) {
            printf(" %02X", (unsigned int)first[i]);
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
