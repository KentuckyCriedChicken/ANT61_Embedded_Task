#include "parser_internal.h"
#include <stdbool.h>

/*
 * Return true if the token represents a binary
 * arithmetic operator.
 */
static bool is_binary_operator(token_type_t type)
{
    switch (type) {
        case TOKEN_ADD:
        case TOKEN_SUBTRACT:
        case TOKEN_MULTIPLY:
        case TOKEN_DIVIDE:
            return true;

        default:
            return false;
    }
}

/*
 * Return true if the token represents a prefix
 * unary operator.
 */
static bool is_unary_operator(token_type_t type)
{
    return type == TOKEN_UNARY_PLUS ||
           type == TOKEN_UNARY_MINUS;
}

/*
 * Return true for any supported arithmetic operator.
 */
static bool is_operator(token_type_t type)
{
    return is_binary_operator(type) ||
           is_unary_operator(type);
}

/*
 * Higher values indicate higher precedence.
 * Non-operator tokens return zero.
 */
static unsigned int precedence(token_type_t type)
{
    switch (type) {
        case TOKEN_ADD:
        case TOKEN_SUBTRACT:
            return 1u;

        case TOKEN_MULTIPLY:
        case TOKEN_DIVIDE:
            return 2u;

        case TOKEN_UNARY_PLUS:
        case TOKEN_UNARY_MINUS:
            return 3u;

        default:
            return 0u;
    }
}

/*
 * Determine whether an operator already on the
 * stack should be emitted before the incoming one.
 */
static bool should_pop_operator(
    token_type_t stacked,
    token_type_t incoming)
{
    if (!is_operator(stacked) ||
        !is_operator(incoming)) {
        return false;
    }

    unsigned int stacked_priority =
        precedence(stacked);

    unsigned int incoming_priority =
        precedence(incoming);

    if (stacked_priority > incoming_priority) {
        return true;
    }

    if (stacked_priority == incoming_priority &&
        is_binary_operator(incoming)) {
        return true;
    }

    return false;
}


/*
 * Push an infix token index onto the operator stack.
 * Return false if the operation cannot be performed.
 */
static bool stack_push(
    uint32_t *stack,
    size_t capacity,
    size_t *count,
    uint32_t index)
{
    if (stack == NULL || count == NULL) {
        return false;
    }

    if (*count >= capacity) {
        return false;
    }

    stack[*count] = index;
    ++(*count);

    return true;
}

/*
 * Remove and return the top infix token index.
 */
static bool stack_pop(
    uint32_t *stack,
    size_t capacity,
    size_t *count,
    uint32_t *index)
{
    if (stack == NULL ||
        count == NULL ||
        index == NULL) {
        return false;
    }

    if (*count == 0u || *count > capacity) {
        return false;
    }

    --(*count);
    *index = stack[*count];

    return true;
}


/*
 * Inspect the top infix token index without
 * removing it from the stack.
 */
static bool stack_peek(
    const uint32_t *stack,
    size_t capacity,
    size_t count,
    uint32_t *index)
{
    if (stack == NULL || index == NULL) {
        return false;
    }

    if (count == 0u || count > capacity) {
        return false;
    }

    *index = stack[count - 1u];

    return true;
}


/*
 * Append a complete token to the postfix array.
 */
static bool output_append(
    token_t *output,
    size_t capacity,
    size_t *count,
    const token_t *token)
{
    if (output == NULL ||
        count == NULL ||
        token == NULL) {
        return false;
    }

    if (*count >= capacity) {
        return false;
    }

    output[*count] = *token;
    ++(*count);

    return true;
}

/*
 * Report a parser status and its source position.
 * Error storage is optional.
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


/*
 * Transfer the top operator from the operator stack
 * into the postfix output array.
 */
static parser_status_t emit_top_operator(
    const token_t *infix,
    size_t infix_count,
    token_t *postfix,
    size_t postfix_capacity,
    size_t *output_count,
    uint32_t *operator_stack,
    size_t operator_capacity,
    size_t *stack_count,
    parser_error_t *error)
{
    uint32_t index = 0u;

    if (!stack_peek(
            operator_stack,
            operator_capacity,
            *stack_count,
            &index)) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }

    if ((size_t)index >= infix_count) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }

    const token_t *token = &infix[index];

    if (!is_operator(token->type) &&
        token->type != TOKEN_SQRT) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            token->position);
    }

    if (!output_append(
            postfix,
            postfix_capacity,
            output_count,
            token)) {
        return report(
            error,
            PARSER_ERR_CAPACITY,
            token->position);
    }

    if (!stack_pop(
            operator_stack,
            operator_capacity,
            stack_count,
            &index)) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }

    return PARSER_OK;
}


