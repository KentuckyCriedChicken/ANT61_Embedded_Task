# Step 3.1.5 — Packet decoding verification

**26 December 2026 · Ready for human review.** All 36 criteria passed. Both host builds passed all eight suites. The isolated ESP32-S3 ELF linked successfully. DEC-017 and DEC-018 rely on external rejection and the COBS length bound.

## Five-minute PowerShell check

Run this block in PowerShell. It uses the compiled programs in Temp. If those directories have expired, restore the portable compiler using the [CRC report](CRC16_Test_Report.md) and rebuild using the commands below.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
ctest --test-dir "$env:TEMP\ant61-decode-release" --output-on-failure
ctest --test-dir "$env:TEMP\ant61-decode-san" --output-on-failure
$exe = "$env:TEMP\ant61-decode-release\test_packet_decode.exe"
@(
    '07011012345678080103352B336FD7'
    '07011012345678080103352B376FD7'
    'FF011012345678080103352B336FD7'
    '07021012345678080103352B336A48'
) | & $exe --hex
```

Each CTest run should show `100% tests passed, 0 tests failed out of 8`. The four hex lines go to one copy of the actual decoder harness, which reuses one destination. Observed output follows.

```text
PACKET_OK 01 10 12345678 0001 3 35 2B 33
PACKET_ERR_CRC unchanged
PACKET_ERR_COBS unchanged
PACKET_ERR_VERSION unchanged
```

The second line changes 33 to 37 while retaining CRC 6FD7. The third begins with FF, claiming 254 literals in a 15-byte frame. The fourth has version 02 and a recalculated CRC of 6A48. The harness prints unchanged only after comparing every byte of the object against its snapshot. Each error consequently preserves the first result. Capture the two suite summaries with build directories visible and the four commands and replies together.

## Objective, interface and format

Decode one bounded, delimiter-free COBS packet and publish its fields only after structural, integrity and semantic checks. ANT61 publicly describes Beacon as supporting anomaly diagnosis and recovery. This assessment applies that principle by reporting the stage that detected a fault and keeping rejected data out of the caller's packet. Status codes can inform future isolation and recovery decisions. The protocol and implementation are specific to this assessment. [ANT61 Beacon](https://www.ant61.com/beacon)

```c
packet_status_t packet_decode(const uint8_t *encoded_frame, size_t frame_length,
                              packet_t *packet);
