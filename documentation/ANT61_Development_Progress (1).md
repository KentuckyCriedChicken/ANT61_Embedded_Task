# ANT61 Embedded Stream — Development Progress

**Last updated:** 26 December 2026  
**Deadline:** 3 January 2027, 11:59 pm AEDT / 3:59 pm Bahrain  
**Budget:** approximately 2 hours/day; 24 hours across 23 December–3 January inclusive.  
**Status:** Day 1 feasibility demonstrated; Day 2 technical design approved through ADR-098. Consolidated roadmap proposed; implementation pending.

## 1. Assessment baseline

Two microcontroller boards exchange a mathematical expression and its evaluated result. Required operations: +, -, *, /, sqrt(), parentheses; the supplied example `-sqrt(2+4.25*8)` → `-6.0` also implies decimals, precedence and unary minus. Earth-based proof of concept, not flight qualification.

Submission: firmware source (GitHub or ZIP), design document or slides, recorded presentation (maximum three minutes: demo, key decision and rejected alternative, problem and response), separate written assessment, AI-use disclosure. Supporting outputs: README, development log and verification report. Baseline is the supplied requirements summary, not independently checked against the original ANT61 PDF.

## 2. Architecture decision records

| ID | Status | Decision | Rationale / trade-off |
|---|---|---|---|
| ADR-001 | Approved | UART with custom reliability protocol | Simple bidirectional link, no external transceiver normally needed; custom framing and reliability demonstrate software design. SPI bandwidth unnecessary; I2C addressing unnecessary; CAN needs transceivers and fragmentation for long Classical CAN payloads. UART requires software reliability. |
| ADR-002 | Approved | Shunting Yard, fixed-size stacks, no parser heap allocation or recursion | Explicit bounded memory and iterative processing; more implementation effort for unary operators and malformed input than recursive descent. External library offers less implementation control. |
| ADR-003 | Approved | ESP-IDF; C planned | User has ESP-IDF experience; native UART and FreeRTOS support. |
| ADR-004 | Approved; basic communication demonstrated | Two simulated ESP32-S3 boards using Wokwi VS Code | Independent firmware and reproducible integration testing; user reports successful two-board PING/PONG; licence duration and ten-transaction evidence not confirmed. |
| ADR-005 | Approved direction | Host tests, two-board simulation, physical ESP32-S3 + laptop | Layered verification; laptop emulates either peer. Physical UART requires suitable USB-UART bridge/adapter; native USB alone is not UART validation. |

## 3. Day 1 — 23 December: research and feasibility

- [x] Research spacecraft onboard communication and fault tolerance.
- [x] Investigate ANT61 Beacon published architecture and interfaces.
- [x] Compare UART, SPI, I2C and CAN; select UART.
- [x] Compare recursive descent, Shunting Yard and external library; select Shunting Yard.
- [x] Confirm user owns one ESP32-S3 and has ESP-IDF experience.
- [x] Select Wokwi VS Code simulation and layered testing direction.
- [x] Demonstrate two independent ESP32-S3 firmware images communicating over UART in Wokwi (user-reported).
- [ ] Record extension version, licence duration and ten consecutive successful transactions.
- [ ] Approve functional/non-functional requirements and scope.

Research findings discussed: spacecraft use multiple interface types; fault detection, isolation and recovery, CRC, sequence identifiers, bounded retries and redundancy are relevant design principles. ANT61 Beacon publicly advertises serial interfaces and recovery/health-monitoring capabilities. Exact proprietary firmware and protocol are unknown. Research links below are leads from the discussion; verify before citing in final submission.

- https://www.nasa.gov/smallsat-institute/sst-soa/small-spacecraft-avionics/
- https://www.ant61.com/beacon
- https://docs.wokwi.com/vscode/project-config
- https://docs.wokwi.com/vscode/esp-idf
- https://ccsds.org/Pubs/133x0b2e2.pdf

## 4. Proposed scope and targets (pending approval)

Core enhancements: packet framing, CRC-16, request IDs, bounded retries, explicit errors, non-blocking communication, recovery, health counters, automated tests. Stretch: redundant UART, failover, watchdog recovery, 10,000 requests, CPU/overhead analysis.

Preliminary targets: 128-byte expression, 115200 baud, double precision, <50 ms normal latency, 200 ms timeout, up to three retransmissions, 1000-request endurance test. All targets require design justification and verification; none are ANT61-mandated numerical limits.

## 5. Original accelerated daily roadmap (superseded by proposed revision below)

