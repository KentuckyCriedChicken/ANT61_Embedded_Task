# Step 3.1.3 — COBS verification

**26 December 2026 · All 24 criteria passed. Ready for human review.** The shared component encodes and decodes binary data independently of the UART, packet layout and operating system.

## Five-minute personal check

In Windows PowerShell, paste the following block. It uses the compiled tests in Temp. If those directories have been cleared, use the reproduction section below first.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
$dir = "$env:TEMP\ant61-cobs-release"
ctest --test-dir $dir --output-on-failure
ctest --test-dir "$env:TEMP\ant61-cobs-san" --output-on-failure
$exe = "$dir\test_cobs.exe"
$encoded = 'E 7 12 34 00 56 00 78' | & $exe --hex
$encoded
$hex = $encoded -replace '^COBS_OK 7 ', ''
"D 6 $hex" | & $exe --hex
'D 3 04 12 34' | & $exe --hex
```

Each CTest run should show four passing suites and `100% tests passed, 0 tests failed out of 4`. The bridge takes E or D, a decimal output capacity and hexadecimal bytes. The decoder receives the actual encoder output. The final example claims three data bytes but supplies two. Capture both CTest summaries and the following three observed lines in a screenshot.

```text
COBS_OK 7 03 12 34 02 56 02 78
COBS_OK 6 12 34 00 56 00 78
COBS_ERR_INVALID_ENCODING 0
```

## Design and contract

A binary stream can contain the same zero byte used to mark a frame boundary. COBS replaces zeros with block boundaries so the receiver can scan for a delimiter even after losing alignment. Conventional escape stuffing can double the length of escape-heavy input. Length-only framing can lose alignment when the length field is damaged. COBS gives a predictable bound and reserves zero for resynchronization. CRC remains responsible for integrity. This design decision applies to the assessment project only.

The original portable C implementation follows Stuart Cheshire and Mary Baker, [Consistent Overhead Byte Stuffing](https://www.stuartcheshire.org/papers/cobsforton.pdf). It reserves a code byte, copies nonzero bytes and fills in the code at a zero or a full run. A code of k carries k−1 literals. Decoding restores a zero between blocks unless the previous code was FF. A final block never adds a zero. An exact final 254-byte nonzero run ends with FF and its literals. Decoding also accepts an extra 01 after that block. Neither function handles a wire delimiter.

For 0–253 input bytes, output grows by exactly one byte. Thus the 139-byte decoded protocol maximum becomes 140 encoded bytes and 141 with the external delimiter. Longer runs use one code per 254 nonzero bytes. Both operations use O(n) time and O(1) auxiliary space without allocation or persistent mutable state.

The [internal header](../../components/packet_handling/packet_internal.h) specifies the interface. The caller supplies disjoint input and output regions and a separate writable length. Output must be valid even at capacity zero. Only encoding zero bytes permits NULL input. Empty encoded data is invalid. Decoding 01 succeeds with zero capacity. Every failed call with a valid length pointer returns zero length. Discard partial bytes on failure. The implementation checks capacity before advancing the output index and compares literal counts against remaining input by subtraction. Overlapping regions are outside the contract.

## Verification method

The [Python oracle](../../tests/test_packets/test_cobs_reference.py) is original test code based on the paper and the ten supplied vectors. It splits data at zeros, partitions runs with divmod and builds whole blocks. Its decoder validates the frame and joins slices. No third-party Python package is required. The [host bridge](../../tests/test_packets/test_cobs.c) links the actual C source. For each payload, Python compares C encoding byte for byte, decodes that output independently and checks C decoding of the identical reference frame. Checks use explicit failures and remain active under NDEBUG.

The bridge compares the input after every operation, places sentinel bytes immediately outside the requested capacity, checks returned lengths and allocates nonempty test inputs at their exact size for ASan. Test-only allocations and the bridge's size limit do not apply to production.

Seed `0xC0B5` generated eight draws at each length 0–139. The 1,120 draws contained 1,113 distinct values because all eight empty draws coincide. Cases are deduplicated by operation, input and capacity. Additional patterns include zero, nonzero, alternating and random bytes at lengths 139, 253, 254, 255, 508, 509, 762 and 1,024, plus zeros following full runs. The same generator produced 1,000 distinct single-bit mutations of encoded frames. The oracle classified each before checking the C decoder.

## Known vectors

All ten exact encodings and inverse decodings passed in both builds. Spaces separate bytes. The delimiter is excluded.

| Input | Expected and observed encoding |
| --- | --- |
| Empty | 01 |
| 00 | 01 01 |
| 12 | 02 12 |
| 12 34 56 | 04 12 34 56 |
| 12 00 34 | 02 12 02 34 |
| 12 34 00 56 00 78 | 03 12 34 02 56 02 78 |
| 12 00 00 34 | 02 12 01 02 34 |
| 00 12 | 01 02 12 |
| 12 00 | 02 12 01 |
| 00 00 00 | 01 01 01 01 |

## Acceptance results

| COBS ID | Expected | Actual | Status |
| --- | --- | --- | --- |
| 001 | Empty ↔ 01 | Both directions matched | PASS |
| 002 | Single nonzero | 12 ↔ 02 12 | PASS |
| 003 | Single zero | 00 ↔ 01 01 | PASS |
| 004 | Multiple literals | Three-byte vector matched | PASS |
| 005 | Embedded zeros | Both fixed vectors matched | PASS |
| 006 | Consecutive zeros | Empty middle block restored | PASS |
| 007 | Leading zero | Initial 01 matched | PASS |
| 008 | Trailing zero | Final 01 matched | PASS |
| 009 | All zeros | Three zeros produced four 01 bytes | PASS |
| 010 | 139 bytes become 140 | All tested maximum inputs matched | PASS |
| 011 | Every byte round-trips | 256/256 | PASS |
| 012 | Eight seeded draws per length | 1,120 draws, 1,113 distinct | PASS |
| 013 | Exact recovery | 1,406 distinct payloads recovered | PASS |
| 014 | Zero-free encoding | 1,406/1,406 | PASS |
| 015 | Exact fit succeeds, short fails | 2,812 exact fits and 2,811 short-buffer rejections | PASS |
| 016 | Enforce pointer rules | Seven invalid calls rejected, NULL empty encoding accepted | PASS |
| 017 | Reject empty or truncated blocks | Empty, 02, 04 12 34 and FF plus 253 literals rejected | PASS |
| 018 | Reject zero anywhere | 00, 02 00, 03 12 00 and 01 00 rejected | PASS |
| 019 | Run boundaries and terminal FF | 253/254/255 literals used 254/255/257 bytes. Both endings passed at 254, 508 and 762 | PASS |
| 020 | Input and guards preserved | All 6,634 bridge requests passed | PASS |
| 021 | Correct status and zero failure length | 2,811 capacity and 27 invalid-frame errors matched, pointer cases passed | PASS |
| 022 | ASan and UBSan clean | Combined instrumentation, zero diagnostics | PASS |
| 023 | S3 target object | Both functions exported | PASS |
| 024 | CRC regressions clean | 2,604 checks passed in each configuration | PASS |

### Counts and observed output

One configuration ran four CTest suites. COBS comprised 6,634 distinct bridge requests and eight pointer cases, giving 6,642 cases and 13,284 executions across two configurations. CRC contributed 2,601 Python comparisons and three C checks per build. Combined totals were 9,246 case executions per configuration and 18,492 overall, excluding the manual demo and target compilation. The repeated configurations use the same inputs.

```text
2601 Python comparisons passed
8 pointer contract cases passed
1120 seeded draws, 1113 distinct
1406 distinct payloads, 6634 bridge cases
Mutations: {'COBS_OK': 981, 'COBS_ERR_INVALID_ENCODING': 19}
Request results: {'COBS_OK': 3796, 'COBS_ERR_BUFFER_TOO_SMALL': 2811, 'COBS_ERR_INVALID_ENCODING': 27}
100% tests passed, 0 tests failed out of 4
```

The 981 accepted mutations remained structurally valid, illustrating why the protocol needs CRC. The other 19 plus eight fixed malformed cases produced invalid-encoding errors. Release took 0.86 s and sanitized Release took 1.55 s. The sanitizer executable imported the ASan runtime and UBSan abort handlers.

## Environment and reproduction

Windows x64, LLVM-MinGW 20261215 UCRT, Clang 23.1.8, CMake/CTest 4.0.3, Ninja 1.12.1, Python 3.14.7 and ESP-IDF 6.1 Xtensa GCC 15.2.0 (esp-15.2.0_20251204). Both builds used Release flags -O3 -DNDEBUG. COBS compiled with -Wall -Wextra -Wconversion -Wpedantic -Werror. Run from the repository root in PowerShell. If the portable compiler was cleared from Temp, the [CRC report](CRC16_Test_Report.md) includes restoration instructions.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-cobs-$mode"
    $flags = if ($mode -eq 'san') {'-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'} else {''}
    cmake -S tests/test_packets -B $dir -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$flags"
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    cmake --build $dir
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    ctest --test-dir $dir -V
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
}

$bin = 'C:\Espressif\tools\xtensa-esp-elf\esp-15.2.0_20251204\xtensa-esp-elf\bin'
& "$bin\xtensa-esp32s3-elf-gcc.exe" --version
& "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 -Os -Wall -Wextra -Wconversion -Werror -c components/packet_handling/cobs.c -o "$env:TEMP\ant61-cobs.o"
if ($LASTEXITCODE) {exit $LASTEXITCODE}
& "$bin\xtensa-esp-elf-nm.exe" "$env:TEMP\ant61-cobs.o"
```

