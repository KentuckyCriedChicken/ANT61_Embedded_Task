/* Windows host benchmark. Separate translation units, no LTO. */
#include "packet_internal.h"
#include "packet_handling.h"
/* Windows x64 ABI: both Kernel32 calls write a signed 64-bit LARGE_INTEGER. */
__declspec(dllimport) int __stdcall QueryPerformanceCounter(int64_t *);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(int64_t *);
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum operation { CRC, STUFF, UNSTUFF, ENCODE, DECODE, ROUND };
static const char *const names[] = {"CRC", "COBS-encode", "COBS-decode", "packet-encode", "packet-decode", "round-trip"};

static long long ticks(void)
{
    int64_t t;
    if (!QueryPerformanceCounter(&t)) exit(1);
    return t;
}

static int compare(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void measure(enum operation op, size_t n, int zeros, double frequency)
{
    uint8_t data[160], expected[160], result[160];
    packet_t p = {.version = 1, .session_id = 0x12345678, .request_id = 1};
    packet_t decoded = {0};
    for (size_t i = 0; i < sizeof data; ++i)
        data[i] = (zeros && i % 5 == 0) ? 0 : (uint8_t)(1 + i);
    size_t expected_len = 0, len = 0;
    uint16_t check = crc16_compute(data, n), crc = 0;
    if (op == STUFF || op == UNSTUFF) {
        if (cobs_encode(data, n, expected, sizeof expected, &expected_len)) exit(1);
    } else if (op >= ENCODE) {
        p.message_type = n ? PACKET_EXPR_REQUEST : PACKET_HELLO;
        p.payload_length = (uint8_t)n;
        memset(p.payload, 'x', n);
        if (packet_encode(&p, expected, sizeof expected, &expected_len)) exit(1);
    }

    double samples[100], total = 0;
    /* Ten warm-up batches, then 100 timed batches of 100 operations. */
    for (int batch = -10; batch < 100; ++batch) {
        unsigned int errors = 0;
        long long start = ticks();
        for (int i = 0; i < 100; ++i) {
            switch (op) {
            case CRC: crc = crc16_compute(data, n); break;
            case STUFF: errors |= (unsigned)cobs_encode(data, n, result, sizeof result, &len); break;
            case UNSTUFF: errors |= (unsigned)cobs_decode(expected, expected_len, result, sizeof result, &len); break;
            case ENCODE: errors |= (unsigned)packet_encode(&p, result, sizeof result, &len); break;
            case DECODE: errors |= (unsigned)packet_decode(expected, expected_len - 1, &decoded); break;
            case ROUND:
                errors |= (unsigned)packet_encode(&p, result, sizeof result, &len);
                if (!errors) errors |= (unsigned)packet_decode(result, len - 1, &decoded);
                break;
            }
        }
        long long elapsed = ticks() - start;
        if (errors || (op == CRC && crc != check)) exit(1);
        if ((op == STUFF || op == ENCODE || op == ROUND) &&
            (len != expected_len || memcmp(result, expected, len))) exit(1);
        if (op == UNSTUFF && (len != n || memcmp(result, data, n))) exit(1);
        if ((op == DECODE || op == ROUND) &&
            (decoded.version != p.version || decoded.message_type != p.message_type ||
             decoded.session_id != p.session_id || decoded.request_id != p.request_id ||
             decoded.payload_length != n || memcmp(decoded.payload, p.payload, n))) exit(1);
        if (batch >= 0) {
            samples[batch] = (double)elapsed * 1e9 / frequency / 100;
            total += samples[batch];
        }
    }
    qsort(samples, 100, sizeof samples[0], compare);
    printf("%-14s %3zu %-7s %7.0f %7.0f %7.0f %7.0f %7.0f\n", names[op], n,
           (op == STUFF || op == UNSTUFF) ? (zeros ? "zeros" : "nonzero") : "-",
           total / 100, (samples[49] + samples[50]) / 2, samples[94], samples[0], samples[99]);
}

int main(void)
{
    int64_t freq;
    if (!QueryPerformanceFrequency(&freq)) return 1;
    long long start = ticks();
    for (int i = 0; i < 10000; ++i) (void)ticks();
    double f = (double)freq;
    printf("QPC %.0f Hz, tick %.0f ns, consecutive timer reads %.0f ns/read\n",
           f, 1e9 / f, (double)(ticks() - start) * 1e9 / f / 10000);
    printf("Host packet size %zu alignment %zu offsets %zu %zu %zu %zu %zu %zu\n",
           sizeof(packet_t), _Alignof(packet_t), offsetof(packet_t, version),
           offsetof(packet_t, message_type), offsetof(packet_t, session_id),
           offsetof(packet_t, request_id), offsetof(packet_t, payload_length), offsetof(packet_t, payload));
    puts("operation      size pattern mean_ns median_ns p95_ns min_ns max_ns");
    const size_t crc_sizes[] = {9,32,64,137}, raw_sizes[] = {11,32,64,139}, payloads[] = {1,32,64,128};
    for (size_t i = 0; i < 4; ++i) {
        measure(CRC, crc_sizes[i], 0, f);
        for (int z = 0; z <= 1; ++z) {
            measure(STUFF, raw_sizes[i], z, f);
            measure(UNSTUFF, raw_sizes[i], z, f);
        }
        measure(ENCODE, payloads[i], 0, f);
        measure(DECODE, payloads[i], 0, f);
    }
    measure(ROUND, 0, 0, f);
    measure(ROUND, 32, 0, f);
    measure(ROUND, 128, 0, f);
    return 0;
}
