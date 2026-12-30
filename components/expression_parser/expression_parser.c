#include "parser_internal.h"

/*
 * Shared, fixed-capacity workspace.
 *
 * Owned exclusively by the application task responsible
 * for expression evaluation.
 *
 * This module is not reentrant or thread-safe.
 */
static parser_workspace_t workspace;

static parser_status_t report(
    parser_error_t *error,
    parser_status_t status,
    size_t position
)
{
    if (error != NULL) {
        error->status = status;
        error->position = position;
    }

    return status;
}

parser_status_t evaluate_expression(
    const char *expression,
    size_t length,
    double *result,
    parser_error_t *error
)
{
    /* Validate required public arguments. */
    if (expression == NULL || result == NULL) {
        return report(
            error,
            PARSER_ERR_NULL_ARGUMENT,
            PARSER_NO_POSITION
        );
    }

    /* Enforce the public expression length contract. */
    if (length == 0u ||
        length > PARSER_MAX_EXPRESSION_LENGTH) {
        return report(
            error,
            PARSER_ERR_LENGTH,
            PARSER_NO_POSITION
        );
    }

    /* Reset logical workspace state. */
    workspace.infix_count = 0u;
    workspace.postfix_count = 0u;

    /* Stage 1: Tokenisation. */
    parser_status_t status = parser_tokenize(
        expression,
        length,
        workspace.infix,
        PARSER_MAX_TOKENS,
        &workspace.infix_count,
        error
    );

    if (status != PARSER_OK) {
        return status;
    }

    /* Stage 2: Infix-to-postfix conversion. */
    status = parser_to_postfix(
        workspace.infix,
        workspace.infix_count,
        length,
        workspace.postfix,
        PARSER_MAX_TOKENS,
        &workspace.postfix_count,
        workspace.operator_stack,
        PARSER_MAX_OPERATORS,
        error
    );

    if (status != PARSER_OK) {
        return status;
    }

    /* Stage 3: Postfix evaluation. */
    double calculated_result = 0.0;

    status = parser_evaluate_postfix(
        workspace.postfix,
        workspace.postfix_count,
        workspace.operand_stack,
        PARSER_MAX_OPERANDS,
        &calculated_result,
        error
    );

    if (status != PARSER_OK) {
        return status;
    }

    /* Publish the result only after complete success. */
    *result = calculated_result;

    return report(
        error,
        PARSER_OK,
        PARSER_NO_POSITION
    );
}