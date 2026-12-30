# Approved packet handling requirements

Step 3.1.1 baseline, supplied verbatim by the user for the Step 3.1.7 traceability review.

- PKT-001 — Encode packets using the approved binary format.
- PKT-002 — Decode valid encoded packets.
- PKT-003 — Calculate CRC-16/IBM-3740 correctly.
- PKT-004 — Reject packets with invalid CRC.
- PKT-005 — Implement COBS encoding and decoding.
- PKT-006 — Enforce the 128-byte payload limit.
- PKT-007 — Validate protocol version.
- PKT-008 — Validate message type.
- PKT-009 — Validate payload length and message-specific format.
- PKT-010 — Use explicit big-endian serialisation.
- PKT-011 — Prevent out-of-bounds memory access.
- PKT-012 — Avoid dynamic memory allocation.
- PKT-013 — Return structured error codes.
- PKT-014 — Remain independent of UART and FreeRTOS.
- PKT-015 — Support independent host-based unit testing.
- PKT-016 — Never expose a partially decoded packet as valid.
