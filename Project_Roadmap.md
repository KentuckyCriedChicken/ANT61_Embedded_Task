# ANT61 Embedded Stream Test Task — Project Roadmap

> Working plan from research through implementation, validation and documentation. Revision 6: communications implementation checkpoint, 30 December 2026; approved accelerated schedule unchanged. Includes presentation preparation. Earlier hardware assumptions are superseded by simulation-first development with no physical hardware currently available.

## Project goal

Build and document a proof of concept in which two microcontroller boards exchange a mathematical expression and its evaluated result. Use two simulated ESP32-S3 boards in Wokwi, subject to successful end-to-end verification.

The priority is a working, understandable and well-tested implementation with a clear record of the engineering process—not an unnecessarily complicated system.

## Guiding workflow

For each substantial design or implementation step, follow this cycle:

**Essential decisions → complete component implementation → consolidated independent tests → personal verification and approval → update development log.**

No mandatory quizzes or per-helper approval gates. See Project_Continuation.md for ADR-241–249 and current progress.

Keep separate records of:

- What ANT61 explicitly requires.
- What we decide to implement.
- What has actually been implemented and tested.
- What remains incomplete or has only been simulated.

## Phase 1 — Research and requirements

**Objective:** Understand the task and identify the technical questions that need decisions before coding.

### Work

1. Extract the functional requirements and submission requirements from the task brief.
2. Define the responsibilities of Board A (sender) and Board B (receiver/evaluator).
3. Research communication options:
   - UART: asynchronous serial, TX/RX wiring, baud rate and framing.
   - I2C: addressing, shared bus and master/controller behaviour.
   - SPI: clocked communication, chip-select and wiring requirements.
4. Research message-stream handling: message boundaries, length fields, delimiters, acknowledgements, timeouts and checksums/CRCs.
5. Research expression parsing:
   - Recursive descent parser.
   - Shunting Yard algorithm.
   - Operator precedence, associativity, parentheses, unary signs and function calls such as `sqrt()`.
6. Confirm which simulation options support the selected ESP32 variant and two independently running firmware applications.
7. Write initial functional and non-functional requirements.

### Questions to resolve

- Which communication method best fits a simple point-to-point demonstration, and why?
- How will the receiver know that an entire expression has arrived?
- What message fields are needed to distinguish a request from a response?
- Which parser approach is easiest to implement, validate and explain within the deadline?
- What can be tested on the one physical board, and what must be tested in simulation?

### Outputs

- Requirements checklist.
- Short research notes with links to sources.
- Comparison table for communication methods and parser approaches.
- Initial list of risks and constraints.
- Development log started.

## Phase 2 — Architecture and implementation design

**Objective:** Turn the selected approach into a design that can be implemented in small, testable pieces.

### Work

1. Draw the system block diagram showing both boards and the bidirectional communication link.
2. Define the software responsibilities on each board.
3. Select the communication method and record why alternatives were not selected.
4. Specify the message format. At minimum, decide how message boundaries and message types are represented. Consider a request identifier, payload length, validation field and response/error status where useful.
5. Define the expected request/response sequence, including what happens when a request is invalid or a response is not received.
6. Design the parser grammar and precedence rules before implementing it.
7. Define buffer sizes and input limits based on an explicit maximum expression length.
8. Create the repository and initial directory structure.

### Outputs

- System architecture diagram.
- Communication protocol specification.
- Parser design / grammar notes.
- Decision record with chosen approach, alternatives and reasons.
- Initial Git repository structure.

## Phase 3 — Development environment and communication bring-up

**Objective:** Prove that two independent firmware applications can exchange data before adding expression evaluation.

### Work

1. Confirm the exact ESP32 board variant and toolchain.
2. Set up the chosen simulation workflow. Wokwi for VS Code is a candidate: its documentation describes two ESP32-family MCUs in one circuit, each running its own firmware. Verify the setup and any access/licensing requirements before committing to it.
3. If useful, run a small single-board firmware test on the physical ESP32 to confirm the toolchain and serial output.
4. Configure UART on the sender and receiver.
5. Test a basic message such as `HELLO`.
6. Verify the receiver can identify a complete message and report it.
7. Add the agreed request/response framing.
8. Add validation and a basic acknowledgement or negative acknowledgement if included in the protocol design.
9. Test repeated messages and missing/incomplete messages.

### Outputs

- Sender and receiver communication firmware.
- Working two-board message demonstration in the selected simulator, if supported.
- Protocol implementation.
- Communication test notes and evidence.

### Exit check

Do not move to full integration until a simple message can be sent, received and responded to consistently.

## Phase 4 — Expression parser development

**Objective:** Implement and test expression evaluation independently of the communication layer.

### Suggested implementation order

