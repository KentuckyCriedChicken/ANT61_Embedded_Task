#ifndef HEALTH_MONITOR_H
#define HEALTH_MONITOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "error_handler.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The frozen error_code_t values are contiguous from ERR_NONE to ERR_UNKNOWN. */
#define HEALTH_ERROR_CODE_COUNT ((size_t)ERR_UNKNOWN + 1u)
#define HEALTH_DEGRADED_COMMUNICATION UINT32_C(1)
#define HEALTH_DEGRADED_INTERNAL      UINT32_C(2)
#define HEALTH_DEGRADED_SYSTEM        UINT32_C(4)

typedef enum {
    HEALTH_OK = 0,
    HEALTH_ERR_NULL_ARGUMENT,
    HEALTH_ERR_INVALID_EVENT,
    HEALTH_ERR_TIME,
    HEALTH_ERR_CLASSIFICATION
} health_status_t;

typedef enum {
    HEALTH_HEALTHY = 0,
    HEALTH_DEGRADED,
    HEALTH_FAULTED
} health_state_t;

typedef enum {
    HEALTH_EVENT_TX_FRAME = 0,
    HEALTH_EVENT_RX_FRAME,
    HEALTH_EVENT_EVAL_SUCCESS,
    HEALTH_EVENT_EVAL_FAILURE,
    HEALTH_EVENT_RETRY_SENT,
    HEALTH_EVENT_DIAGNOSTIC,
    HEALTH_EVENT_RECOVERY,
    HEALTH_EVENT_DROPPED
} health_event_kind_t;

/* Set unused fields to ERR_NONE, ERROR_CATEGORY_NONE and 0.
 * RETRY_SENT counts one transmitted frame AND one retry; do not additionally
 * emit TX_FRAME for that same transmission.
 * EVAL_FAILURE counts one local failure AND its diagnostic.
 */
typedef struct {
    health_event_kind_t kind;
    error_code_t error_code;
    error_category_t recovery_category;
    uint32_t drop_count;
} health_event_t;

typedef struct {
    uint32_t tx_frames;
    uint32_t rx_frames;
    uint32_t evaluations_ok;
    uint32_t evaluations_failed;
    uint32_t retries_sent;
    uint32_t diagnostics;
    uint32_t dropped_events;
    uint32_t by_code[HEALTH_ERROR_CODE_COUNT];
} health_counters_t;

typedef struct {
    bool valid;
    error_info_t info;
    uint64_t timestamp_ms;
} health_diagnostic_t;

/*
 * Caller-owned storage; initialise before use. Treat members as read-only
 * outside this module (unit tests may seed counters near their limits).
 * A single owner must access it, or caller must provide synchronisation.
 * Not thread-safe or reentrant on the same context. Separate contexts do
 * not share state. All input and output objects must be non-overlapping.
 */
typedef struct {
    health_counters_t counters;
    health_diagnostic_t last_diagnostic;
    health_diagnostic_t last_operational_fault;
    uint64_t start_ms;
    uint64_t last_event_ms;
    uint32_t degraded_categories;
    bool critical_latched;
} health_context_t;

typedef struct {
    health_context_t data;
    uint64_t uptime_ms;
    health_state_t state;
} health_snapshot_t;

/* Initialisation explicitly clears all history and any critical latch. */
health_status_t health_init(health_context_t *ctx, uint64_t now_ms);

/* Owner supplies monotonic processing time. Equal times are accepted.
 * Failure leaves the context unchanged. */
health_status_t health_record_event(
    health_context_t *ctx, const health_event_t *event, uint64_t now_ms);

/* Read-only copy; rejects times earlier than the last accepted event.
 * Failure leaves output unchanged. A snapshot does not advance event time. */
health_status_t health_snapshot(
    const health_context_t *ctx, uint64_t now_ms, health_snapshot_t *out);

#ifdef __cplusplus
}
#endif
#endif /* HEALTH_MONITOR_H */
