# ANT61 project continuation — 30 December 2026

## Resume instructions
Upload this file, Project_Roadmap.md, Task_Requirements.md and the current repository documentation and source files to a new chat. Treat this file as the latest schedule/status baseline. Do not restart completed lessons or implementation. Local repo reported as C:\Users\legion\Documents\ANT61_Embedded_Task; verify actual working directory. Manual VS Code / PowerShell workflow; no Codex dependency. Keep explanations concise, group decisions, test each component independently, approve before moving on. Update daily progress Markdown.

## Current status (30 December 2026)
- Module 1 packet handling CLOSED and frozen after FIN-020 approval (ADR-184). All 151 criteria accepted; see actual final report for evidence.
- Module 2 expression parser CLOSED at Step 3.2.7. PAR-001–026 and ADR-191–279 approvals/implementation history retained in the project records. All independent stages and integration tests/regressions passed according to user verification. Target compilation/linking and static resource assessment completed; target runtime not run.
- Steps 3.2.2 tokeniser, 3.2.3 Shunting Yard, 3.2.4 postfix evaluator, and 3.2.5/3.2.6 public parser and internal integration are accepted. No need to repeat these steps unless regression identifies a genuine defect.
- 29 Dec accelerated milestone complete: PAR-001–026 matrix mapped, 4 KiB provisional Board B evaluation-task stack approved, parser functionality frozen. Final closure report: documentation/test_reports/Expression_Parser_Final_Report.md.
- Isolated target resources: 4,015 B flash code, 5,640 B static DRAM (.bss), 0 B module .data, 9,655 B combined linked contribution; host workspace 5,648 B. Conservative parser-owned stage frame sum max 560 B (excludes external libraries and task overhead), not measured peak stack.
- Target smoke/runtime, latency, actual FreeRTOS stack high-water mark, final fault-injection testing and physical hardware checks remain outstanding. No flight-qualification claim.
- Module 3 error handling CLOSED at Step 3.3, based on user-reported Release/ASan+UBSan and packet/parser regression passes and supplied corrected ESP32-S3 size/stack output. User approved ADR-280–295 and ERR-001–020 explicitly; their instruction to update documentation and proceed to health monitoring authorizes closing Step 3.3. ADR-296–304 dispositions recorded in the final report; no separate verbatim numbered approval received.
- Error handler implementation: error_describe(), error_code_name(), error_from_parser_status(), error_from_packet_status(); immutable diagnostic table, no mutable globals, no heap or recursion; classification/recovery recommendations only, caller executes actions. Do not change frozen parser or packet APIs.
- Error handler target linked contribution: 602 B flash (282 B code + 320 B read-only data), 0 B static RAM/IRAM. Largest compiler-reported frame 64 B; conservative nested own-module chain 96 B; not whole-task runtime measurement. First root ESP32 build failed to link (missing app_main); isolated ESP32 build succeeded but wrong target. Resolved by setting $env:IDF_TARGET = "esp32s3" in ESP-IDF PowerShell, then explicitly selecting correct isolated project, fullclean/set-target/build. Final sdkconfig target confirmed esp32s3. UTF-8 console artifact did not invalidate numeric rows.
- Module 4 health monitoring independently VERIFIED and frozen to proceed (ADR-305–318, HM-001–016). Real Windows report 56,176 checks each Release/ASan+UBSan, packet 11/11 suites each, all parser regressions and error handler 50,202 assertions each. Correct isolated ESP32-S3 link: 946 B direct flash, 0 B module-owned static RAM; maximum individual static stack frame 64 B; all nine static frame sizes sum 352 B excluding external calls, not runtime peak. Host context/snapshot/event 200/216/16 B. User directed communications after reviewing evidence; no separate individually numbered health closure ADRs. Original reports retained, see documentation/test_reports/Health_Monitor_Final_Report.md.
- Module 5 communications handling: ADR-319–332 explicitly approved. Supplied actual frozen packet/health/error headers and packet validator. Step 3.5.2 production, host/target tests, docs and continuation prepared in ANT61_Communications_Implementation.zip. Preliminary Linux GCC fixture preflight 67,550 checks in each Release/ASan+UBSan, 2,000 mixed cycles, 11 groups; leak detection disabled in fixture environment. User's actual frozen sources not all available for execution here; Windows and ESP32-S3 verification pending. Host 872 B context, 176 B TX copy, 136 B evaluation job, 152 B outcome (not target measurements). No code in frozen modules replaced.
- Four of five independent modules verified. Remaining: verify/close communications, then Board A/B FreeRTOS/UART/Wokwi integration and end-to-end verification. No physical testing or flight qualification claimed.