| Date | Planned work | Status |
|---|---|---|
| Dec 23–24 | Research, feasibility, requirements | Feasibility demonstrated; scope approval pending |
| Dec 24 | Architecture, packet format, parser design, repository | Pending |
| Dec 25 | UART bring-up | Pending |
| Dec 26 | Parser implementation and tests | Pending |
| Dec 27 | Integration and required example | Pending |
| Dec 28 | Reliability mechanisms | Pending |
| Dec 29 | Fault injection and recovery | Pending |
| Dec 30 | Verification and benchmarking | Pending |
| Dec 31 | Design documentation | Pending |
| Jan 1 | README, presentation, AI disclosure | Pending |
| Jan 2 | Written assessment, final verification | Pending |
| Jan 3 | Contingency and submission | Pending |

Shunting Yard may require additional implementation time; reduce stretch scope before compromising mandatory functionality or verification.

## 6. Open risks and blockers

- Wokwi multi-board operation reported working; licence duration and detailed evidence pending.
- Simulation-only two-MCU demonstration acceptance by ANT61 not confirmed.
- Exact physical board revision and USB-UART bridge availability unknown.
- Written assessment questions and workload not confirmed.
- Preliminary PING/PONG firmware implemented; no final protocol, parser or measured performance evidence yet.

## 7. AI assistance record

ChatGPT assisted with research discussion, protocol/parser comparisons, preliminary requirements, planning and drafting this progress log. User approved UART, Shunting Yard, ESP-IDF and simulation/testing direction. Verify research references and independently understand and validate any future generated code. ChatGPT drafted preliminary feasibility code and a Codex implementation prompt; Codex generated and compiled the two applications and prepared a test report. User manually ran the simulator.

## 8. Daily update template

Append at the end of each completed day: date, objectives, actual work, decisions, research sources, implementation changes, tests (expected/actual/status/evidence), problems and fixes, outstanding risks, AI assistance, next actions and time spent (if reported). Do not mark unperformed tests as passed.

## 9. Day 1 feasibility update — 24 December 2026

Codex reported both ESP-IDF applications compiled, ELF and flash manifest images verified, and SDK activation/build permission issues resolved. Initial automated Wokwi console connection was refused; no transactions captured in that attempt. User subsequently confirmed simulator operation and PING/PONG messages. Exact cause of console refusal and transaction count are unknown. FEAS-001: basic bidirectional communication demonstrated by user report; ten consecutive transactions and screenshots pending. No physical hardware validation. Codex report and source files have not been independently inspected here.

Beacon reference policy: use public ANT61 Beacon architecture and datasheet throughout design, particularly serial communication, health monitoring, fault detection/recovery and redundancy; distinguish inspiration from proprietary implementation.

Next: approve preliminary requirements and scope, then Day 2 architecture. Time spent not reported.

## 10. Day 2 — architecture and detailed design (24–26 December)

Steps 2.1–2.7 approved. Step 2.8 consolidates documentation. No new firmware or tests performed in this design phase.

