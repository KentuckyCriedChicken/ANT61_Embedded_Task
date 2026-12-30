# Final packet handling module verification — Step 3.1.7

**150/151 criteria satisfied · 27 December 2026.** All 16 requirements are traced. The final Release and ASan/UBSan campaigns passed. FIN-020 remains pending personal verification and explicit human approval.

## Module and integration contract

Use the shared ESP-IDF component packet_handling and its public header packet_handling.h. Construct a packet_t and call packet_encode(packet, tx, capacity, &length). Check PACKET_OK before sending length bytes including the final zero. On rejection a valid length output is zero. Collect one delimited frame in the communications layer, remove exactly the final zero and call packet_decode(encoded, length_without_delimiter, &destination). Publish only on PACKET_OK. Failure preserves the previous object, which may now be stale. Supply disjoint, valid storage and separate length storage. No session or recovery state belongs to this codec.

Decoded bytes are version at 0, type at 1, four-byte session at 2, two-byte request at 6, payload length at 8, then the declared payload and two-byte CRC. Multibyte values are big-endian. Explicit serialization avoids compiler padding. CRC-16/IBM-3740 covers the unstuffed header and payload. COBS reserves zero for frame boundaries with predictable overhead. The bitwise C source avoids a hand-maintained CRC table and hardware-specific functions. Caller-owned buffers avoid allocation; an all-checks-before-publication decoder prevents partially validated data from escaping.

| Message IDs (hex) | Validation |
| --- | --- |
| 01 HELLO, 02 HELLO_ACK, 13 BUSY | Empty |
| 10 EXPR_REQUEST | 1–128 printable ASCII bytes, tab, CR or LF. Syntax belongs to the parser |
| 11 EXPR_RESULT | Eight big-endian binary64 bytes, finite exponent. Signed zero and subnormals allowed |
| 12 EXPR_ERROR | Provisional code 1–7 and optional position 0–127 |
| 14 PROTOCOL_ERROR | Any one-byte code pending the registry |
| 20, 21 HEALTH | Reserved and rejected |

