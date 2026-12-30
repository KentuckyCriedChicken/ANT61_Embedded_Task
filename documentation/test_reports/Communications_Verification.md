# Communications verification — preliminary checkpoint

Date: 30 December 2026  
Status: Step 3.5.2 implementation package prepared; real local verification pending.

The assistant compiled the new portable module and its C tests with Linux GCC 14.2.0. Local preflight used the user-supplied packet validator/codec logic reproduced in a test fixture, reference CRC/COBS, representative error classifier/status mappings, and the same health monitor C source previously delivered. The actual user's entire frozen production tree was not available to run. The ZIP contains no substitute production modules; the PowerShell runner compiles the user's actual packet/health/error sources. Application worker results are injected rather than executing parser; parser separately regression-tested on the user's machine.

| Metric | Preliminary preflight |
|---|---|
| Strict Release (-O3 -DNDEBUG) | 67,550 checks passed |
| ASan+UBSan | 67,550 checks passed, no reported diagnostics |
| LeakSanitizer | Disabled in local execution environment because unavailable under ptrace; no heap allocation in new module |
| Sequential mixed two-node round trips | 2,000 in each configuration |
| Directed scenario groups | 11 |
| Host context / TX copy / evaluation job / outcome | 872 / 176 / 136 / 152 bytes; Linux GCC ABI only |
| Isolated target smoke main compiled/exercised on host fixture | PASS (not ESP32 execution) |
| Windows Clang / actual frozen sources | PENDING |
| All frozen-module regressions | PENDING |
| Isolated ESP32-S3 compilation/linking/resources | PENDING |
| Actual UART/RTOS, target runtime and physical hardware | DEFERRED |

Actual count may differ if fixture classifications differ from frozen classifier. See Communications_Preflight.txt for the two preflight transcripts. Do not claim new production verification until local runner passes.

## Derived traceability

| Requirements | Independent evidence planned (same test suite runs in both configurations) |
|---|---|
| COM-001–003 | normal handshake/result/error, invalid submission, one worker and final-TX backpressure, independent context and outcomes |
| COM-004–006 | all splits of HELLO, byte-at-a-time max frame, two concatenated frames, malformed CRC, empty delimiters, oversized frame, timeout/resync |
| COM-007 | backward-time atomicity, UINT64_MAX, exact boundary handling |
| COM-008–010 | successful TX timestamp, delayed confirmation, TX watchdog, three identical retransmissions, handshake and transaction exhaustion, recovery |
| COM-011–012 | wrong session/ID, unexpected result, BUSY near deadline, early/late matching response, terminal protocol error |
| COM-013–015 | busy duplicate during work; dropped result; cache replay; conflicting active/cached ID; stale/zero IDs |
| COM-016–017 | same/new/previous HELLO, old worker drain and completion rejection, request ID 65535 rollover, cancellation of undispatched work |
| COM-018 | take/return/re-take, wrong job tag, old never-delivered dispatch cancellation |
| COM-019 | binary64 golden 8.0, negative zero and nonfinite rejection, application error/position and 128-byte EOF omission |
| COM-020–021 | stale TX token, bounded watchdog, explicit UART fault, in-flight BUSY, deferred final response, failed TX and cached replay |
| COM-022 | callback into real health monitor source; TX/RX/retry/local evaluation/diagnostic counts in directed and endurance cases |
| COM-023–024 | source review; strict host Release/ASan/UBSan and 2,000 mixed rounds |
| COM-025 | real health runner invokes packet/parser/error-handler regressions, pending |
| COM-026 | isolated target runner and all public symbols, pending |

## Integration limitations

No actual UART or FreeRTOS task/queue is exercised. Simulated dropped/corrupted messages are not electrical or timing verification. Core transport watchdog does not cancel actual physical UART; adapter must stop/quiesce/flush old transmission, confirm full TX and resynchronise. No security/authentication, persistent session identity, or guarantee against historical replay across reboot. A stalled worker cannot be forcibly cancelled; bounded client timeout protects communication but independent worker watchdog/recovery is deferred. Health queue delivery and loss counters must be connected to actual adapters. Advanced FDIR and reserved health telemetry deferred. Target static stack frames do not include full library/RTOS/caller stack. No flight qualification claim.

After local tests: review reports, trace COM-001–026, measure isolated module flash/RAM/static stack, accept or correct refinements, obtain formal Module 5 approval, update continuation and integrate.