## Exact next action

Merge new communications package into Windows repo, preserve newer docs. Save all files (Ctrl+K then S), run tests/test_communications/run_communications_tests.ps1 from root in normal PowerShell (real frozen sources, Release, sanitizer, all prior regressions). Run tests/target_communications/run_communications_target.ps1 in ESP-IDF terminal. Upload newest communications_host_verification_*.txt and communications_target_report_*.txt. Map COM-001–026 (derived criteria), inspect actual target resource usage and obtain formal approval before integration. No new feature creep.

Communications baseline: directory components/communications_handling. Public interface and exact state mapping in communications_handling.h. APIs comms_init/tick/receive, comms_take_tx and comms_tx_complete(token, sent, now), comms_transport_fault, comms_a_start_session/submit/take_outcome, comms_b_take_job/return_job/complete_eval, comms_result_value. All calls on single communication owner. A has 7 states, B has 5, separate bounded RX/TX. 200 ms confirmed-transmission wait; 3 retransmissions; 50 ms absolute frame timeout; 1000 ms recovery; 200 ms TX watchdog (refinement). Session fresh nonzero; request 0 handshake, 1–65535 expressions, fresh session before wrap; keep latest exact cache, previous session rejection bounded; BUSY does not extend deadline. Provisional protocol-error payload registry 1 conflict, 2 stale ID, 3 bad ID. Review refinements at closure; original exact FSM state labels not supplied, implemented mapping preserves counts and approved behaviours.

Integration: communication task exclusively owns context; application task gets copied tagged job and posts completion (use return_job only if delivery definitely failed). Health task alone updates health context; producers copy events to bounded queue and track drop count via separate synchronized path. Transport claim/complete must report actual full-frame TX, quiesce/flush an old physical operation after watchdog/failure, handle stale tokens, resynchronise with delimiter. Timeouts do not prove physical cancellation. Board A adapter supplies fresh unique session (no persistent authentication/replay protection). No automatic hardware reset; honor critical latch. Real FreeRTOS queue/task ownership, UART and Wokwi tests, target runtime/high-water and advanced FDIR remain outstanding. A hung worker causes bounded A timeout but is not forcibly cancelled.

At each batch tell the user to save all files (VS Code Ctrl+K then S) before running tests. When building isolated ESP32-S3 projects, first confirm current directory and $env:IDF_TARGET = "esp32s3"; fail fast if sdkconfig target is not esp32s3 or any command fails. Do not build the repository root instead. Keep build and size evidence in the intended isolated test project.

## Technical baseline
- ESP32-S3, simulation-first Wokwi, two-board request/response. No physical hardware evidence. ANT61 Beacon public architecture is inspiration only.
- Parser explicit length 1–128 bytes; 128 tokens/operators/operands; double; + - * / sqrt, nested parentheses, decimals and unary signs; unary precedence 3 right associative, multiply/divide 2 left, add/subtract 1 left. ASCII whitespace only; no implicit multiplication, exponentiation or scientific notation.
- Fixed bounded workspace, no allocation/recursion, no mutable global state in internal converter. Public parser exclusive application-task ownership, not reentrant. Structured errors, zero-based positions, SIZE_MAX unavailable; EOF may be length. Public result unchanged on failure. Evaluator handles zero division, negative sqrt and nonfinite results. Tolerance abs(actual-expected) <= 1e-12 + 1e-12*abs(expected).
- Shunting Yard stores uint32_t infix indices; zero published postfix count on failure; scratch may change; reuse workspace. Exact error positions follow ADR-235/current implementation and requirements. Check actual headers before generating tests.
- Host compiler path: $env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin; strict flags -std=c11 -Wall -Wextra -Wconversion -Werror; Release -O3 -DNDEBUG; sanitizer -O1 -g "-fsanitize=address,undefined" -fno-sanitize-recover=all -fno-omit-frame-pointer. Quote comma-containing flag in PowerShell. llvm-objdump -t alternative to llvm-nm.
- Core reliability: bounded framing, CRC, request IDs, timeouts, retries, basic counters and recovery; preserve approved protocol details from actual repo.

