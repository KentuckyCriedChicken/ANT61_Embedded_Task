
#ifndef PARSER_INTERNAL_H
#define PARSER_INTERNAL_H

#include "expression_parser.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Fixed storage limits. */
#define PARSER_MAX_TOKENS         PARSER_MAX_EXPRESSION_LENGTH
#define PARSER_MAX_OPERATORS      PARSER_MAX_TOKENS
#define PARSER_MAX_OPERANDS       PARSER_MAX_TOKENS

/* Mathematical token categories. */
typedef enum {
    TOKEN_NUMBER = 0,
    TOKEN_ADD,
    TOKEN_SUBTRACT,
    TOKEN_MULTIPLY,
    TOKEN_DIVIDE,
    TOKEN_UNARY_PLUS,
    TOKEN_UNARY_MINUS,
    TOKEN_SQRT,
    TOKEN_LEFT_PAREN,
    TOKEN_RIGHT_PAREN
} token_type_t;

/* A single mathematical token. */
typedef struct {
    double value;
    token_type_t type;
    uint16_t position;
} token_t;

/* Fixed-capacity parser workspace. */
typedef struct {
    token_t infix[PARSER_MAX_TOKENS];
    token_t postfix[PARSER_MAX_TOKENS];

    uint32_t operator_stack[PARSER_MAX_OPERATORS];
    double operand_stack[PARSER_MAX_OPERANDS];

    size_t infix_count;
    size_t postfix_count;
} parser_workspace_t;

/*
 * Internal buffer contract:
 * Required pointers must be valid.
 * Buffers must not overlap.
 * Capacities are measured in elements, not bytes.
 * Output token counts are zero on failure.
 * Scratch buffers may be modified on failure.
 * The error pointer is optional.
 */

/* Stage 1: Convert expression bytes into infix tokens. */
parser_status_t parser_tokenize(
    const char *expression,
    size_t length,
    token_t *tokens,
    size_t token_capacity,
    size_t *token_count,
    parser_error_t *error
);

/* Stage 2: Convert infix tokens into postfix tokens. */
parser_status_t parser_to_postfix(
    const token_t *infix,
    size_t infix_count,
    size_t expression_length,
    token_t *postfix,
    size_t postfix_capacity,
    size_t *postfix_count,
    uint32_t *operator_stack,
    size_t operator_capacity,
    parser_error_t *error
);

/* Stage 3: Evaluate postfix tokens. */
parser_status_t parser_evaluate_postfix(
    const token_t *postfix,
    size_t postfix_count,
    double *operand_stack,
    size_t operand_capacity,
    double *result,
    parser_error_t *error
);

#endif /* PARSER_INTERNAL_H */
