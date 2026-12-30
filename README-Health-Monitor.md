# Step 3.4.2 — Health monitor implementation package

This is a drop-in package for the existing ANT61_Embedded_Task repository. No source or test of the three frozen modules is included or replaced.

1. Extract into a temporary folder and merge the new components/health_monitor, tests/test_health_monitor, and tests/target_health_monitor directories into the repo root.
2. Compare the supplied Project_Continuation.md and Project_Roadmap.md with your latest local versions. Merge the health checkpoint; preserve any newer changes. Copy the new health docs and append the dated progress entry to your existing log.
3. Open the files, inspect them, then **SAVE ALL (Ctrl+K, then S)** before compiling.

## Host verification — ordinary VS Code PowerShell

From repository root:
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_health_monitor\run_health_monitor_tests.ps1
```

This compiles the actual health monitor and frozen error_handler.c with real project headers using Release and ASan/UBSan. Then reruns the existing packet and parser and error-handler verification scripts. The script auto-discovers a single run*.ps1 under tests/test_error_handler. If multiple exist, use -ErrorHandlerRegressionScript with your actual prior error-handler verification runner; if existing packet/parser paths differ, run the actual prior runners manually and keep their logs. For debugging only, -SkipRegressions runs health independently; regression acceptance is still required.

Check that both modes say ALL HEALTH MONITOR TESTS PASSED and that each existing regression reports its own successful summary. The runner prints the timestamped report path in documentation/test_reports. Strict PowerShell argument arrays quote the combined sanitizer flag.

## Target verification — ESP-IDF PowerShell terminal

Return to repo root, save all files, confirm idf.py --version works, then:
```powershell
.\tests\target_health_monitor\run_health_monitor_target.ps1
```

If script execution policy blocks the direct invocation, use an ESP-IDF terminal with its environment activated and run:
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\target_health_monitor\run_health_monitor_target.ps1
```

The runner enters the isolated target project, temporarily sets IDF_TARGET=esp32s3, sets the target, verifies sdkconfig, builds, captures component sizes, health_monitor.c.su, and map symbol excerpts. It restores the previous target environment on exit. This is not a runtime test. Do not flash hardware for this step. The isolated smoke main ensures all three API functions are referenced, and can be exercised separately later.

## Evidence for closure

Send the actual health_monitor_host_verification_*.txt and health_monitor_target_report_*.txt from documentation/test_reports after the runs. If a runner fails, send the first error plus the corresponding report. At closure, update traceability, resource estimates, progress and continuation before communications.

## Key usage contract

- TX_FRAME: complete non-retry frame sent. RETRY_SENT: complete retry sent (increments both TX and retry). RX_FRAME: valid decoded frame. Count once per actual transmission, not on a timeout.
- EVAL_SUCCESS/EVAL_FAILURE: one terminal local evaluation; failure records one diagnostic. DIAGNOSTIC records a diagnostic only, e.g., remote application failure on Board A. Do not duplicate.
- RECOVERY: verified recovery of one operational category; only clears that category's flag. Critical latch requires controlled reinitialisation.
- DROPPED: count of lost monitoring events, flags internal degradation, not an artificial error code.
- Use monotonic processing time from the owner; context/snapshot are not wire formats. At integration, only owner task updates context; event producers use bounded queue and independent synchronized drop accounting.
- Local package preflight passed with a representative fixture, not the actual production classifier. Windows and ESP-IDF runners have not been executed here. No advanced FDIR, FreeRTOS adapter, on-wire health messages or hardware claims.
