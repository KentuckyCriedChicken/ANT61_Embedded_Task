
#include "parser_internal.h"

#include <math.h>
#include <stdbool.h>

/*
 * Publish structured error information.
 */
static parser_status_t report(
    parser_error_t *error,
    parser_status_t status,
    size_t position)
{
    if (error != NULL) {
        error->status = status;
        error->position = position;
    }

    return status;
}

static bool is_binary_operator(token_type_t type)
{
    return type == TOKEN_ADD ||
           type == TOKEN_SUBTRACT ||
           type == TOKEN_MULTIPLY ||
           type == TOKEN_DIVIDE;
}

static bool is_unary_operator(token_type_t type)
{
    return type == TOKEN_UNARY_PLUS ||
           type == TOKEN_UNARY_MINUS ||
           type == TOKEN_SQRT;
}

parser_status_t parser_evaluate_postfix(
    const token_t *postfix,
    size_t postfix_count,
    double *operand_stack,
    size_t operand_capacity,
    double *result,
    parser_error_t *error)
{
    if (postfix == NULL ||
        operand_stack == NULL ||
        result == NULL) {

        return report(
            error,
            PARSER_ERR_NULL_ARGUMENT,
            PARSER_NO_POSITION);
    }

    if (postfix_count > PARSER_MAX_TOKENS) {
        return report(
            error,
            PARSER_ERR_CAPACITY,
            PARSER_NO_POSITION);
    }

    if (postfix_count == 0u) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }

    size_t stack_count = 0u;

    for (size_t i = 0u; i < postfix_count; ++i) {

        const token_t *token = &postfix[i];

        token_type_t type = token->type;

        /*
         * Numerical operand.
         */
        if (type == TOKEN_NUMBER) {

            if (!isfinite(token->value)) {
                return report(
                    error,
                    PARSER_ERR_OVERFLOW,
                    token->position);
            }

            if (stack_count >= operand_capacity) {
                return report(
                    error,
                    PARSER_ERR_CAPACITY,
                    token->position);
            }

            operand_stack[stack_count] = token->value;

            ++stack_count;
        }

        /*
         * Unary operation.
         */
        else if (is_unary_operator(type)) {

            if (stack_count < 1u) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            double operand =
                operand_stack[stack_count - 1u];

            double value = operand;

            switch (type) {

                case TOKEN_UNARY_PLUS:
                    value = operand;
                    break;

                case TOKEN_UNARY_MINUS:
                    value = -operand;
                    break;

                case TOKEN_SQRT:

                    if (operand < 0.0) {
                        return report(
                            error,
                            PARSER_ERR_DOMAIN,
                            token->position);
                    }

                    value = sqrt(operand);
                    break;

                default:
                    return report(
                        error,
                        PARSER_ERR_UNSUPPORTED,
                        token->position);
            }

            if (!isfinite(value)) {
                return report(
                    error,
                    PARSER_ERR_OVERFLOW,
                    token->position);
            }

            operand_stack[stack_count - 1u] = value;
        }

        /*
         * Binary operation.
         */
        else if (is_binary_operator(type)) {

            if (stack_count < 2u) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            double right =
                operand_stack[stack_count - 1u];

            double left =
                operand_stack[stack_count - 2u];

            double value = 0.0;

            switch (type) {

                case TOKEN_ADD:
                    value = left + right;
                    break;

                case TOKEN_SUBTRACT:
                    value = left - right;
                    break;

                case TOKEN_MULTIPLY:
                    value = left * right;
                    break;

                case TOKEN_DIVIDE:

                    if (right == 0.0) {
                        return report(
                            error,
                            PARSER_ERR_DIV_ZERO,
                            token->position);
                    }

                    value = left / right;
                    break;

                default:
                    return report(
                        error,
                        PARSER_ERR_UNSUPPORTED,
                        token->position);
            }

            if (!isfinite(value)) {
                return report(
                    error,
                    PARSER_ERR_OVERFLOW,
                    token->position);
            }

            operand_stack[stack_count - 2u] = value;

            --stack_count;
        }

        /*
         * Parentheses and unknown tokens are
         * not permitted in postfix expressions.
         */
        else {
            return report(
                error,
                PARSER_ERR_UNSUPPORTED,
                token->position);
        }
    }

    /*
     * A valid expression must reduce to
     * exactly one numerical result.
     */
    if (stack_count != 1u) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }

    /*
     * Publish only after successful evaluation.
     */
    *result = operand_stack[0];

    return report(
        error,
        PARSER_OK,
        PARSER_NO_POSITION);
}