| ADR | Status | Decision |
|---|---|---|
| ADR-006 | Approved | Layered modular architecture |
| ADR-007 | Approved | Five core modules |
| ADR-008 | Approved | Internal UART abstraction |
| ADR-009 | Approved | Shared ESP-IDF components |
| ADR-010 | Approved | Independently testable parser and packet logic |
| ADR-011 | Approved | Separate recovery policy from health monitoring |
| ADR-012 | Approved | Event-driven communication, error handling and health monitoring |
| ADR-013 | Approved | Combine parsing and evaluation in one module |
| ADR-014 | Approved | Selective FreeRTOS multitasking |
| ADR-015 | Approved | Three application tasks per board |
| ADR-016 | Approved | Initial priorities 5/4/2 |
| ADR-017 | Approved | Event-driven error handling without dedicated task |
| ADR-018 | Approved | Bounded FreeRTOS queues |
| ADR-019 | Approved | One outstanding transaction |
| ADR-020 | Approved | No manual core pinning initially |
| ADR-021 | Approved | Measure stack utilisation |
| ADR-022 | Approved | Nonblocking diagnostic logging |
| ADR-024 | Approved | Variable-length binary packets |
| ADR-025 | Approved | COBS with zero delimiter |
| ADR-026 | Approved | Nine-byte header |
| ADR-027 | Approved | 32-bit session ID and handshake |
| ADR-028 | Approved | 16-bit request ID and session renewal before reuse |
| ADR-029 | Approved | 128-byte maximum payload |
| ADR-030 | Approved | Implicit acknowledgement |
| ADR-031 | Approved | ASCII expression and binary64 result |
| ADR-032 | Approved | Structured error codes with optional position |
| ADR-033 | Approved | Big-endian serialisation |
| ADR-034 | Approved | CRC over decoded header and payload |
| ADR-035 | Approved | Bounded fixed packet buffers |
| ADR-036 | Approved | Remote health reporting secondary |
| ADR-037 | Approved | 115200 baud 8N1 |
| ADR-038 | Approved | CRC over simpler checksums |
| ADR-039 | Approved | CRC-16 |
| ADR-040 | Approved | CRC-16/IBM-3740 |
| ADR-041 | Approved | Portable bitwise C implementation |
| ADR-042 | Approved | Standard vectors and independent Python verification |
| ADR-043 | Approved | Benchmark before optimisation |
| ADR-044 | Approved | Discard CRC-invalid packets without NACK |
| ADR-045 | Approved | Retain 68 preliminary edge cases |
| ADR-046 | Approved | Nonblocking event-driven FSMs |
| ADR-047 | Approved | Seven-state client FSM |
| ADR-048 | Approved | Five-state server FSM |
| ADR-049 | Approved | Independent bounded COBS receiver FSM |
| ADR-050 | Approved | Cache most recent completed transaction |
| ADR-051 | Approved | Suppress duplicates and reject conflicting IDs |
| ADR-052 | Approved | 200 ms transaction and handshake timeout initially |
| ADR-053 | Approved | Three retransmissions after initial attempt |
| ADR-054 | Approved | 50 ms frame timeout and 1000 ms recovery interval initially |
| ADR-055 | Approved | Fixed transaction timeouts |
| ADR-056 | Approved | Queue sets subject to platform verification |
| ADR-057 | Approved | Exclusive communication task state ownership |
| ADR-058 | Approved | Tag evaluation events with session and request IDs |
| ADR-059 | Approved | Expand register to 80 cases |
| ADR-060 | Approved | Beacon-inspired FDIR |
| ADR-061 | Approved | Four severity levels |
| ADR-062 | Approved | Progressive fault-specific recovery |
| ADR-063 | Approved | Separate recovery policy and health monitoring |
| ADR-064 | Approved | Automatic session recovery |
| ADR-065 | Approved | No automatic resubmission of failed transactions |
| ADR-066 | Approved | Finish obsolete evaluations and discard results |
| ADR-067 | Approved | Bounded BUSY handling |
| ADR-068 | Approved | ESP-IDF watchdog facilities |
| ADR-069 | Approved | Structured health counters and diagnostic events |
| ADR-070 | Approved | RAM counters and laptop logs |
| ADR-071 | Approved | Redundant UART stretch goal |
| ADR-072 | Approved | Automated fault injection |
| ADR-073 | Approved | Expand register to 96 cases |
| ADR-074 | Approved | Core recovery over optional enhancements |
| ADR-075 | Approved | Independent module development |
| ADR-076 | Approved | Unit tests before integration |
| ADR-077 | Approved | Hardware-independent core logic and FSMs where practical |
| ADR-078 | Approved | Incremental integration |
| ADR-079 | Approved | FreeRTOS after core validation |
| ADR-080 | Approved | Basic FDIR initially |
| ADR-081 | Approved | Advanced FDIR iteratively during fault testing |
| ADR-082 | Approved | Approval before Codex moves to next module |
| ADR-083 | Approved | Full regression testing |
| ADR-084 | Approved | Separate tokenizer, Shunting Yard and evaluator |
| ADR-085 | Approved | Basic grammar with unary operators and whitespace |
| ADR-086 | Approved | 128-byte expression limit |
| ADR-087 | Approved | Fixed-capacity arrays and stacks |
| ADR-088 | Approved | No parser heap allocation or recursion |
| ADR-089 | Approved | Static workspace outside task stack |
| ADR-090 | Approved | Exclusive evaluation task ownership |
| ADR-091 | Approved | Double precision |
| ADR-092 | Approved | Absolute and relative test tolerances |
| ADR-093 | Approved | Structured errors and explicit length |
| ADR-094 | Approved | Parser independent of UART and RTOS |
| ADR-095 | Approved | Independent tests for parser stages |
| ADR-096 | Approved | Measure memory and timing before optimisation |
| ADR-097 | Approved | Expand register to 112 cases |
| ADR-098 | Approved | Defer scientific notation, exponentiation and extra functions |
| ADR-023 | Working proposal; not separately approved | Maintain edge-case verification register |

## 11. Implementation baseline

Five shared components: packet_handling (CRC, COBS, codec); expression_parser (Board B only: tokenizer, Shunting Yard, evaluator); error_handling (classification and recovery policy); health_monitor (diagnostics); comms_handling (UART abstraction, client/server/RX FSMs). Each board has independent main.c and firmware. Communication task owns transaction state, priority 5; application task priority 4; health task priority 2. Initial stacks 4096/8192/3072 bytes; queues UART 16, application/request 4, result 4, diagnostics 32. These allocations are provisional. Queue sets require platform verification. Diagnostic events must not block communication.

