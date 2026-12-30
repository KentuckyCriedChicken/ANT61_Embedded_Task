# Step 3.5 — Communications handling package

Drop-in new component and independent verification. No frozen production source replaced. The four already verified modules must exist locally.

## Install
1. Extract to a temporary folder, merge components/communications_handling, tests/test_communications, tests/target_communications into ANT61_Embedded_Task.
2. Copy new requirements and reports into corresponding documentation locations. Merge Project_Continuation.md/Project_Roadmap.md only if no newer local changes; append the dated progress entry to existing log, do not delete earlier evidence.
3. Inspect source. **SAVE ALL in VS Code (Ctrl+K, then S)** before running either script.

## Host — normal VS Code PowerShell from repository root
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_communications\run_communications_tests.ps1
```

Compiles actual packet_handling.c, crc16.c, cobs.c, error_handler.c, health_monitor.c and new communications module. Uses real local headers; runs strict Release and ASan/UBSan, then existing verified health runner which reruns all four frozen modules. Adds existing LLVM-Mingw bin/ASan DLL directories to process-local PATH (fix for earlier 0xC0000135). No permanent execution policy or PATH change. If paths differ, locate actual existing frozen files, do not replace them. `-SkipRegressions` for debugging only, not acceptance. Read all nested pass summaries. Timestamped report written to documentation/test_reports.

## Target — activated ESP-IDF PowerShell from repository root
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\target_communications\run_communications_target.ps1
```

Script enforces IDF_TARGET=esp32s3, configures isolated project, checks sdkconfig target, builds, captures component sizes, .su stack frames and all linked public symbols, restores prior environment target. Do not build root. Main linked smoke test simulates an exchange, but this script does not execute target firmware or flash hardware. A preliminary host-only smoke test passed using fixtures.

## Personal verification
- Confirm both configurations print ALL COMMUNICATIONS TESTS PASSED and the nested health, packet, parser and error-handler runners have passing results.
- Confirm target report prints PASS ESP32-S3 ISOLATED BUILD AND STATIC RESOURCE COLLECTION, target is esp32s3 and all public functions linked.
- Upload newest `communications_host_verification_*.txt` and `communications_target_report_*.txt` from documentation/test_reports. On failure send first meaningful error and partial report. Do not mark Module 5 closed until these are reviewed.
- No mandatory manual recreation of each directed test. Read the API/requirements, inspect test reports, and verify representative test code (loss/replay, worker session rollover and timeout) personally.

## Important refinements (review at closure)
The user approved ADR-319–332. Selected exact state names (prior names not supplied), 200 ms separate TX watchdog, session/request zero rules, one-byte protocol error codes 1/2/3 from pending registry, previous-session bounded replay rejection, queue-delivery rollback, and best-effort BUSY/protocol replies when TX slot occupied. These preserve the approved architecture and existing codec; full rationale in Communications_Requirements.md.

Core owns no UART, no scheduler and no health global state. Adapter must serialise physical TX, confirm actual complete wire transmission, handle watchdog/quiesce/flush, supply monotonic owner timestamps and fresh session IDs, copy health events with separate loss accounting, and deliver tagged jobs/completions. No actual RTOS queue ownership or Wokwi execution yet. Health critical latch remains intact; system supervisor must enforce policy. Note pending worker watchdog/deadlock handling and no persistent replay protection.

## Resume in another chat
Use latest Project_Continuation.md, Project_Roadmap.md, Task_Requirements.md, communications requirements and actual test reports, existing packet/health/error/parser and communications headers, Wokwi diagram/config and Board A/B main/CMake files. Next step after acceptance is integration, not further core redesign.