/*
 * Convert infix tokens into postfix notation
 * using the Shunting Yard algorithm.
 */
parser_status_t parser_to_postfix(
    const token_t *infix,
    size_t infix_count,
    size_t expression_length,
    token_t *postfix,
    size_t postfix_capacity,
    size_t *postfix_count,
    uint32_t *operator_stack,
    size_t operator_capacity,
    parser_error_t *error)
{
    /*
     * SECTION 1: Validate arguments.
     */

    if (postfix_count != NULL) {
        *postfix_count = 0u;
    }

    if (infix == NULL ||
        postfix == NULL ||
        postfix_count == NULL ||
        operator_stack == NULL) {
        return report(
            error,
            PARSER_ERR_NULL_ARGUMENT,
            PARSER_NO_POSITION);
    }

    if (expression_length == 0u ||
        expression_length > PARSER_MAX_EXPRESSION_LENGTH) {
        return report(
            error,
            PARSER_ERR_LENGTH,
            PARSER_NO_POSITION);
    }

    if (infix_count > PARSER_MAX_TOKENS) {
        return report(
            error,
            PARSER_ERR_CAPACITY,
            PARSER_NO_POSITION);
    }

    if (infix_count == 0u) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            expression_length);
    }
    /*
    * Every supported token consumes at least
    * one source character.
    */
    if (infix_count > expression_length) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            PARSER_NO_POSITION);
    }
        /*
     * SECTION 2: Initialise conversion state.
     */

    size_t stack_count = 0u;
    size_t output_count = 0u;

    bool expect_operand = true;
    bool need_left_paren = false;

    /*
     * SECTION 3: Process each infix token.
     */

    for (size_t i = 0u; i < infix_count; ++i) {

        const token_t *token = &infix[i];
        token_type_t type = token->type;

        if ((size_t)token->position >= expression_length) {
            return report(
                error,
                PARSER_ERR_SYNTAX,
                PARSER_NO_POSITION);
        }

        /*
         * A square root function must be followed
         * by an opening parenthesis.
         */
        if (need_left_paren &&
            type != TOKEN_LEFT_PAREN) {
            return report(
                error,
                PARSER_ERR_SYNTAX,
                token->position);
        }

        /*
         * SECTION 3A: Number.
         */

        if (type == TOKEN_NUMBER) {

            if (!expect_operand) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            if (!output_append(
                    postfix,
                    postfix_capacity,
                    &output_count,
                    token)) {
                return report(
                    error,
                    PARSER_ERR_CAPACITY,
                    token->position);
            }

            expect_operand = false;
        }

        /*
         * SECTION 3B: Square root function.
         */

        else if (type == TOKEN_SQRT) {

            if (!expect_operand) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            if (!stack_push(
                    operator_stack,
                    operator_capacity,
                    &stack_count,
                    (uint32_t)i)) {
                return report(
                    error,
                    PARSER_ERR_CAPACITY,
                    token->position);
            }

            need_left_paren = true;
        }

        /*
         * SECTION 3C: Opening parenthesis.
         */

        else if (type == TOKEN_LEFT_PAREN) {

            if (!expect_operand) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            if (!stack_push(
                    operator_stack,
                    operator_capacity,
                    &stack_count,
                    (uint32_t)i)) {
                return report(
                    error,
                    PARSER_ERR_CAPACITY,
                    token->position);
            }

            need_left_paren = false;
            expect_operand = true;
        }

        /*
         * SECTION 3D: Closing parenthesis.
         */

        else if (type == TOKEN_RIGHT_PAREN) {

            if (expect_operand) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            bool found_left_paren = false;

            while (stack_count > 0u) {

                uint32_t top_index = 0u;

                if (!stack_peek(
                        operator_stack,
                        operator_capacity,
                        stack_count,
                        &top_index) ||
                    (size_t)top_index >= infix_count) {
                    return report(
                        error,
                        PARSER_ERR_SYNTAX,
                        token->position);
                }

                if (infix[top_index].type ==
                    TOKEN_LEFT_PAREN) {

                    if (!stack_pop(
                            operator_stack,
                            operator_capacity,
                            &stack_count,
                            &top_index)) {
                        return report(
                            error,
                            PARSER_ERR_SYNTAX,
                            token->position);
                    }

                    found_left_paren = true;
                    break;
                }

                parser_status_t status =
                    emit_top_operator(
                        infix,
                        infix_count,
                        postfix,
                        postfix_capacity,
                        &output_count,
                        operator_stack,
                        operator_capacity,
                        &stack_count,
                        error);

                if (status != PARSER_OK) {
                    return status;
                }
            }

            if (!found_left_paren) {
                return report(
                    error,
                    PARSER_ERR_SYNTAX,
                    token->position);
            }

            /*
             * If the matching parenthesis belongs
             * to sqrt(), emit the function.
             */
            if (stack_count > 0u) {

                uint32_t top_index = 0u;

                if (!stack_peek(
                        operator_stack,
                        operator_capacity,
                        stack_count,
                        &top_index) ||
                    (size_t)top_index >= infix_count) {
                    return report(
                        error,
                        PARSER_ERR_SYNTAX,
                        token->position);
                }

                if (infix[top_index].type ==
                    TOKEN_SQRT) {

                    parser_status_t status =
                        emit_top_operator(
                            infix,
                            infix_count,
                            postfix,
                            postfix_capacity,
                            &output_count,
                            operator_stack,
                            operator_capacity,
                            &stack_count,
                            error);

                    if (status != PARSER_OK) {
                        return status;
                    }
                }
            }

            expect_operand = false;
        }

        /*
         * SECTION 3E: Arithmetic operator.
         */

        else if (is_operator(type)) {

            if (is_unary_operator(type)) {

                if (!expect_operand) {
                    return report(
                        error,
                        PARSER_ERR_SYNTAX,
                        token->position);
                }
            }
            else {

                if (expect_operand) {
                    return report(
                        error,
                        PARSER_ERR_SYNTAX,
                        token->position);
                }
            }

            /*
             * Emit operators with higher precedence,
             * or equal precedence when appropriate.
             */
            while (stack_count > 0u) {

                uint32_t top_index = 0u;

                if (!stack_peek(
                        operator_stack,
                        operator_capacity,
                        stack_count,
                        &top_index) ||
                    (size_t)top_index >= infix_count) {
                    return report(
                        error,
                        PARSER_ERR_SYNTAX,
                        token->position);
                }

                token_type_t top_type =
                    infix[top_index].type;

                if (!should_pop_operator(
                        top_type,
                        type)) {
                    break;
                }

                parser_status_t status =
                    emit_top_operator(
                        infix,
                        infix_count,
                        postfix,
                        postfix_capacity,
                        &output_count,
                        operator_stack,
                        operator_capacity,
                        &stack_count,
                        error);

                if (status != PARSER_OK) {
                    return status;
                }
            }

            if (!stack_push(
                    operator_stack,
                    operator_capacity,
                    &stack_count,
                    (uint32_t)i)) {
                return report(
                    error,
                    PARSER_ERR_CAPACITY,
                    token->position);
            }

            expect_operand = true;
        }

        /*
         * SECTION 3F: Unsupported token.
         */

        else {
            return report(
                error,
                PARSER_ERR_UNSUPPORTED,
                token->position);
        }
    }

    /*
     * SECTION 4: Validate the end of input.
     */

    if (need_left_paren) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            expression_length);
    }

    if (expect_operand) {
        return report(
            error,
            PARSER_ERR_SYNTAX,
            expression_length);
    }

    /*
     * SECTION 5: Drain remaining operators.
     */

    while (stack_count > 0u) {

        uint32_t top_index = 0u;

        if (!stack_peek(
                operator_stack,
                operator_capacity,
                stack_count,
                &top_index) ||
            (size_t)top_index >= infix_count) {
            return report(
                error,
                PARSER_ERR_SYNTAX,
                PARSER_NO_POSITION);
        }

        token_type_t top_type =
            infix[top_index].type;

        if (top_type == TOKEN_LEFT_PAREN ||
            top_type == TOKEN_RIGHT_PAREN ||
            top_type == TOKEN_SQRT) {
            return report(
                error,
                PARSER_ERR_SYNTAX,
                infix[top_index].position);
        }

        parser_status_t status =
            emit_top_operator(
                infix,
                infix_count,
                postfix,
                postfix_capacity,
                &output_count,
                operator_stack,
                operator_capacity,
                &stack_count,
                error);

        if (status != PARSER_OK) {
            return status;
        }
    }

    /*
     * SECTION 6: Publish successful output.
     */

    *postfix_count = output_count;

    return report(
        error,
        PARSER_OK,
        PARSER_NO_POSITION);
}