The isolated S3 compilation exited successfully. Symbol evidence follows.

```text
00000070 T cobs_decode
00000000 T cobs_encode
```

## Issues and limits

The earlier CRC sandbox compiler probe stalled. Reusing the approved host environment outside the sandbox avoided that problem. Both COBS builds and the explicit demo passed on their first runs. No implementation failures required a corrective retest. Sanitizers cover executed host paths. Mutation sampling is finite. ESP32-S3 verification covers object compilation only. Firmware linking, target execution, hardware validation and higher-level packet integration remain outside this step.

## AI assistance

Codex implemented the C functions, built the independent Python reference and C harness, ran the host and cross-compiler checks and drafted this report using the supplied design and acceptance criteria. Human review is pending.

## Complete production source at verification

### cobs.c

```c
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
```

### packet_internal.h

```c
#ifndef PACKET_INTERNAL_H
#define PACKET_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* CRC-16/IBM-3740. Supply length readable bytes. NULL is valid only
 * for length zero, which returns 0xFFFF. The caller validates the buffer. */
uint16_t crc16_compute(const uint8_t *data, size_t length);

typedef enum {
    COBS_OK = 0,
    COBS_ERR_NULL_ARGUMENT,
    COBS_ERR_BUFFER_TOO_SMALL,
    COBS_ERR_INVALID_ENCODING
} cobs_status_t;

/* Delimiter-free COBS. Supply disjoint buffers and a separate length pointer.
 * Output is required even at zero capacity. Only encoding zero bytes permits
 * NULL input. On error discard partial output. A valid length is reset to zero. */
cobs_status_t cobs_encode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length);

cobs_status_t cobs_decode(const uint8_t *input, size_t input_length,
                          uint8_t *output, size_t output_capacity,
                          size_t *output_length);

#endif
```