1. Parse numeric literals, including decimal values.
2. Implement unary plus and unary minus.
3. Implement multiplication and division.
4. Implement addition and subtraction.
5. Enforce operator precedence and associativity.
6. Implement round brackets and nested expressions.
7. Implement `sqrt()`.
8. Add syntax and mathematical error handling.

Historical alternatives have been resolved: Shunting Yard with fixed-capacity storage was approved and implemented. Module 2 is closed at Step 3.2.7 (host verification and isolated ESP32-S3 compilation/linking; runtime validation deferred).

### Parser test cases to build up

| Case | Expression | Expected result |
|---|---|---:|
| Addition | `5+3` | `8` |
| Precedence | `2+3*4` | `14` |
| Brackets | `(2+3)*4` | `20` |
| Square root | `sqrt(25)` | `5` |
| Unary minus | `-sqrt(16)` | `-4` |
| Nested expression | `sqrt((3+1)*4)` | `4` |
| ANT61 example | `-sqrt(2+4.25*8)` | `-6` |
| Division by zero | `10/0` | Defined error |
| Invalid syntax | `2+*3` | Defined parse error |
| Negative square root | `sqrt(-4)` | Defined domain error |

Compare floating-point values using an appropriate tolerance rather than requiring exact text equality for every decimal result.

### Outputs

- Parser module separated from communications code.
- Parser unit tests.
- Documented grammar, operator precedence and error behaviour.

## Phase 5 — System integration

**Objective:** Connect the parser to the receiver and complete the full request/response cycle.

### Work

1. Pass a validated expression payload from the receiver's communication module to the parser.
2. Convert the parser result or error into a response message.
3. Transmit the response to Board A.
4. Match the response to the original request if request identifiers are part of the protocol.
5. Display or log the result on Board A.
6. Verify the full flow with the ANT61 example.
7. Verify that invalid expressions produce a controlled error response rather than a crash or silent failure.
8. Keep communication, parsing and application logic separated so each module can be tested independently.

### Outputs

- Integrated transmitter and receiver firmware.
- End-to-end demonstration of expression request and result response.
- Updated architecture and implementation notes.

## Phase 6 — Verification and robustness testing

**Objective:** Gather evidence that the solution behaves correctly in normal and failure conditions.

### Test categories

**A. Functional tests**

- Each required arithmetic operator.
- Square root and round brackets.
- Operator precedence and associativity.
- Nested expressions and unary signs.
- ANT61's exact example.

**B. Communication tests**

- Normal request and response.
- Multiple sequential requests.
- Empty, incomplete and malformed messages.
- Unexpected message type or invalid length.
- Invalid checksum/CRC, if implemented.
- Missing response and timeout behaviour, if implemented.

**C. Boundary and error tests**

- Maximum supported expression length.
- Input exceeding the buffer limit.
- Division by zero.
- Square root of a negative number.
- Mismatched parentheses.
- Unsupported characters and malformed function calls.

### Test recording format

For every test, record:

| Field | What to record |
|---|---|
| Test ID | Unique identifier, e.g. `PARSER-01` or `UART-03` |
| Objective | What the test checks |
| Input / setup | Expression or communication scenario |
| Expected result | Expected value or expected error behaviour |
| Actual result | What the firmware did |
| Status | Pass / Fail / Blocked / Not run |
| Evidence | Log, screenshot, serial output or simulation trace |
| Notes | Defect, cause, fix and retest result |

Clearly label whether each result comes from the simulator or physical hardware. Do not describe a simulated two-board test as a physical two-board test.

### Outputs

- Completed test matrix.
- Defect and fix notes.
- Known limitations and unresolved issues.
- Evidence for the design document.

## Phase 7 — Documentation and repository finalisation

**Objective:** Package the implementation and make the design process easy for ANT61 to review.

### A. Design document

Target approximately 6–8 pages, adjusting as needed to keep it clear and evidence-based.

Suggested structure:

1. **Introduction and objectives** — the task, scope and success criteria.
2. **Requirements** — required operations and system behaviour.
3. **Research and alternatives** — communication methods, parser approaches and simulation choices investigated.
4. **System architecture** — board roles, block diagram and data flow.
5. **Communication design** — physical/logical link, message format, validation and error handling.
6. **Parser design** — grammar, precedence, evaluation and error handling.
7. **Implementation decisions** — selected approaches, rejected alternatives and reasoning.
8. **Verification** — test method, results and evidence.
9. **Limitations and future improvements** — what was not implemented and what would be improved with more time or hardware.
10. **LLM-use disclosure** — where and how LLM assistance was used.

### B. Development log

Maintain this throughout the project, not just at the end. For each significant iteration, record:

- Date and objective.
- Research or approach considered.
- Decision and reasoning.
- Implementation change.
- Test performed and result.
- Problem encountered and how it was investigated/resolved.
- Follow-up work.

### C. README and source repository

Suggested structure:

