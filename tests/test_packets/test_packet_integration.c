#include "packet_handling.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Integration check failed at line %d: %s\n", __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

typedef struct {
    uint32_t left;
    packet_t value;
    uint32_t right;
} guarded_packet_t;

typedef struct {
    uint8_t wire[PACKET_RECOMMENDED_BUFFER_SIZE + 2];
    guarded_packet_t decoded;
} workspace_t;

static bool equal_packet(const packet_t *a, const packet_t *b)
{
    return a->version == b->version && a->message_type == b->message_type &&
           a->session_id == b->session_id && a->request_id == b->request_id &&
           a->payload_length == b->payload_length &&
           memcmp(a->payload, b->payload, a->payload_length) == 0;
}

static packet_status_t encode(workspace_t *work, const packet_t *input,
                              size_t capacity, size_t *length)
{
    unsigned char before[sizeof *input];
    memcpy(before, input, sizeof before);
    CHECK(capacity <= PACKET_RECOMMENDED_BUFFER_SIZE);
    memset(work->wire, 0xA5, sizeof work->wire);
    *length = SIZE_MAX;
    packet_status_t status = packet_encode(input, work->wire + 1, capacity, length);
    CHECK(memcmp(before, input, sizeof before) == 0);
    CHECK(work->wire[0] == 0xA5 && work->wire[capacity + 1] == 0xA5);
    if (status == PACKET_OK) {
        CHECK(*length == (size_t)input->payload_length + 13 && *length <= capacity);
        CHECK(work->wire[*length] == 0 && !memchr(work->wire + 1, 0, *length - 1));
    } else {
        CHECK(*length == 0);
    }
    return status;
}

static packet_status_t decode(workspace_t *work, size_t size)
{
    uint8_t original[sizeof work->wire];
    packet_t *out = &work->decoded.value;
    unsigned char before[sizeof *out];
    memcpy(original, work->wire, sizeof original);
    memcpy(before, out, sizeof before);
    packet_status_t status = packet_decode(work->wire + 1, size, out);
    CHECK(memcmp(original, work->wire, sizeof original) == 0);
    CHECK(work->decoded.left == 0xA5A5A5A5u && work->decoded.right == 0xA5A5A5A5u);
    if (status != PACKET_OK) {
        CHECK(memcmp(before, out, sizeof before) == 0);
    } else {
        CHECK(out->payload_length <= sizeof out->payload);
        for (size_t i = out->payload_length; i < sizeof out->payload; ++i) {
            CHECK(out->payload[i] == 0);
        }
    }
    return status;
}

static size_t round_trip(workspace_t *work, const packet_t *packet)
{
    size_t length;
    const size_t exact = packet->payload_length + PACKET_MIN_WIRE_SIZE;
    CHECK(encode(work, packet, exact, &length) == PACKET_OK);
    uint8_t canonical[PACKET_MAX_WIRE_SIZE];
    memcpy(canonical, work->wire + 1, length);
    CHECK(decode(work, length - 1) == PACKET_OK);
    CHECK(equal_packet(packet, &work->decoded.value));

    /* The original has a poisoned tail and the reconstructed one has zeros. */
    CHECK(encode(work, &work->decoded.value, PACKET_RECOMMENDED_BUFFER_SIZE, &length)
          == PACKET_OK);
    CHECK(length == exact && memcmp(canonical, work->wire + 1, length) == 0);
    return length;
}

static void print_hex(const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; ++i) {
        printf("%02X", (unsigned int)data[i]);
    }
}

static size_t parse_hex(const char *hex, uint8_t *data, size_t capacity)
{
    size_t digits = strcspn(hex, "\r\n");
    CHECK(digits % 2 == 0 && digits / 2 <= capacity);
    CHECK(strspn(hex, "0123456789abcdefABCDEF") == digits);
    for (size_t i = 0; i < digits / 2; ++i) {
        unsigned int byte;
        CHECK(sscanf(hex + 2 * i, "%2x", &byte) == 1);
        data[i] = (uint8_t)byte;
    }
    return digits / 2;
}

