
#include "parser_internal.h"

#include <stdio.h>

/* Compile-time checks. */
_Static_assert(
    PARSER_MAX_EXPRESSION_LENGTH == 128u,
    "Unexpected expression length limit"
);

_Static_assert(
    PARSER_MAX_TOKENS >= PARSER_MAX_EXPRESSION_LENGTH,
    "Insufficient token capacity"
);

_Static_assert(
    PARSER_MAX_OPERATORS >= PARSER_MAX_TOKENS,
    "Insufficient operator capacity"
);

_Static_assert(
    PARSER_MAX_OPERANDS >= PARSER_MAX_TOKENS,
    "Insufficient operand capacity"
);

_Static_assert(
    sizeof(double) == 8u,
    "Expected 64-bit double"
);

_Static_assert(
    __FLT_RADIX__ == 2 &&
    __DBL_MANT_DIG__ == 53 &&
    __DBL_MAX_EXP__ == 1024,
    "Expected binary64 floating-point characteristics"
);

_Static_assert(
    UINT16_MAX >= PARSER_MAX_EXPRESSION_LENGTH,
    "Token position type is too small"
);

int main(void)
{
    printf("=== Parser Interface Verification ===\n\n");

    printf("Maximum expression length: %u bytes\n",
           PARSER_MAX_EXPRESSION_LENGTH);

    printf("Maximum tokens: %u\n",
           PARSER_MAX_TOKENS);

    printf("sizeof(double): %zu bytes\n",
           sizeof(double));

    printf("sizeof(token_type_t): %zu bytes\n",
           sizeof(token_type_t));

    printf("sizeof(token_t): %zu bytes\n",
           sizeof(token_t));

    printf("Alignment of token_t: %zu bytes\n",
           _Alignof(token_t));

    printf("sizeof(parser_error_t): %zu bytes\n",
           sizeof(parser_error_t));

    printf("Infix array: %zu bytes\n",
           sizeof(((parser_workspace_t *)0)->infix));

    printf("Postfix array: %zu bytes\n",
           sizeof(((parser_workspace_t *)0)->postfix));

    printf("Operator stack: %zu bytes\n",
           sizeof(((parser_workspace_t *)0)->operator_stack));

    printf("Operand stack: %zu bytes\n",
           sizeof(((parser_workspace_t *)0)->operand_stack));

    printf("Total workspace: %zu bytes\n",
           sizeof(parser_workspace_t));

    printf("\nAll compile-time interface checks passed.\n");

    return 0;
}