```text
ANT61-Embedded-Test-Task/
├── firmware/
│   ├── transmitter/
│   └── receiver/
├── components/
│   ├── communication/
│   └── expression_parser/
├── tests/
│   ├── parser_tests/
│   └── communication_tests/
├── simulation/
│   ├── diagram.json
│   └── wokwi.toml
├── documentation/
│   ├── design_document.pdf
│   ├── development_log.md
│   └── test_report.md
├── README.md
└── LICENSE
```

Adjust the folders to match the actual toolchain and simulation setup. Do not include generated build files unless they are needed to reproduce the project.

The README should explain:

- What the project does.
- Hardware and simulation setup.
- Toolchain and version assumptions.
- How to build each firmware application.
- How to run the simulation.
- How to run the tests.
- Known limitations.
- Where to find the design document and development log.

### Outputs

- Clean GitHub repository or zipped source folder.
- Design document.
- Development log.
- Test report / test matrix.
- Reproduction instructions.

## 8. Time plan to the deadline — approved revision, 29 December 2026

Supersedes the original calendar. Target submission 2 January; official deadline 3 January 2027, 23:59 AEDT / 15:59 Bahrain.

| Date | Focus | Hours | Exit milestone |
|---|---|---:|---|
| 29 Dec | Remaining Shunting Yard tests; evaluator; public parser and integration; host verification; target compilation and closure | 8 planned | **Complete — Module 2 closed (scope-limited)** |
| 30 Dec | Error handling (completed early on 29 Dec); health monitoring; communications; independent tests and integration preparation | 8 originally planned | Four of five modules verified; communications package ready, local verification pending |
| 31 Dec | Board applications (2h); FreeRTOS/UART integration (2h); Wokwi (1.5h); end-to-end tests (1.5h); fixes (1h) | 8 | Working two-board system |
| 1 Jan | Fault injection (2h); regression (1.5h); essential measurements (1h); design/report (2h); log (0.5h) | 7 | Verified system and documentation |
| 2 Jan | README (1h); presentation (1.5h); assessment/disclosure (1h); clean build/package (1h); submit (0.5h) | 5 | Submission complete |
| 3 Jan | Emergency contingency only | — | Hard deadline 15:59 Bahrain / 23:59 AEDT |

Total planned focused work: 36 hours. Estimates are aggressive and conditional on integration progress. Protect core functionality, essential tests and submission deliverables; cut optional benchmarking and advanced FDIR first. Written assessment availability must be checked.

**Current checkpoint:** Packet handling, expression parser, error handler and health monitor are frozen pending genuine defects. Four of five core modules independently verified; Step 3.4 health monitor actual host and isolated target verification passed. Step 3.5 communications implementation package prepared, personal host/target verification pending. Error handler host and regression passes are user-reported; isolated ESP32-S3 build evidence and static resources recorded. Runtime execution, task stack high-water mark, target timing and physical verification remain outstanding; record integration separately. See Project_Continuation.md and final module reports.

## 9. Priority order if time becomes tight

Protect the essential deliverable before attempting optional improvements:

1. Get two boards exchanging a simple message.
2. Implement and test all required mathematical operations.
3. Complete the end-to-end expression and result exchange.
4. Handle the most important invalid-input and communication-error cases.
5. Record test evidence and document the actual design decisions.
6. Add optional protocol features only if the core system is stable.

Do not claim a test passed unless it was run. If a feature is incomplete, record it clearly as a limitation.

## 10. Live project checklist

- [ ] Requirements and acceptance criteria reviewed.
- [ ] Research notes and source links recorded.
- [ ] Communication options compared.
- [ ] Parser options compared.
- [x] ESP32 variant and toolchain confirmed.
- [x] Simulator verified for two independent boards (basic exchange only).
- [ ] Architecture and protocol documented.
- [x] Basic UART exchange working (user observed PING/PONG in Wokwi).
- [x] Message framing and validation implemented (Module 1; independent verification).
- [x] Parser implemented and unit-tested (Module 2; independent host verification, isolated target build).
- [x] Error handler implemented and independently verified (Module 3, host and isolated target build).
- [x] Health monitoring implemented and independently verified (real host regressions, isolated ESP32-S3 build; target runtime deferred).
- [ ] Communications handling implemented in supplied package; actual host and target independent verification pending.
- [ ] End-to-end integration working.
- [ ] Functional and robustness tests recorded.
- [ ] Simulation versus physical test evidence distinguished.
- [ ] Development log up to date.
- [ ] Design document completed.
- [ ] README and repository checked from a clean state.
- [ ] LLM-use disclosure completed accurately.
- [ ] Follow-up written assessment completed once received.
- [ ] Final files checked and submitted before the deadline.

---

**Primary source:** ANT61, *Embedded Stream Test Task* (two-page PDF supplied by the user). Current project direction is simulation-first using Wokwi. Historical phase descriptions and checklist items are retained as reference, not evidence of completion; see Project_Continuation.md for current status.
