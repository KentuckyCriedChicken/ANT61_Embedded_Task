# Step 3.1.2 — CRC-16 verification

**2026-12-26 · Ready for human review.** All 17 criteria passed. This checks the shared packet handling CRC in isolation.

## Specification and implementation

The [RevEng CRC catalogue](https://reveng.sourceforge.io/crc-catalogue/16.htm#crc.cat.crc-16-ibm-3740) specifies CRC-16/IBM-3740 (CCITT-FALSE). Width 16, polynomial 0x1021, initial register 0xFFFF, input and output unreflected, final XOR 0x0000, check 0x29B1 for ASCII `123456789`, residue 0x0000. Big-endian trailer order is a project decision. This selection makes no claim about ANT61 Beacon firmware.

The original project implementation exposes `uint16_t crc16_compute(const uint8_t *data, size_t length)` internally. Zero length returns 0xFFFF even for NULL. Otherwise the caller must validate that all bytes are readable. The function reads without modifying them. The future codec owns the 137-byte limit (9 header + 128 payload).

Each byte enters the high register byte by XOR. Eight MSB-first shifts apply the polynomial whenever the previous top bit was set. Explicit unsigned shifts avoid signed promotion hazards and the cast retains 16 bits after each round. This refines the supplied pseudocode without changing its result. Bitwise C keeps the logic portable and avoids a table's storage cost and hardware dependencies. Runtime is O(n), auxiliary space O(1), with no allocation or persistent mutable state.

## Environment and reproduction

Windows x64, LLVM-MinGW 20261215 UCRT x86_64, Clang 23.1.8, Python 3.14.7, CMake/CTest 4.0.3, Ninja 1.12.1, ESP-IDF v6.1 toolchain Xtensa GCC 15.2.0 (esp-15.2.0_20251204). Both host configurations used Release with -O3 and -DNDEBUG. Explicit failure returns and Python exceptions keep the checks active.

MSVC was present but the Windows SDK headers and libraries could not be located. Espressif Clang listed only Xtensa and RISC-V targets. Used [portable LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) in Temp after checking the release asset SHA-256. The initial sandbox Ninja compiler probe stalled. Running outside the sandbox in separate build directories succeeded. The exact cause of the stall is unconfirmed.

PowerShell from the repository root, with the above tools installed at the paths shown. If the temporary compiler directory has expired, restore it first.

```powershell
$zip = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64.zip"
curl.exe -fsSL https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip -o $zip
if ((Get-FileHash $zip).Hash -ne '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797') {throw 'Checksum mismatch'}
tar.exe -xf $zip -C $env:TEMP
```

### Host and target commands

```powershell
$env:Path="$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-crc-host-$mode"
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
& "$bin\xtensa-esp32s3-elf-gcc.exe" -std=c11 -Os -Wall -Wextra -Wconversion -Werror -c components/packet_handling/crc16.c -o "$env:TEMP\ant61-crc16.o"
& "$bin\xtensa-esp-elf-nm.exe" "$env:TEMP\ant61-crc16.o"
```

## Evidence

Each run passed both CTest entries, `crc16_contract` and `crc16_reference`. The latter passes hex lines to the compiled C executable and compares every returned value with `binascii.crc_hqx(data, 0xFFFF)`. The C checks cover the pointer contract, repeatability and buffer integrity.

| ID | Expected | Observed | Result |
| --- | --- | --- | --- |
| CRC-001 | ASCII check 0x29B1 | 0x29B1 | PASS |
| CRC-002 | Empty buffer 0xFFFF | 0xFFFF | PASS |
| CRC-003 | NULL, length zero 0xFFFF | 0xFFFF | PASS |
| CRC-004 | 00 gives 0xE1F0 | 0xE1F0 | PASS |
| CRC-005 | FF gives 0xFF00 | 0xFF00 | PASS |
| CRC-006 | Every byte matches Python | 256/256 | PASS |
| CRC-007 | Embedded zeros match Python | 1/1 | PASS |
| CRC-008 | 137 bytes match Python | 1/1 | PASS |
| CRC-009 | All zeros and all ones match Python | 2/2 | PASS |
| CRC-010 | Same CRC twice | Equal | PASS |
| CRC-011 | Every one-bit flip gives nonzero residue | 1,112/1,112 detected | PASS |
| CRC-012 | Sampled bursts give nonzero residue | 120/120 detected | PASS |
| CRC-013 | Big-endian trailer gives zero residue | 0x0000 | PASS |
| CRC-014 | At least 1,000 random matches | 1,104/1,104 | PASS |
| CRC-015 | Input stays intact | 137 bytes identical | PASS |
| CRC-016 | ASan and UBSan run cleanly | Both suites passed with no diagnostics | PASS |
| CRC-017 | Compile production source for ESP32-S3 | Xtensa object exports crc16_compute | PASS |

Seed 0xA61 generated eight vectors per length from 0 through 137 inclusive. Counts per configuration were 2,601 independent comparisons plus three C checks, or 2,604 cases. Repeating with sanitizers gave 5,208 executions. CRC-016 and CRC-017 are configuration and compile checks outside this case count.

The decoded codeword consists of bytes 0 through 136 followed by the two reference CRC bytes. Single flips covered all 1,096 data bits and 16 trailer bits. For widths 1–16, burst starts were bit 0, bit 7, the last data bit and the last possible start. Masks flipped all bits or only endpoints, keeping interior bits unchanged. Widths 1 and 2 each have one distinct mask. The 120 burst executions include four width-one repeats from the single-bit sweep. These samples establish detection for the tested inputs only. Wire framing was outside scope.

Selected output per host configuration and from the target symbol check:

```text
CRC-003, CRC-010, CRC-015 passed
2601 Python comparisons passed
100% tests passed, 0 tests failed out of 2
00000000 T crc16_compute
```

The sanitized executable imported the ASan runtime and UBSan abort handlers. Coverage is limited to executed host paths. CRC-017 used the S3-specific compiler directly on crc16.c. Component linking, ESP32 execution, hardware validation and packet integration remain untested.

## AI assistance

ChatGPT assisted with architecture, implementation planning and test design. Codex implemented the component and tests, ran verification, checked artifacts and prepared this report. Human review is pending.