/* D receives delimiter-free bytes. E and R receive capacity and packet fields. */
static void bridge(workspace_t *work)
{
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        if (line[0] == 'D') {
            size_t n = parse_hex(line + 1, work->wire + 1, PACKET_RECOMMENDED_BUFFER_SIZE);
            packet_status_t status = decode(work, n);
            printf("%d", (int)status);
            if (status == PACKET_OK) {
                const packet_t *p = &work->decoded.value;
                printf(" %u %u %lu %u %u ", (unsigned int)p->version,
                       (unsigned int)p->message_type, (unsigned long)p->session_id,
                       (unsigned int)p->request_id, (unsigned int)p->payload_length);
                print_hex(p->payload, p->payload_length);
            }
        } else {
            CHECK(line[0] == 'R' || line[0] == 'E');
            unsigned int capacity, version, type, session, request;
            int offset;
            CHECK(sscanf(line + 1, "%3u %2x %2x %8x %4x %n",
                         &capacity, &version, &type, &session, &request, &offset) == 5);
            guarded_packet_t source;
            memset(&source, 0xA5, sizeof source);
            packet_t *p = &source.value;
            p->version = (uint8_t)version;
            p->message_type = (uint8_t)type;
            p->session_id = session;
            p->request_id = (uint16_t)request;
            p->payload_length = (uint8_t)parse_hex(line + 1 + offset, p->payload,
                                                   sizeof p->payload);
            size_t length;
            if (line[0] == 'R') {
                length = round_trip(work, p);
                printf("0 ");
            } else {
                unsigned char before[sizeof work->decoded];
                memcpy(before, &work->decoded, sizeof before);
                packet_status_t status = encode(work, p, capacity, &length);
                CHECK(memcmp(before, &work->decoded, sizeof before) == 0);
                printf("%d ", (int)status);
            }
            CHECK(source.left == 0xA5A5A5A5u && source.right == 0xA5A5A5A5u);
            print_hex(work->wire + 1, length);
        }
        putchar('\n');
    }
    CHECK(!ferror(stdin));
}

static void demonstrate(workspace_t *work)
{
    static const uint8_t expected[] = {
        7, 1, 0x10, 0x12, 0x34, 0x56, 0x78, 8, 1, 3, 0x35, 0x2B, 0x33, 0x6F, 0xD7, 0
    };
    packet_t p = {.version = 1, .message_type = PACKET_EXPR_REQUEST,
                  .session_id = 0x12345678, .request_id = 1,
                  .payload_length = 3, .payload = "5+3"};
    size_t length = round_trip(work, &p);
    CHECK(length == sizeof expected && !memcmp(work->wire + 1, expected, length));
    printf("Wire (%zu) ", length);
    print_hex(work->wire + 1, length);
    packet_t *out = &work->decoded.value;
    printf("\nDecoded %02X %02X %08lX %04X %u\n", (unsigned int)out->version,
           (unsigned int)out->message_type, (unsigned long)out->session_id,
           (unsigned int)out->request_id, (unsigned int)out->payload_length);
    printf("1 PACKET_OK %.*s\n", (int)out->payload_length, (char *)out->payload);
    work->wire[13] ^= 4;  /* Change ASCII 3 to 7 while retaining the original CRC. */
    CHECK(decode(work, length - 1) == PACKET_ERR_CRC);
    printf("2 PACKET_ERR_CRC %.*s unchanged\n", (int)out->payload_length, (char *)out->payload);
    p.payload_length = 4;
    memcpy(p.payload, "10/2", 4);
    round_trip(work, &p);
    printf("3 PACKET_OK %.*s\n", (int)out->payload_length, (char *)out->payload);

    p.payload_length = PACKET_MAX_PAYLOAD_SIZE;
    memset(p.payload, 'x', sizeof p.payload);
    length = round_trip(work, &p);
    CHECK(length == 141);
    printf("Maximum payload %u, wire %zu\n", (unsigned int)p.payload_length, length);
    static const uint8_t types[] = {PACKET_HELLO, PACKET_HELLO_ACK, PACKET_EXPR_REQUEST,
        PACKET_EXPR_RESULT, PACKET_EXPR_ERROR, PACKET_BUSY, PACKET_PROTOCOL_ERROR};
    for (size_t i = 0; i < sizeof types; ++i) {
        p.message_type = types[i];
        p.payload_length = 0;
        if (p.message_type == PACKET_EXPR_REQUEST) {
            p.payload_length = 1;
            p.payload[0] = '5';
        } else if (p.message_type == PACKET_EXPR_RESULT) {
            p.payload_length = 8;
            memset(p.payload, 0, 8);
        } else if (p.message_type == PACKET_EXPR_ERROR || p.message_type == PACKET_PROTOCOL_ERROR) {
            p.payload_length = 1;
            p.payload[0] = 1;
        }
        round_trip(work, &p);
    }
    puts("7/7 PASS HELLO HELLO_ACK EXPR_REQUEST EXPR_RESULT EXPR_ERROR BUSY PROTOCOL_ERROR");
}

int main(int argc, char **argv)
{
    workspace_t work;
    memset(&work, 0xA5, sizeof work);
    if (argc == 2 && strcmp(argv[1], "--bridge") == 0) {
        bridge(&work);
    } else {
        demonstrate(&work);
    }
    return 0;
}