Bounded frames, independent reference comparisons and fault-specific statuses support diagnosis in the assessment's spacecraft-inspired architecture. Recovery belongs to the communications layer. Beacon's public description supplies architectural context only. [ANT61 Beacon](https://www.ant61.com/beacon)

## Requirements traceability

The [approved baseline](../Packet_Handling_Requirements.md) supplies the original wording. PASS refers to cited historical tests and completed static evidence. Final host results follow below. Packet APIs and validate_packet reside in packet_handling.c, CRC in crc16.c and COBS in cobs.c.

| ID | Approved requirement | Implementation | Verification | Limitation | Status |
| --- | --- | --- | --- | --- | --- |
| PKT-001 | Encode packets using the approved binary format. | packet_encode | ENC-001–012 · Python wire comparison | Version 01 | PASS |
| PKT-002 | Decode valid encoded packets. | packet_decode | DEC-001–008 · reconstructed fields | Delimiter removed by caller | PASS |
| PKT-003 | Calculate CRC-16/IBM-3740 correctly. | crc16_compute | CRC-001,006,014 · known check and binascii | Finite vectors | PASS |
| PKT-004 | Reject packets with invalid CRC. | packet_decode | DEC-009–012 · corrupt header, payload and CRC | CRC collisions possible | PASS |
| PKT-005 | Implement COBS encoding and decoding. | cobs_encode, cobs_decode | COBS-001–014,017–019 · fixed and reference vectors | External delimiter | PASS |
| PKT-006 | Enforce the 128-byte payload limit. | validate_packet | ENC-014–016, DEC-021–024 · exercise boundary lengths | Valid storage required | PASS |
| PKT-007 | Validate protocol version. | validate_packet | ENC-017, DEC-019 · all unsupported versions | CRC checked first on reception | PASS |
| PKT-008 | Validate message type. | validate_packet | ENC-018, DEC-020 · unsupported type sweep | Health reserved | PASS |
| PKT-009 | Validate payload length and message-specific format. | validate_packet | ENC-019, DEC-021–026 · text, binary64, error and length checks | Parser handles mathematics | PASS |
| PKT-010 | Use explicit big-endian serialisation. | packet_encode, packet_decode | ENC-004–005,009; DEC-004–005 · known wire bytes | Wire fields only | PASS |
| PKT-011 | Prevent out-of-bounds memory access. | packet_encode, packet_decode; cobs_encode, cobs_decode | INT-008,022; FIN-013 · guards, historical sanitizers and bounds review | Disjoint valid storage; sampled tests | PASS |
| PKT-012 | Avoid dynamic memory allocation. | all five production functions | FIN-016 · source and object import review; INT-023 isolated link | Direct module behavior | PASS |
| PKT-013 | Return structured error codes. | packet_encode, packet_decode | ENC-016–023, DEC-009–022 · compare exact statuses | Caller checks status | PASS |
| PKT-014 | Remain independent of UART and FreeRTOS. | all five production functions | INT-009,023; FIN-018 · standalone host execution and isolated target link | Firmware integration deferred | PASS |
| PKT-015 | Support independent host-based unit testing. | packet_encode, packet_decode and host CMake targets | INT-010–012,024 · independent Python comparisons through CTest | Fresh final run separately gated | PASS |
| PKT-016 | Never expose a partially decoded packet as valid. | packet_decode | DEC-028, INT-021 · failure snapshots | Old valid packet may remain | PASS |

## Regression and endurance

Historical component results and detailed implementation decisions are in the [CRC report](CRC16_Test_Report.md), [COBS report](COBS_Test_Report.md), [encoding report](Packet_Encoding_Test_Report.md), [decoding report](Packet_Decoding_Test_Report.md) and [integration report](Packet_Integration_Test_Report.md). Baseline: 17 + 24 + 30 + 36 + 24 = 131 approved criteria. The integration corpus contained 1,543 valid inputs, 2,395 distinct faults and a separate 1,024-operation reuse sequence. Across the two configurations 45,662 logical executions were previously recorded. Those counts do not describe a new final rerun.

The new Python endurance driver uses the approved C integration executable and checks each native reply. One process reuses the TX buffer and destination through all operations. Original packets occupy reusable test storage. Existing native guards check input snapshots, wire length and delimiter, semantic equality, zero tails, failure atomicity and re-encoding. Seed 0x317 generates 7,000 varied, 2,000 maximum and 1,000 minimum valid requests per configuration. The index in the request ID makes the 10,000 inputs distinct. One of 1,000 distinct Python-classified bad frames follows each tenth round trip. Sampling covers all seven rejection statuses. Python independently calculates CRC when constructing semantic faults. A separate valid known packet follows the last fault.

**Observed in each configuration:** 11/11 CTest suites passed. Endurance completed 10,000 distinct valid round trips (7,000 varied, 2,000 maximum, 1,000 minimum), 1,000 expected invalid rejections and one separate recovery. Unexpected failures, data mismatches, failure-atomic violations and guard violations were all zero. No sanitizer diagnostic was detected. Both builds reused the same population. Across builds the rerun covered 45,662 baseline logical case executions and 22,002 endurance commands. [Release log](host-evidence-20261227-133410-243/release-tests.txt) · [Sanitizer log](host-evidence-20261227-133410-243/san-tests.txt)

## Host timing and UART context

The Windows x64 benchmark uses QueryPerformanceCounter and reports its frequency, nominal tick period and mean consecutive-read cost. Per case: 1,000 warm-up calls, then 100 batches of 100 measured calls. Reported mean, median, nearest-rank p95, minimum and maximum are ns/operation derived from batch averages. These are not individual latency percentiles. Dispatch/status checks remain in the timed region. Initialization, batch output checks, sorting and printing occur outside. Separate translation units, no LTO, status accumulation and consumed outputs retain actual calls. No speed thresholds apply.

The 31 cases cover CRC 9/32/64/137 bytes, COBS in both directions for 11/32/64/139 decoded bytes with all-nonzero and periodic-zero data, packet encode/decode for 1/32/64/128-byte expression payloads, and whole round trips with empty HELLO or 32/128 ASCII x bytes. Decode uses prebuilt valid frames. Host: Intel Core Ultra 7 255HX, Windows NT 10.0 build 26300, Clang 23.1.8, Release -O3 -DNDEBUG. All 31 cases completed with validated outputs. [Benchmark transcript](host-evidence-20261227-133410-243/release-benchmark.txt)

```text
QPC 10000000 Hz, tick 100 ns, consecutive timer reads 37 ns/read
Host packet size 140 alignment 4 offsets 0 1 4 8 10 11
operation      size pattern mean_ns median_ns p95_ns min_ns max_ns
CRC              9 -            41      41      42      41      42
COBS-encode     11 nonzero      19      19      20      18      20
COBS-decode     11 nonzero      15      15      15      14      15
COBS-encode     11 zeros        25      25      25      24      26
COBS-decode     11 zeros        22      22      23      21      23
packet-encode    1 -            66      66      67      66      67
packet-decode    1 -            72      71      72      71     163
CRC             32 -           143     143     144     143     144
COBS-encode     32 nonzero      49      48      49      47     126
COBS-decode     32 nonzero      31      31      31      30      31
COBS-encode     32 zeros        58      58      58      57      59
COBS-decode     32 zeros        40      40      40      39      40
packet-encode   32 -           266     264     265     264     355
packet-decode   32 -           246     245     245     244     310
CRC             64 -           274     271     286     270     347
COBS-encode     64 nonzero      86      86      87      86      87
COBS-decode     64 nonzero      53      53      54      53      54
COBS-encode     64 zeros       103     102     103     102     166
COBS-decode     64 zeros        66      66      67      66      67
packet-encode   64 -           464     445     445     444    2181
packet-decode   64 -           424     411     413     411    1128
CRC            137 -           581     579     580     579     655
COBS-encode    139 nonzero     198     197     198     197     255
COBS-decode    139 nonzero     126     125     126     125     186
COBS-encode    139 zeros       256     212     215     212    4499
COBS-decode    139 zeros       154     138     138     137    1671
packet-encode  128 -           862     876     877     829     938
packet-decode  128 -           827     813     910     776    2381
round-trip       0 -           122     121     123     121     129
round-trip      32 -           483     482     483     481     537
round-trip     128 -          1635    1606    1699    1601    2920
```

Theoretical established-session UART time for a successful exchange is (N+34) × 10 / 115200 seconds, assuming uninterrupted 8N1 transmission. Maximum N=128 gives 141 request bytes plus 21 result bytes, 14.0625 ms wire time and 35.9375 ms remaining from a provisional 50 ms target. Evaluation, drivers, scheduling, turnaround, setup, retries and other overhead remain unmeasured.

## ABI, target memory and stack — observed

Host Clang record layout and separately sized target GCC probe symbols both gave sizeof(packet_t)=140 and alignment 4. Field offsets are 0, 1, 4, 8, 10 and 11. Bytes 2–3 and byte 139 are padding. Payload 128, protected 137, decoded scratch 139, COBS maximum 140 and complete wire 141 bytes. Budget 160 bytes each for caller TX and RX (320 together). Each codec function declares one 139-byte scratch array already included in its stack estimate.

| Production object | .text | .literal | .rodata | .data | .bss |
| --- | ---: | ---: | ---: | ---: | ---: |
| packet_handling | 644 | 4 | 80 | 0 | 0 |
| crc16 | 54 | 4 | 512 | 0 | 0 |
| cobs | 244 | 0 | 0 | 0 | 0 |
| Total bytes | 942 | 8 | 592 | 0 | 0 |

Combined text, read-only data and literal pools total 1,542 object bytes before final placement. The bitwise CRC source has 512 bytes of read-only data in this compiler's object. Debug/target metadata, layout probe, ELF headers, alignment added by final linking and library routines are excluded. This is not a firmware flash report.

| Symbol | Code bytes (nm -S) | GCC static stack bytes |
| --- | ---: | ---: |
| crc16_compute | 54 | 32 |
| cobs_encode | 109 | 32 |
| cobs_decode | 132 | 32 |
| packet_encode | 210 | 192 |
| packet_decode | 208 | 176 |
| validate_packet, compiler-emitted part | 222 | 32 |

At -Os the known encoder path is 192 + max(32 validation, 32 CRC, 32 COBS) = **224 bytes**. Decoder equivalent is **208 bytes**. These are approximately 5.5% and 5.1% of a provisional 4,096-byte task stack. Calls are sequential. The helper is partially specialized by GCC. memcpy, memset and the compiler helper __bswapsi2, caller frames, interrupt context, runtime and ABI effects limit the estimates. Actual task headroom needs a target high-water measurement.

All three production files compiled at -std=c11 -Os -Wall -Wextra -Wconversion -Werror -fstack-usage using ESP-IDF 6.1 Xtensa GCC 15.2.0. The isolated link exported crc16_compute (004002e0), cobs_encode (00400318), cobs_decode (00400388), packet_encode (0040013c) and packet_decode (00400210). No startup code or board application was linked.

## Focused source review

| Item | Evidence and scope limit |
| --- | --- |
| Bounds and capacities | Preflight exact n+13, check every COBS reservation/write, measure received size before subtracting. Callers supply real extents |
| Integer operations | Unsigned casts before shifts, subtraction after minimum checks. Limits constrain size arithmetic |
| CRC | Source implements MSB-first polynomial 1021, init FFFF. Prior 29B1 check and independent binascii comparisons |
| COBS | Bounded literal counts, final and FF block rules. Prior fixed and malformed vectors |
| Endianness | Explicit byte extraction/reconstruction independent of struct layout |
| Validation order | Pointer, encoded size, COBS, measured size, CRC, version, type, lengths, content |
| Null inputs | Public APIs validate required pointers before dereference. Internal CRC nonzero-length readable pointer is a precondition |
| Decoder publication | All rejection paths precede first destination write; successful decode clears tail |
| Encoder error length | Valid length pointer zeroed on entry; output usable only on success |
| Ownership | Caller owns buffers; local scratch dies on return |
| Aliasing | Disjoint storage is a documented caller precondition, no runtime overlap test |
| Allocation and recursion | Source has no allocation or recursion. Object imports include copy/set and byte-swap helpers; runtime behavior outside scope |
| State | No mutable global/static data, object .data/.bss zero, no retained packet pointers |
| API documentation | Header documents delimiters, non-overlap and failure behavior |
| Protocol | Shared message validator used by both paths; deferred types rejected |
| Diagnostics | Target warnings-as-errors build passed. Final host sanitizer suite passed. Dynamic checks cover exercised paths. |

## Acceptance ledger

| ID | Result | Basis |
| --- | --- | --- |
| FIN-001 | PASS | All 16 approved requirements traced |
| FIN-002 | PASS | All regression suites passed in both builds; completed target evidence retained |
| FIN-003–007 | PASS | Endurance passed in both builds |
| FIN-008–012 | PASS | 31 Release timing cases completed |
| FIN-013 | PASS | Two independent ABI probes and bounded storage review |
| FIN-014 | PASS | Target object sections and symbol sizes |
| FIN-015 | PASS | Target .su files and nested call estimates |
| FIN-016 | PASS | Source, static sections and symbol review |
| FIN-017 | PASS | Focused review above; runtime limitations recorded |
| FIN-018 | PASS | Target compiler and isolated linker completed |
| FIN-019 | PASS | Traceability, execution evidence and limitations recorded |
| FIN-020 | PENDING HUMAN APPROVAL | Personal verification and explicit acceptance required |

19/20 final criteria satisfied plus 131/131 prior criteria. FIN-020 is PENDING HUMAN APPROVAL.

## Issues and outstanding register

The first benchmark build lacked windows.h. The corrected x64 timer declarations passed compilation and linking. An earlier approval-review usage limit delayed the rerun. The subsequent authorized run completed and saved all configure, build, test and benchmark outputs. Production sources and prior target measurements were preserved.

| Outstanding activity | Stage |
| --- | --- |
| Personal verification and explicit approval | Current gate |
| Full ESP-IDF integration, ESP32 runtime timing, task stack high-water | System integration |
| Physical UART | Hardware validation |
| Full request/result latency | System verification |
| Retransmission and session recovery | Communication module verification |
| Advanced FDIR | Fault injection and system verification |
| Health formats | Subsequent protocol design |
| Final protocol-error meanings | Error-handling development |

## Personal verification and exact reproduction commands

For a host-only rerun with timestamped logs, run the following in VS Code PowerShell. The script configures the existing toolchain, builds both configurations, runs all eleven suites including endurance in each, then benchmarks Release. Each run gets a separate evidence folder under documentation/test_reports. Provide that folder for review.

```powershell
Set-Location 'C:\Users\legion\Documents\ANT61_Embedded_Task'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_packets\run_final_host.ps1
```

Use PowerShell at the repository root. Existing LLVM-MinGW, Espressif tools and Python are required; compiler restoration is described in the CRC report. Allow roughly five to ten minutes excluding setup/build delays. Capture both CTest summaries, endurance counters for both builds, the timing table and the target section, symbol and stack output. Benchmark columns are operation, input size, pattern, mean, median, p95, min and max. Review actual values before signing.

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-final-$mode"
    $flags = if ($mode -eq 'san') {'-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'} else {''}
    cmake -S tests/test_packets -B $dir -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS=$flags"
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    cmake --build $dir
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
    ctest --test-dir $dir --output-on-failure
    if ($LASTEXITCODE) {exit $LASTEXITCODE}
}
ctest --test-dir "$env:TEMP\ant61-final-release" -R '^packet_endurance$' -V
ctest --test-dir "$env:TEMP\ant61-final-san" -R '^packet_endurance$' -V
& "$env:TEMP\ant61-final-release\benchmark_packet_handling.exe"
if ($LASTEXITCODE) {throw 'Benchmark failed'}
$bin = 'C:\Espressif\tools\xtensa-esp-elf\esp-15.2.0_20251204\xtensa-esp-elf\bin'
$src = (Resolve-Path components/packet_handling).Path
$dir = "$env:TEMP\ant61-final-target"
New-Item -ItemType Directory -Force $dir | Out-Null
Push-Location $dir
try {
    foreach ($unit in 'packet_handling','crc16','cobs') {
        & "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 -Os -Wall -Wextra -Wconversion -Werror -fstack-usage "-I$src/include" -c "$src/$unit.c" -o "$unit.o"
        if ($LASTEXITCODE) {throw 'Target compile failed'}
    }
    @'
#include "packet_handling.h"
char packet_size[sizeof(packet_t)], packet_alignment[_Alignof(packet_t)];
char session_offset[offsetof(packet_t, session_id)], request_offset[offsetof(packet_t, request_id)];
char payload_offset[offsetof(packet_t, payload)], length_offset[offsetof(packet_t, payload_length)];
'@ | Set-Content layout.c -Encoding ascii
    & "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 "-I$src/include" -c layout.c -o layout.o
    if ($LASTEXITCODE) {throw 'Layout compile failed'}
    & "$bin\xtensa-esp32s3-elf-gcc.exe" -nostartfiles "-Wl,-e,packet_decode" packet_handling.o crc16.o cobs.o -o packet.elf
    if ($LASTEXITCODE) {throw 'Isolated link failed'}
    & "$bin\xtensa-esp-elf-size.exe" -A packet_handling.o crc16.o cobs.o
    & "$bin\xtensa-esp-elf-nm.exe" -S --radix=d packet_handling.o crc16.o cobs.o layout.o
    & "$bin\xtensa-esp-elf-nm.exe" packet.elf | Select-String 'packet_encode|packet_decode|crc16_compute|cobs_encode|cobs_decode'
    Get-Content *.su
} finally {Pop-Location}
```

To repeat the independent host layout probe after the block above:

```powershell
clang -std=c11 -Icomponents/packet_handling/include -Xclang -fdump-record-layouts-complete -fsyntax-only "$env:TEMP/ant61-final-target/layout.c" | Select-Object -Last 9
```

**AI assistance and approval.** Codex prepared the endurance and benchmark harnesses, inspected approved sources and prior reports, performed the target and ABI measurements, and documented the outstanding evidence. Approval remains with the user. Parser development and daily progress updates await separate instructions.