Packet: version (1 byte), type (1), session ID (4), request ID (2), payload length (1), payload (0–128), CRC (2). Big endian. Maximum decoded 139 bytes, encoded 140, wire 141 including zero delimiter. CRC-16/IBM-3740: poly 0x1021, init 0xFFFF, refin/refout false, xorout 0, check 123456789 = 0x29B1. Types proposed: HELLO 0x01, HELLO_ACK 0x02, EXPR_REQUEST 0x10, EXPR_RESULT 0x11, EXPR_ERROR 0x12, BUSY 0x13, PROTOCOL_ERROR 0x14, optional HEALTH_REQUEST 0x20 and HEALTH_RESPONSE 0x21. Validate decoded size and CRC before trusting identifiers. Exact error payload and interfaces to be finalised at module gate. No NACK for corrupt frames.

Client states: INIT, ESTABLISH_SESSION, IDLE, SEND_REQUEST, WAIT_RESULT, RETRY, LINK_FAULT. Server: INIT, WAIT_SESSION, IDLE, PROCESSING, SEND_RESPONSE. RX: WAIT_DATA, ACCUMULATE, VALIDATE_FRAME, DISCARD_UNTIL_ZERO. Duplicate active requests do not re-evaluate; completed duplicates resend cached result. Cache before transmission. Reject stale or conflicting IDs. New session invalidates old results; old evaluation retains workspace until completion. No exactly-once guarantee across reset. Deadlines must be wrap-safe and BUSY must not extend retries indefinitely. Session recovery must not silently resubmit failed expressions.

Parser supports + - * / sqrt(), parentheses, decimals, unary signs, whitespace, leading/trailing decimal points. Reject implicit multiplication, embedded NUL, unsupported functions and invalid syntax. Separate tokenizer, conversion and evaluation; fixed 128-entry arrays proposed. Workspace estimate 5761 bytes excluding padding/metadata; measure actual sizeof. Explicit input length, structured error and optional position. Initial numerical tolerance abs 1e-12 plus rel 1e-12, case-specific checks as needed. Reject division by zero, negative square root and nonfinite results.

FDIR: basic validation, bounded retries, duplicate suppression, session recovery and logs first. Advanced watchdog, peripheral recovery, resource exhaustion and repeated fault escalation during fault injection. Redundant UART remains stretch. No flight qualification or proprietary Beacon implementation claims.

## 12. Revised roadmap — proposed 26 December

| Date | Work | Gate |
|---|---|---|
| Dec 26 | Packet handling | CRC/COBS/codec unit tests |
| Dec 27 | Expression parser | Stage and full parser unit tests |
| Dec 28 | Basic error handling and health monitor | Independent tests |
| Dec 29 | Communication handling | Host FSM tests and UART adapter checks |
| Dec 30 | FreeRTOS and integration | Two-board end-to-end demonstration |
| Dec 31 | Fault injection and advanced FDIR | Recovery evidence and regression |
| Jan 1 | Final verification | Endurance, latency, physical-board checks |
| Jan 2 | Submission preparation | Source, design report/slides, video, AI disclosure |
| Jan 3 | Contingency and submission | Submit before 3:59 pm Bahrain |

Each module gate: requirements/interfaces, alternatives, user approval, focused Codex prompt, code review, independent tests, defect fixes/retest, approval for integration, update log. Do not proceed automatically. Core first; stretch only after core verification. Two hours/day may be insufficient; reserve extra time for integration. Written assessment status unknown.

## 13. Verification and evidence status

112 preliminary edge cases discussed (not executed); consolidate into a traceable register during implementation. Groups: parser grammar/numerics/bounds; CRC/COBS/packet validation; transaction/session/duplicate handling; concurrency/queues/deadlines; resets/disconnection/recovery; watchdog/resources/endurance. Test records must include ID, input/setup, expected, actual, status, evidence and defect/retest. FEAS-001 only: both firmware builds reported successful by Codex, basic PING/PONG user-reported; ten consecutive transactions and physical validation not confirmed. No final protocol or parser implementation yet. Formal requirements baseline approval, original task PDF confirmation, Wokwi licence, physical UART adapter, written assessment and research source verification remain open. Normal latency <50 ms and 1000-request endurance are provisional targets, not measured results.

## 14. Day 2 AI assistance and next action

ChatGPT assisted in architecture comparisons, protocol and CRC selection, FSM design, FDIR, parser design, edge-case identification and planning. User explicitly approved ADR-006–022 and ADR-024–098; ADR-023 remains a working proposal. No new Codex execution or source changes verified in Day 2. Time spent not reported. Next: approve revised roadmap, begin packet_handling design gate with CRC implementation and independent tests. Maintain this Markdown at the end of each development day.
