
# Expression Parser Requirements

Project: ANT61 Embedded Internship Task
Module: Expression Parser
Version: 1.0
Status: Proposed — pending formal baseline approval
Date: 2026-12-27

## 1. Purpose

The expression parser evaluates mathematical expressions
received by Board B and returns a double-precision result
or structured error information.

The module is independent of communication, packet handling,
hardware drivers and FreeRTOS.

## 2. Functional Requirements

| ID | Requirement |
|---|---|
| PAR-001 | Accept an expression through a character buffer and explicit length. |
| PAR-002 | Support expressions between 1 and 128 bytes. |
| PAR-003 | Support addition, subtraction, multiplication and division. |
| PAR-004 | Support the sqrt() function. |
| PAR-005 | Support nested parentheses. |
| PAR-006 | Support integers and decimal numbers. |
| PAR-007 | Support unary positive and negative operators. |
| PAR-008 | Apply correct operator precedence and associativity. |
| PAR-009 | Support permitted whitespace. |
| PAR-010 | Detect malformed mathematical expressions. |
| PAR-011 | Detect unsupported characters and operations. |
| PAR-012 | Detect division by zero. |
| PAR-013 | Detect square roots of negative numbers. |
| PAR-014 | Detect numerical overflow and non-finite results. |
| PAR-015 | Return structured error information, including position where applicable. |
| PAR-016 | Preserve the caller's result on unsuccessful evaluation. |

## 3. Non-Functional Requirements

| ID | Requirement |
|---|---|
| PAR-017 | Use double-precision arithmetic. |
| PAR-018 | Avoid dynamic memory allocation. |
| PAR-019 | Avoid recursion. |
| PAR-020 | Use bounded token and operand storage. |
| PAR-021 | Prevent out-of-bounds memory access. |
| PAR-022 | Remain independent of UART, packet handling and FreeRTOS. |
| PAR-023 | Support independent host-based testing. |
| PAR-024 | Support repeated evaluations without stale parser state. |
| PAR-025 | Support ESP32-S3 compilation. |
| PAR-026 | Use a parsing algorithm with linear time and space complexity relative to expression length. |

## 4. Supported Syntax

- Addition, subtraction, multiplication and division.
- Unary positive and negative operators.
- Square root using sqrt(expression).
- Nested parentheses.
- Integer and decimal literals.
- Leading or trailing decimal points with at least one digit.
- Consecutive unary operators.
- ASCII space, horizontal tab, carriage return and line feed
  between tokens.

Whitespace does not join separated number fragments or
function-name fragments.

## 5. Unsupported Syntax

- Scientific notation.
- Exponentiation.
- Implicit multiplication.
- Variables.
- Trigonometric functions.
- Complex numbers.
- Embedded null bytes.
- Unsupported control characters and non-ASCII characters.

## 6. Operator Rules

| Operator | Precedence | Associativity |
|---|---:|---|
| Unary plus and minus | 3 | Right |
| Multiplication and division | 2 | Left |
| Binary addition and subtraction | 1 | Left |

Parentheses override ordinary precedence.
The sqrt function is applied after its argument is processed.

## 7. Public Interface

The public function is evaluate_expression(), declared in
components/expression_parser/include/expression_parser.h.

The input length is explicit.
Null termination is not required.
The expression and result pointers are required.
The error pointer is optional.
Input and output objects must not overlap.

The numerical result is modified only on successful evaluation.
The caller must check the returned status before using the result.

## 8. Internal Architecture

1. Tokenisation.
2. Shunting Yard conversion to postfix notation.
3. Postfix evaluation.
4. Result validation and publication.

The internal interfaces are declared in parser_internal.h.

## 9. Memory and Concurrency

- Maximum expression length: 128 bytes.
- Maximum token count: 128.
- Maximum operator stack capacity: 128.
- Maximum operand stack capacity: 128.
- No dynamic allocation.
- No recursion.
- Fixed-capacity static workspace.
- Exclusive ownership by Board B's application task.
- Public parser is not reentrant or thread-safe.

Internal functions receive explicit buffers and capacities.

## 10. Error Handling

The parser reports structured status codes and zero-based
error positions where applicable.

SIZE_MAX indicates an unavailable error position.

Unexpected end-of-input may be reported at the expression length.

The current packet protocol supports optional error positions
from 0 through 127. Unrepresentable positions are omitted
during later error-response mapping.

Mathematical errors are application errors and do not
automatically indicate communication or hardware failure.

## 11. Numerical Policy

Arithmetic uses double precision.

Division by zero is detected using exact zero comparison.
Square roots of negative numbers produce domain errors.
Non-finite numerical results are rejected.

Numerical verification uses:

abs(actual - expected) <= 1e-12 + 1e-12 * abs(expected)

Additional directed tests will cover numerical boundary cases.

## 12. Verification Strategy

- Independent component unit testing.
- Valid and invalid expression testing.
- Boundary and capacity testing.
- Independent numerical reference comparisons.
- AddressSanitizer and UndefinedBehaviorSanitizer.
- Repeated evaluation and recovery testing.
- ESP32-S3 compilation and isolated linking.
- Memory and performance measurements at module closure.
- Personal verification and formal approval.

Each requirement will be mapped to implementation and
verification evidence in the final module report.

## 13. Limitations

This module is an Earth-based engineering proof of concept.
It is not flight-qualified software.

Full firmware integration, target runtime measurements
and physical hardware verification are deferred.

ANT61 Beacon provides architectural inspiration for
predictable resource usage and fault-aware operation.
No proprietary ANT61 parser implementation is assumed.