```

The caller supplies disjoint readable input and writable packet_t storage. Remove the external delimiter before calling. Check PACKET_OK before using the result because an error may leave an older valid packet in storage. Success assigns every defined field and zeroes all unused payload bytes. Success makes no padding guarantee. Failure preserves the entire object, including padding. The decoder uses one local 139-byte array, no heap or shared scratch storage and no UART or RTOS facilities.

| Offset | Decoded field | Size | Known result |
| --- | --- | --- | --- |
| 0 | Version | 1 | 01 |
| 1 | Message type | 1 | 10 EXPR_REQUEST |
| 2 | Session ID | 4 | 12345678 hex |
| 6 | Request ID | 2 | 0001 hex |
| 8 | Payload length | 1 | 3 |
| 9 | Payload | 0–128 | 35 2B 33 (5+3) |
| 9+n | CRC-16/IBM-3740 | 2 | 6F D7 |

```text
Wire     07 01 10 12 34 56 78 08 01 03 35 2B 33 6F D7 00
Input    07 01 10 12 34 56 78 08 01 03 35 2B 33 6F D7
Decoded  01 10 12 34 56 78 00 01 03 35 2B 33 6F D7
```

The known 15-byte input returned PACKET_OK. All 125 unused payload bytes were zero. The maximum complete wire length is 141 and recommended caller capacity is 160.

## Validation order and shared rules

The first failing stage determines the returned status.

1. Required pointers must be valid (PACKET_ERR_NULL_ARGUMENT).
2. Encoded length must be 12–140 inclusive (PACKET_ERR_FRAME_LENGTH).
3. Decode into the bounded scratch buffer. Output exhaustion maps to PACKET_ERR_FRAME_LENGTH. Other COBS failures map to PACKET_ERR_COBS.
4. Check actual decoded length 11–139 (PACKET_ERR_FRAME_LENGTH) before any header access or trailer subtraction.
5. Subtract two from the measured decoded length. Read the final two bytes big-endian and compare against crc16_compute over the preceding bytes (PACKET_ERR_CRC). The unverified length field cannot shift the trailer location.
6. Check version 01 (PACKET_ERR_VERSION), then supported message identifier (PACKET_ERR_MESSAGE_TYPE). A bad CRC takes precedence over a bad version. A valid CRC with an invalid version and type returns the version error.
7. Check the declared count against 128, the measured payload size and type-specific limits (PACKET_ERR_PAYLOAD_LENGTH), then validate content (PACKET_ERR_PAYLOAD_FORMAT).
8. Reconstruct big-endian IDs with explicit uint32_t shifts and OR operations. Assign fields, copy only measured payload bytes, clear the remainder and return PACKET_OK.

The encoder and decoder share validate_packet. The encoder supplies its declared count with the fixed payload array. The decoder supplies a bounded view into verified raw bytes with an independently measured count. No temporary packet_t is needed. HELLO, HELLO_ACK and BUSY carry no payload. Requests carry 1–128 printable ASCII bytes or tab, CR and LF. Results carry eight binary64 bytes with a finite exponent. Expression errors use provisional codes 1–7 with optional position 0–127. All one-byte protocol errors are provisionally allowed. Health types 20 and 21 hex remain reserved. Mathematical interpretation and transaction state are outside this layer.

## Independent tests and fault injection

The [Python decoder suite](../../tests/test_packets/test_packet_decode_reference.py) reuses the earlier Python field vectors and COBS reference. It independently packs headers using struct.pack(">BBIHB"), calculates binascii.crc_hqx with initial 0xFFFF and encodes the resulting bytes. It unpacks with struct.unpack, checks CRC and applies a separate length table and content rules, including math.isfinite on big-endian binary64. Generated valid fields must match the starting fields. The [C harness](../../tests/test_packets/test_packet_decode.c) receives hex frames and calls production packet_decode. Python checks each returned status and all defined fields. C checks guards, input immutability, zero tails and byte-for-byte failure preservation. Explicit comparisons remain active with NDEBUG.

The field generator uses seed 0xA614 for 1,120 distinct random packets across seven types. Directed inputs raise the valid count to 1,543. The encoded-frame mutation seed is 0xDEC315. The generator deduplicates inputs by frame bytes.

| Group | Distinct frames | Observed classification |
| --- | ---: | --- |
| Valid | 1,543 | 1,543 OK, including 13 CRCs containing zero |
| A · Decoded integrity faults | 112 | 112 CRC errors after individually flipping all 72 header, 24 payload and 16 trailer bits of the known packet and reapplying COBS |
| B · Semantic faults with recomputed CRC | 1,074 | 257 version, 250 type, 27 payload-length and 540 payload-format errors |
| Explicit framing faults | 5 | 5 COBS errors |
| External length faults | 4 | 4 frame-length errors |
| Encoded-frame mutations | 1,200 | 344 COBS errors, 856 CRC errors, 0 accepted |

The mutation generator flips one bit in each of one to three distinct encoded bytes and lets Python decide validity. The observed zero accepted mutations applies only to this sample. CRC collisions and other valid frames remain possible. This is a host verification exercise with no flight qualification claim.

## Acceptance evidence

| DEC | Expected | Actual | Result |
| --- | --- | --- | --- |
| 001 | Known 5+3 frame | Exact reconstructed values above | PASS |
| 002 | Version | 01 on all valid packets | PASS |
| 003 | Message type | All seven matched | PASS |
| 004 | Session big-endian | 12345678, zero, FFFFFFFF and mixed zeros matched | PASS |
| 005 | Request big-endian | 0001, 0000, FFFF and AB00 matched | PASS |
| 006 | Correct payload length | All lengths matched, expressions 1–128 | PASS |
| 007 | Preserve bytes | All 1,543 payloads matched | PASS |
| 008 | Accept valid CRC | 1,543 accepted, including 6FD7 | PASS |
| 009 | Reject stale CRC | 112 isolated faults returned CRC errors | PASS |
| 010 | Detect header changes | 72/72 CRC errors including version and length changes | PASS |
| 011 | Detect payload changes | 24/24 CRC errors | PASS |
| 012 | Detect trailer changes | 16/16 CRC errors | PASS |
| 013 | Reject malformed blocks | FF, zero code and truncation rejected | PASS |
| 014 | Reject delimiters | Interior and accidentally appended zeros returned COBS errors | PASS |
| 015 | Reject empty input | Frame-length error | PASS |
| 016 | Reject excessive length | 160 bytes returned frame-length error | PASS |
| 017 | Reject 10 decoded bytes | 11 encoded bytes rejected at entry | PASS |
| 018 | Reject 140 decoded bytes | 141 encoded bytes rejected at entry | PASS |
| 019 | Reject unsupported versions with valid CRC | All 255 alternatives plus two directed cases | PASS |
| 020 | Reject deferred and unknown types | 249 unsupported identifiers including both health types plus a multiple-fault case | PASS |
| 021 | Reject mismatched counts | Declared 2 and 4 versus actual 3 gave length errors | PASS |
| 022 | Reject counts above 128 | 129 and 255 rejected for each supported type | PASS |
| 023 | Accept empty messages | HELLO, HELLO_ACK and BUSY succeeded | PASS |
| 024 | Accept 128-byte expression | All bytes recovered without terminator | PASS |
| 025 | Enforce shared payload rules | Codes 1–7 and all protocol-error bytes accepted. Invalid codes, positions and text rejected. 5/0, sqrt(-4), 2+*3 and sin(5) accepted | PASS |
| 026 | Reject infinity and NaN | Five nonfinite patterns rejected. Signed zeros, subnormals and finite extrema accepted | PASS |
| 027 | Reject null arguments | Two null tests passed, including pointer precedence over length | PASS |
| 028 | Preserve destination on failure | All 2,395 distinct rejected frames preserved the object, including valid then invalid sequence | PASS |
| 029 | Preserve input | Snapshots and guards passed on 3,942 bridge calls | PASS |
| 030 | Zero unused bytes | All success tails checked, including maximum then short | PASS |
| 031 | At least 1,000 valid | 1,543 distinct | PASS |
| 032 | At least 1,000 malformed or mutated | 2,395 distinct rejected frames | PASS |
| 033 | Python agreement | 3,938 distinct inputs, zero disagreements | PASS |
| 034 | Sanitizer execution | All eight suites passed without ASan or UBSan diagnostics | PASS |
| 035 | S3 compile and isolated link | Five expected symbols present | PASS |
| 036 | Existing regressions | Six regression suites passed in each build | PASS |

**DEC-017 and DEC-018 coverage.** Below 255 encoded bytes a valid COBS block cannot contain a complete FF run. Each block consumes one code and restores a zero between consecutive blocks only. Thus decoded size equals encoded size minus one. The test independently decoded the two out-of-range reference frames and verified C rejection at the encoded-length check. The defensive decoded-length and output-exhaustion branches are unreachable for valid in-range frames and were not forced.

## Counts and regression results

Each build used 3,938 unique frames. Four additional calls exercised maximum → short → repeated short → stale CRC on the same object. With two null tests this gives 3,940 distinct decoder cases and 3,944 decoder calls per build. Checks within a call are not counted separately.

| Suite pair | Per build, logical case executions including sequence | Release plus sanitized |
| --- | ---: | ---: |
| CRC | 2,604 | 5,208 |
| COBS | 6,642 | 13,284 |
| Encoder | 5,701 | 11,402 |
| Decoder | 3,944 | 7,888 |
| Total | 18,891 | 37,782 |

Each configuration ran eight CTest entries. Repeated builds use the same inputs. Counts exclude the manual demo, target compilation and extra consistency calls within encoder cases. The original encoder regression retained all 1,543 valid comparisons and 5,698 bridge requests plus three pointer cases. The shared-source target build also passed. The earlier 30 encoder criteria continue to pass.

## Build evidence and reproduction

Windows x64, LLVM-MinGW 20261215 UCRT, Clang 23.1.8, Python 3.14.7, CMake/CTest 4.0.3, Ninja 1.12.1 and ESP-IDF 6.1 Xtensa GCC 15.2.0. Host Release used -O3 -DNDEBUG with -Wall -Wextra -Wconversion -Wpedantic -Werror for the packet targets. The sanitized executable imported libclang_rt.asan_dynamic-x86_64.dll and UBSan abort handlers. Both runs reported eight passes and zero failures.

Run from the repository root in PowerShell.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-decode-$mode"
    $flags = if ($mode -eq 'san') {'-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'} else {''}
    cmake -S tests/test_packets -B $dir -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$flags"
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    cmake --build $dir
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    ctest --test-dir $dir --output-on-failure
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
}

$bin = 'C:\Espressif\tools\xtensa-esp-elf\esp-15.2.0_20251204\xtensa-esp-elf\bin'
$src = 'components/packet_handling'
& "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 -Os -Wall -Wextra -Wconversion -Werror "-I$src/include" "$src/packet_handling.c" "$src/crc16.c" "$src/cobs.c" -nostartfiles "-Wl,-e,packet_decode" -o "$env:TEMP\ant61-decoder.elf"
if ($LASTEXITCODE) {exit $LASTEXITCODE}
& "$bin\xtensa-esp-elf-nm.exe" "$env:TEMP\ant61-decoder.elf" | Select-String 'packet_encode|packet_decode|crc16_compute|cobs_encode|cobs_decode| U '
```

