# Health monitoring verification — preliminary checkpoint

Status: Step 3.4.2 package prepared; human verification and target evidence pending.
Date: 30 December 2026.

The portable core and test program were compiled in the assistant's Linux workspace against a **representative fixture**, not the user's frozen error_handler.c. The fixture used the supplied enum and classifier structure; its severity/action values were representative only. The delivered PowerShell runner compiles the real classifier from the user's repository. Do not use fixture results as proof of production compatibility.

| Preliminary GCC 14.2.0 result | Value |
|---|---|
| Release (-O3 -DNDEBUG, strict warnings) | 56,176 checks passed |
| AddressSanitizer + UndefinedBehaviorSanitizer (-O1 -g) | 56,176 checks passed; no ASan/UBSan diagnostics |
| LeakSanitizer | Disabled for sanitizer rerun because the local execution environment prevents LeakSanitizer from working under ptrace; no heap use in the core |
| Mixed repeat cycles | 5,000 |
| Host fixture context / snapshot / event size | 200 / 216 / 16 B (Linux GCC, not target evidence) |
| Windows Clang against frozen sources | PENDING |
| Packet/parser/error handler regression | PENDING |
| ESP32-S3 compilation, linking, size, static stack | PENDING |
| Target runtime, RTOS queue, UART/physical | DEFERRED |

The directed test counts depend in part on real classifier categories; the production runner can report a different check total. No actual result should be inferred from a successful compile alone.

## Traceability and local verification (not yet accepted)

| Requirement | Planned verification |
|---|---|
| HM-001 | Initialisation, initial zero checks, reinitialisation |
| HM-002 | TX/RX event counts, including retransmitted TX |
| HM-003 | Local success and failure; exactly one associated diagnostic; remote-style diagnostic does not increment local failure |
| HM-004 | Retry and timeout distinction |
| HM-005 | Every known code; unknown inputs; no NONE indexing/count |
| HM-006 | Application errors leave healthy state and preserve operational record |
| HM-007 | Diagnostic and operational records, timestamp preservation |
| HM-008 | Uptime, equal timestamp, backward-time rejection, UINT64_MAX boundary |
| HM-009 | All counter fields and each diagnostic counter near limit |
| HM-010 | Snapshot read-only and independent contexts |
| HM-011 | All codes checked against frozen classification and independent expected state |
| HM-012 | Independent recovery flags, critical latch, reinit |
| HM-013 | Invalid event fields, null args, time and unchanged object bytes |
| HM-014 | Positive drop batches, saturation and degradation; RTOS queue recovery/delivery deferred |
| HM-015 | Code review, strict compile and ASan/UBSan; actual single-owner/RTOS integration deferred |
| HM-016 | Real local host/regression and target runner, pending |

Test program groups: initial state/counts; all diagnostic codes; recovery; saturation; invalid inputs/atomicity; repeated cycles. Real classifier must supply an error-level communication code and a critical operational code for directed tests; if the actual frozen table does not, inspect the discrepancy before changing tests or production components.

After success, attach actual host and target reports and complete final traceability. Target smoke code is linked but not executed unless separately run. Static stack frames exclude external classifier, libraries and RTOS overhead. No flight qualification or physical hardware claim.
