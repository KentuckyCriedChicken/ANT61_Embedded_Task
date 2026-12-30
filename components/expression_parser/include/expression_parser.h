
#ifndef EXPRESSION_PARSER_H
#define EXPRESSION_PARSER_H

#include <stddef.h>
#include <stdint.h>

/* Maximum permitted expression length in bytes. */
#define PARSER_MAX_EXPRESSION_LENGTH 128u

/* Error position is unavailable. */
#define PARSER_NO_POSITION SIZE_MAX

typedef enum {
    PARSER_OK = 0,
    PARSER_ERR_NULL_ARGUMENT,
    PARSER_ERR_LENGTH,
    PARSER_ERR_SYNTAX,
    PARSER_ERR_UNSUPPORTED,
    PARSER_ERR_DIV_ZERO,
    PARSER_ERR_DOMAIN,
    PARSER_ERR_OVERFLOW,
    PARSER_ERR_CAPACITY,
    PARSER_ERR_INTERNAL
} parser_status_t;

typedef struct {
    parser_status_t status;
    size_t position;
} parser_error_t;

/*
 * Evaluate a mathematical expression.
 *
 * expression:
 *     Input buffer. Null termination is not required.
 *
 * length:
 *     Number of input bytes, between 1 and 128.
 *
 * result:
 *     Required output pointer.
 *     Modified only when evaluation succeeds.
 *
 * error:
 *     Optional structured error output.
 *     May be NULL.
 *
 * Returns:
 *     PARSER_OK on success, otherwise an error status.
 *
 * Thread safety:
 *     Uses a shared static workspace.
 *     Not reentrant or thread-safe.
 *     Must be called exclusively by one application task,
 *     or protected by external synchronisation.
 *
 * Buffer ownership:
 *     Caller retains ownership of all supplied buffers.
 *     Input and output objects must not overlap.
 */
parser_status_t evaluate_expression(
    const char *expression,
    size_t length,
    double *result,
    parser_error_t *error
);

#endif /* EXPRESSION_PARSER_H */
