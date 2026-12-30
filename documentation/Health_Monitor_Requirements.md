# Health monitoring requirements and architecture — Step 3.4

Date: 30 December 2026  
Status: accepted to proceed by user instruction; implementation package prepared, local verification pending.

Original design rationale: Health_Monitor_Design_Proposal.md (29 December 2026). ADR-305–318 and HM-001–016 were proposed there; the user instructed proceeding with Step 3.4.2. Do not record module closure until personal verification and approval.

## Requirements

| ID | Requirement |
|---|---|
| HM-001 | Initialise a caller-owned board context with zero counters, healthy state and an explicit starting timestamp. |
| HM-002 | Count complete transmitted frames and valid decoded received frames. |
| HM-003 | Count terminal local expression evaluation outcomes; record one associated diagnostic for each failed evaluation. |
| HM-004 | Count actual successful retransmissions independently from timeout events and TX frame counts. |
| HM-005 | Reuse the error handler to classify and count diagnostic identifiers, including normalised unknown codes, excluding NONE. |
| HM-006 | Distinguish application diagnostics from operational faults without degrading health for application errors. |
| HM-007 | Preserve the last diagnostic and last operational fault, including timestamps and validity indicators. |
| HM-008 | Use explicitly supplied monotonic 64-bit millisecond timestamps and report uptime without relying on a platform clock. |
| HM-009 | Saturate all cumulative counters at UINT32_MAX without wraparound. |
| HM-010 | Provide coherent snapshots and independent board contexts under a single-owner contract. |
| HM-011 | Derive healthy, degraded and faulted states from the approved severity/category policy. |
| HM-012 | Clear only verified recovered operational categories; retain counters/history and latch critical state until explicit reinitialisation. |
| HM-013 | Reject invalid arguments, event kinds, applicable fields and backward timestamps without mutating context or published output. |
| HM-014 | Record dropped health event counts and monitoring degradation; integrate observable loss handling outside the event queue later. |
| HM-015 | Remain bounded, portable and independent of UART/FreeRTOS; use no heap allocation, recursion or mutable global state. |
| HM-016 | Support independent host and ESP32-S3 target verification and regression of existing frozen modules. |

## ADR baseline

| ADR | Decision |
|---|---|
| ADR-305 | Implement a portable, independently testable C health monitor; no hardware or RTOS dependency in the core. |
| ADR-306 | Allocate a caller-owned fixed-capacity context per board, not hidden global mutable state. |
| ADR-307 | Use single-owner context updates and a bounded event queue during later RTOS integration. |
| ADR-308 | Expose explicit event recording and snapshot operations. |
| ADR-309 | Count actual frame, local evaluation and retransmission outcomes without double-counting diagnostic events. |
| ADR-310 | Reuse the frozen error handler classification and normalised diagnostic identifiers. |
| ADR-311 | Use saturating 32-bit counters, with fixed per-code storage. |
| ADR-312 | Inject monotonic 64-bit millisecond timestamps and derive uptime. |
| ADR-313 | Provide coherent snapshots and preserve latest diagnostic and operational fault records. |
| ADR-314 | Apply minimal healthy/degraded/faulted policy; application errors and warnings do not degrade operational health. |
| ADR-315 | Require explicit category-specific verified recovery; latch critical faults until controlled reinitialisation. |
| ADR-316 | Account for dropped monitoring events, with a separate synchronized loss path at integration. |
| ADR-317 | Defer console/queue/clock adapters, health packet encoding, persistent logs and advanced FDIR to integration or later scope. |
| ADR-318 | Independently verify, measure and document the module with regression and personal approval before communications development. |

## Implementation clarifications

- Actual supplied frozen error_handler.h: ERR_NONE=0 through ERR_UNKNOWN=19 inclusive, four operational/application categories plus NONE and four severity levels. See actual local header; no new error identifiers.
- Public API: health_init(), health_record_event(), health_snapshot(). Fixed caller-owned health_context_t; independently allocated context per board. The owner supplies monotonic processing timestamps; snapshot reads do not advance the event clock.
- HEALTH_EVENT_RETRY_SENT increments both TX frames and retry count. Do not separately publish TX_FRAME for that same retransmission. HEALTH_EVENT_EVAL_FAILURE increments both failures and its diagnostic. No duplicate diagnostic for the same local failure. A timeout alone is not a retry.
- HEALTH_EVENT_DROPPED increments drop count and flags internal degradation without inventing an error code. Last operational fault means most recent non-application classified diagnostic (including warnings), not necessarily a still-active degradation.
- The classifier normalises unknown codes before per-code indexing. ERR_NONE is invalid in diagnostic/failure events; unused event fields must be zero/NONE. Invalid events/time/output leave existing state unchanged.
- State derives from independent flags plus a critical latch; recover only after verified category-specific recovery. Explicit reinitialisation deliberately resets counters/history and the latch. No autonomous resets or recovery execution.
- The single-owner contract assumes valid initialized non-overlapping objects. No synchronization inside the core; actual FreeRTOS event queue, out-of-band drop collection, clock, logs and wire telemetry deferred.
