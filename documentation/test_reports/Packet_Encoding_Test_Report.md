# Step 3.1.4 — Packet encoding verification

**26 December 2026 · All 30 criteria passed. Ready for human review.** Both host configurations passed all six CTest suites. The ESP32-S3 compiler linked the encoder, CRC and COBS sources into an isolated ELF. Target runtime remains untested.

## Five-minute personal check

Open PowerShell and paste this block. It uses the existing Temp directories. If they have been cleared, restore the compiler using the [CRC report](CRC16_Test_Report.md) and run the build commands below first.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
ctest --test-dir "$env:TEMP\ant61-encode-release" --output-on-failure
ctest --test-dir "$env:TEMP\ant61-encode-san" --output-on-failure
$exe = "$env:TEMP\ant61-encode-release\test_packet_encode.exe"
'160 01 10 12345678 0001 3 352B33' | & $exe --hex
'160 01 10 12345678 0001 129' | & $exe --hex
'15 01 10 12345678 0001 3 352B33' | & $exe --hex
'160 01 10 12345678 0001 3 352F30' | & $exe --hex
```

Expect two summaries showing `100% tests passed, 0 tests failed out of 6`. The test-only bridge takes decimal capacity, hex version, type, session and request IDs, decimal payload length and contiguous hex payload. For oversized lengths it constructs an invalid declaration without copying any extra bytes. The four observed replies follow in order for 5+3, length 129, capacity 15 and 5/0.

```text
PACKET_OK 16 07 01 10 12 34 56 78 08 01 03 35 2B 33 6F D7 00
PACKET_ERR_PAYLOAD_LENGTH 0
PACKET_ERR_BUFFER_TOO_SMALL 0
PACKET_OK 16 07 01 10 12 34 56 78 08 01 03 35 2F 30 93 70 00
```

Capture both six-suite summaries with the directory names visible, then the four commands with their replies. Division by zero is a mathematical question for the future parser. Its ASCII representation passes packet validation.

## Wire format and known vector

The table describes decoded bytes. Multibyte fields use most significant byte first. Explicit extraction avoids transmitting native structure padding or host byte order.

| Offset | Field | Bytes | 5+3 example |
| --- | --- | ---: | --- |
| 0 | Version | 1 | 01 |
| 1 | Message type | 1 | 10 |
| 2 | Session ID | 4 | 12 34 56 78 |
| 6 | Request ID | 2 | 00 01 |
| 8 | Payload length | 1 | 03 |
| 9 | Payload | n = 0–128 | 35 2B 33 |
| 9+n | CRC-16/IBM-3740 | 2 | 6F D7 |

Python calculated **0x6FD7** over the 12 protected bytes. Both implementations produced identical bytes.

```text
Protected (12)  01 10 12 34 56 78 00 01 03 35 2B 33
Decoded   (14)  01 10 12 34 56 78 00 01 03 35 2B 33 6F D7
COBS      (15)  07 01 10 12 34 56 78 08 01 03 35 2B 33 6F D7
Wire      (16)  07 01 10 12 34 56 78 08 01 03 35 2B 33 6F D7 00
```

The COBS codes 07 and 08 describe runs of six and seven literals around the zero in the request ID. The only zero on the wire is the final delimiter.

## Design and contract

The public packet_encode function reads a packet_t and writes a caller-owned frame. Packet, output and length storage must be valid and disjoint. It clears a valid length before any failure, checks version and type, validates the length before inspecting payload, checks format and preflights exactly n+13 bytes. Discard output on failure. The output length on success includes the delimiter. Unexpected COBS failure maps to PACKET_ERR_COBS.

A local 139-byte scratch array holds the nine-byte header, only the declared payload and a big-endian CRC from crc16_compute over the first 9+n bytes (maximum 137). The existing cobs_encode function writes directly to the caller buffer with one byte reserved for the delimiter. The decoded, encoded and wire lengths are n+11, n+12 and n+13. Their maxima are 139, 140 and 141. A compile-time check guards the single-byte COBS overhead assumption. The recommended caller capacity is 160. There is no heap allocation, shared scratch state or UART dependency.

Explicit lengths bound storage, COBS reserves zero for frame boundaries, and CRC enables subsequent detection of corrupted data. The design draws on the general use of length fields and frame error control in spacecraft communications. This assessment defines its own format and makes no claim about ANT61 Beacon internals. [CCSDS Space Packet Protocol §4.1.3.5](https://ccsds.org/Pubs/133x0b2e2.pdf#page=36) · [CCSDS TM Space Data Link Protocol §4.1.6](https://ccsds.org/Pubs/132x0b3.pdf#page=72)

| Type (hex) | Payload validation |
| --- | --- |
| 01 HELLO, 02 HELLO_ACK, 13 BUSY | Empty |
| 10 EXPR_REQUEST | 1–128 printable ASCII bytes, tab, CR or LF. No terminator. Mathematical syntax is deferred. |
| 11 EXPR_RESULT | Eight pre-serialized big-endian binary64 bytes. Reject an all-ones exponent using masks 7F and F0. Signed zero and subnormals are valid. |
| 12 EXPR_ERROR | Provisional codes 1–7 for syntax, unsupported token, division by zero, domain, overflow, capacity and internal error respectively. Optional position 0–127. |
| 14 PROTOCOL_ERROR | Any single byte pending registry approval |
| 20 and 21 HEALTH | Reserved. Return message-type error. |

No transaction state or direction rules apply. The production decoder is pending and has no placeholder API in this step.

## Independent verification

The [Python runner](../../tests/test_packets/test_packet_encode_reference.py) packs the header with struct.pack(">BBIHB"), calculates binascii.crc_hqx with seed 0xFFFF, appends the big-endian trailer, calls the existing independent Python COBS encoder and appends zero. It compares the entire C output, checks the delimiter and length, removes the delimiter, independently decodes COBS and unpacks the header, compares the payload and recalculates the CRC. The [C harness](../../tests/test_packets/test_packet_encode.c) calls production code three times per request, twice identically and once with unused payload bytes filled with CC when available. It snapshots the input, checks guards immediately before and after the declared output region and verifies the returned length and status. Checks remain active with NDEBUG.

Seed 0xA614 produced 1,120 distinct random packets, 160 of each supported type. Directed vectors brought the valid total to 1,543. Each was tested with exact capacity, one byte short and zero capacity. The 1,069 invalid packets used capacity 160. Unique semantic packets count the declared length and ignore unused storage and capacity.

| Count | Per configuration | Both configurations |
| --- | ---: | ---: |
| Distinct packet inputs | 2,612 | 2,612 |
| Bridge cases including capacity | 5,698 | 11,396 executions |
| Null argument cases | 3 | 6 executions |
| Encoder calls including repeats | 17,097 | 34,194 |
| CRC regression cases | 2,604 | 5,208 executions |
| COBS regression cases | 6,642 | 13,284 executions |
| All logical case executions | 14,947 | 29,894 |
| CTest suite entries executed | 6 | 12 |

The 5,701 encoder cases include the three null cases. Status, length, guards, immutability and frame comparisons are checks within cases. Counts exclude the four interactive demonstrations and target build.

## Acceptance results

| ENC | Expected | Observed | Status |
| --- | --- | --- | --- |
| 001 | Known 5+3 packet | Exact 16-byte match above | PASS |
| 002 | Version 01 | All valid headers matched | PASS |
| 003 | Correct type | All seven supported types matched | PASS |
| 004 | Big-endian session | 12 34 56 78, mixed zeros and extrema matched | PASS |
| 005 | Big-endian request | 00 01, AB 00, 0000 and FFFF matched | PASS |
| 006 | Accurate byte count | All declared valid lengths matched | PASS |
| 007 | Preserve payload | 1,543 exact recoveries including 5/0, sqrt(-4), 2+*3 and sin(5) | PASS |
| 008 | CRC over header and payload | 1,543 independent matches, 13 containing a zero CRC byte | PASS |
| 009 | Big-endian CRC | Known trailer 6F D7 and all other trailers matched | PASS |
| 010 | Correct COBS | 1,543 byte-for-byte matches | PASS |
| 011 | One final zero | All valid frames ended in 00 | PASS |
| 012 | No internal zeros | Exactly one zero per valid frame | PASS |
| 013 | Valid empty payloads | All three empty message types produced 13 bytes | PASS |
| 014 | Maximum expression | 128 bytes recovered. All lengths 1–128 exercised | PASS |
| 015 | Maximum wire length | 141 bytes | PASS |
| 016 | Reject oversize | 129 and 255 rejected for each supported type | PASS |
| 017 | Reject other versions | 255 version errors | PASS |
| 018 | Reject unknown and deferred types | 249 type errors including 20 and 21 hex | PASS |
| 019 | Validate message shape | 25 length and 540 format errors including nonfinite results. Signed zeros, subnormals and finite extrema accepted | PASS |
| 020 | Reject null pointers | Three expected errors | PASS |
| 021 | Exact capacity succeeds | 1,543 successes | PASS |
| 022 | Reject short or zero capacity | 3,086 buffer errors | PASS |
| 023 | Zero failure length | All failures with valid length pointer returned zero | PASS |
| 024 | Preserve input | All bridge snapshots and guards matched | PASS |
| 025 | At least 1,000 random valid packets | 1,120 distinct | PASS |
| 026 | Independent frame comparison | 1,543/1,543 | PASS |
| 027 | Consistent repeats | 5,698 requests stable across three passes | PASS |
| 028 | ASan and UBSan | Six sanitized suites passed, zero diagnostics | PASS |
| 029 | S3 compilation | Production source compiled and isolated ELF linked | PASS |
| 030 | CRC and COBS regressions | Four regression suites passed in each build | PASS |

Format failures comprise 158 invalid expression bytes, 249 undefined error codes, 128 invalid positions and five nonfinite binary64 patterns. All 256 protocol-error values were accepted.

## Environment and reproduction

Windows x64, LLVM-MinGW 20261215 UCRT, Clang 23.1.8, CMake and CTest 4.0.3, Ninja 1.12.1, Python 3.14.7, ESP-IDF 6.1 toolchain Xtensa GCC 15.2.0 (esp-15.2.0_20251204). Both host builds used Release (-O3 -DNDEBUG). The encoder target used -Wall -Wextra -Wconversion -Wpedantic -Werror. The combined sanitizer executable imported the ASan runtime and UBSan abort handlers.

Run in PowerShell at the repository root.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-encode-$mode"
    $flags = if ($mode -eq 'san') {'-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'} else {''}
    cmake -S tests/test_packets -B $dir -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$flags"
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    cmake --build $dir
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    ctest --test-dir $dir -V
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
}

$bin = 'C:\Espressif\tools\xtensa-esp-elf\esp-15.2.0_20251204\xtensa-esp-elf\bin'
$src = 'components/packet_handling'
& "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 -Os -Wall -Wextra -Wconversion -Werror "-I$src/include" "$src/packet_handling.c" "$src/crc16.c" "$src/cobs.c" -nostartfiles "-Wl,-e,packet_encode" -o "$env:TEMP\ant61-encoder.elf"
if ($LASTEXITCODE) {exit $LASTEXITCODE}
& "$bin\xtensa-esp-elf-nm.exe" "$env:TEMP\ant61-encoder.elf" | Select-String 'packet_encode|crc16_compute|cobs_encode| U '
```