## Approved accelerated decisions
| ADR | Decision |
|---|---|
| 241 | Deadline-driven development |
| 242 | Remove mandatory quizzes and lengthy theory |
| 243 | Consolidate component implementation and tests |
| 244 | Retain independent tests and personal verification |
| 245 | 300 generated Shunting Yard cases, retain directed boundaries/errors |
| 246 | Essential health monitoring and basic FDIR only |
| 247 | Consolidated documentation/evidence and daily progress updates |
| 248 | Freeze new features after successful integration |
| 249 | Submit 2 Jan; 3 Jan contingency |

ADR-233–240 also approved: integrated structural validation; token-count consistency; current error positions; zero output count on failure; workspace reuse; direct malformed-token tests; evaluator-only mathematical errors; mandatory boundary/guard/sanitizer/recovery tests.

## Closure decisions
ADR-271–279 approved on 29 December: isolated target build accepted; retain separate target verification app and fixed workspace; static stack assessment accepted; provisional 4 KiB Board B evaluation-task stack; runtime latency/high-water deferred until integration; PAR-001–026 traceability complete; freeze parser; document scope and limitations. See closure report for mappings. Health monitoring independent verification complete; user authorised continuing. Communications ADR-319–332 explicitly approved, implementation refinements pending review at closure.

### Error handler checkpoint
- ADR-280–295 and ERR-001–020 expressly approved. See documentation/Error_Handler_Requirements.md and documentation/test_reports/Error_Handler_Final_Report.md.
- ADR-296–304 dispositions documented following user's instruction to close/update and proceed; the last nine IDs were proposed, not separately approved individually. Formal explicit wording is preserved in the report.
- Runtime classifier latency, actual task-stack high-water and physical testing remain deferred; no target smoke checks claimed executed.
- Useful approved communications baseline: UART with custom reliability, variable-length packets/COBS frame delimiter, CRC-16/IBM-3740, implicit ACK; Board A seven-state and Board B five-state nonblocking FSMs; independent bounded COBS receiver; last completed transaction cached, duplicate suppression, conflicting request rejection, session/request IDs on eval completion. Initial 200 ms transaction/handshake timeout, three retransmissions after initial attempt, 50 ms frame timeout, 1,000 ms recovery interval, fixed timeouts. Queue sets subject to platform verification. Comms task owns transaction state. Preserve actual protocol details from repo.

## Schedule
| Date | Focus | Hours | Exit milestone |
|---|---|---:|---|
| 29 Dec | Shunting Yard tests, evaluator, public parser/integration, host verification, target build and closure | 8 planned | **Complete — Module 2 closed** |
| 30 Dec | Error handling (completed early on 29 Dec); health monitoring; communications; independent tests; integration preparation | 8 originally planned | Four of five modules verified; communications package ready, local verification pending |
| 31 Dec | Board applications (2h); FreeRTOS/UART integration (2h); Wokwi (1.5h); end-to-end tests (1.5h); fixes (1h) | 8 | Working two-board system |
| 1 Jan | Fault injection (2h); regression (1.5h); essential measurements (1h); design/report (2h); log (0.5h) | 7 | Verified system and documentation |
| 2 Jan | README (1h); presentation (1.5h); assessment/disclosure (1h); clean build/package (1h); submit (0.5h) | 5 | Submission complete |
| 3 Jan | Emergency contingency only | — | Hard deadline 15:59 Bahrain / 23:59 AEDT |

Total planned focused work: 36 hours. Estimates are aggressive and conditional on integration progress. Protect core functionality, essential tests and submission deliverables; cut optional benchmarking and advanced FDIR first. Written assessment availability must be checked.

## Submission gate
Source repo or ZIP, design document/slides, recorded presentation up to three minutes (demo, key decision and rejected alternative, problem and resolution), written assessment if received, accurate AI disclosure. Verify corrected submission link and instructions. Do not claim flight qualification or physical verification. Keep actual logs and limitations.

## Known limitations of this snapshot
The local Windows repository, full ADR register and entire production source tree were not accessible for direct edits or execution here. Previously supplied health reports were reviewed; actual communications reports are pending. This document is an updated copy of the uploaded continuation, not a substitute for local evidence. See closure report for verified target-resource results and evidence limits. Schedule estimates are not guarantees.