Observed symbols in the isolated ESP32-S3 ELF:

```text
00400388 T cobs_decode
00400318 T cobs_encode
004002e0 T crc16_compute
00400210 T packet_decode
0040013c T packet_encode
```

## Problems, limits and disclosure

No decoder or regression failures occurred during the two builds. The existing host environment avoided the earlier sandbox compiler-probe issue. The target command links without startup code and uses packet_decode as a symbol-resolution entry. The ELF is unsuitable for flashing. Full ESP-IDF firmware linking, target runtime and physical testing were **NOT RUN** because this step isolates the decoder. Step 3.1.6 remains pending human approval.

Codex implemented the decoder, shared validation and test harnesses, ran host tests and isolated target checks, inspected results and wrote this report from the supplied requirements. Human review is pending.

## Verified production source

### packet_handling.c

```c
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
    PACKET_MIN_ENCODED_SIZE = PACKET_MIN_DECODED_SIZE + 1,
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

/* Supply a delimiter-free COBS frame and a disjoint output object. Only use
 * the result on PACKET_OK. Failure preserves the entire previous object.
 * Success clears unused payload bytes and makes no promise about padding. */
packet_status_t packet_decode(const uint8_t *encoded_frame, size_t frame_length,
                              packet_t *packet);

#endif
```