Observed target symbols:

```text
004001fc T cobs_encode
004001c4 T crc16_compute
0040005c T packet_encode
```

The link used packet_encode as the ELF entry solely to check target symbol resolution without startup code. The ELF is unsuitable for flashing. Full firmware linking, target runtime and physical testing were **NOT RUN** because this step isolates the encoder. Session management, parser behavior and UART integration remain pending.

## Issues and retest

The initial component edit encountered an updated source list. Re-reading it showed the encoder already registered. The final configuration exports the public include directory and lists each source once. Both host builds and the separate direct target link passed. ESP-IDF project-level component discovery remains untested. The earlier sandbox Ninja stall was avoided by running the builds in the approved host environment. No encoder test failures required corrective changes.

## AI assistance

Codex implemented the encoder and public header, extended CMake, created the independent Python runner and C harness, ran the verification and prepared this report from the supplied protocol and acceptance criteria. Human review remains pending.

## Verified production source

### packet_handling.c

```c
#include "packet_handling.h"
#include "packet_internal.h"

#include <string.h>

_Static_assert(PACKET_MAX_DECODED_SIZE < 254, "Recalculate COBS overhead for longer packets");

static packet_status_t validate_packet(const packet_t *packet)
{
    if (packet->version != PACKET_VERSION) {
        return PACKET_ERR_VERSION;
    }

    const size_t length = packet->payload_length;
    const uint8_t *payload = packet->payload;
    switch (packet->message_type) {
    case PACKET_HELLO:
    case PACKET_HELLO_ACK:
    case PACKET_BUSY:
        return length == 0 ? PACKET_OK : PACKET_ERR_PAYLOAD_LENGTH;

    case PACKET_EXPR_REQUEST:
        if (length == 0 || length > PACKET_MAX_PAYLOAD_SIZE) {
            return PACKET_ERR_PAYLOAD_LENGTH;
        }
        for (size_t i = 0; i < length; ++i) {
            uint8_t ch = payload[i];
            if ((ch < 0x20 || ch > 0x7E) && ch != '\t' && ch != '\r' && ch != '\n') {
                return PACKET_ERR_PAYLOAD_FORMAT;
            }
        }
        return PACKET_OK;

    case PACKET_EXPR_RESULT:
        if (length != 8) {
            return PACKET_ERR_PAYLOAD_LENGTH;
        }
        /* All eleven exponent bits set denotes infinity or NaN. */
        if ((payload[0] & 0x7F) == 0x7F && (payload[1] & 0xF0) == 0xF0) {
            return PACKET_ERR_PAYLOAD_FORMAT;
        }
        return PACKET_OK;

    case PACKET_EXPR_ERROR:
        if (length != 1 && length != 2) {
            return PACKET_ERR_PAYLOAD_LENGTH;
        }
        if (payload[0] < EXPR_ERR_SYNTAX || payload[0] > EXPR_ERR_INTERNAL ||
            (length == 2 && payload[1] >= PACKET_MAX_PAYLOAD_SIZE)) {
            return PACKET_ERR_PAYLOAD_FORMAT;
        }
        return PACKET_OK;

    case PACKET_PROTOCOL_ERROR:
        /* The protocol-error registry is pending. */
        return length == 1 ? PACKET_OK : PACKET_ERR_PAYLOAD_LENGTH;

    default:
        return PACKET_ERR_MESSAGE_TYPE;
    }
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

    packet_status_t status = validate_packet(packet);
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
```

### packet_handling.h

```c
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

#endif
```
