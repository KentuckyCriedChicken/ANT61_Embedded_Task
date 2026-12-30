#include "health_monitor.h"
#include <string.h>

static uint32_t sat_add(uint32_t value, uint32_t amount)
{
    return (amount > UINT32_MAX - value) ? UINT32_MAX : value + amount;
}

static uint32_t category_mask(error_category_t category)
{
    switch (category) {
    case ERROR_CATEGORY_COMMUNICATION: return HEALTH_DEGRADED_COMMUNICATION;
    case ERROR_CATEGORY_INTERNAL: return HEALTH_DEGRADED_INTERNAL;
    case ERROR_CATEGORY_SYSTEM: return HEALTH_DEGRADED_SYSTEM;
    default: return 0u;
    }
}

static health_state_t current_state(const health_context_t *ctx)
{
    if (ctx->critical_latched) {
        return HEALTH_FAULTED;
    }
    return ctx->degraded_categories != 0u ? HEALTH_DEGRADED : HEALTH_HEALTHY;
}

/* Validate every field before mutating anything. */
static bool valid_event(const health_event_t *e)
{
    switch (e->kind) {
    case HEALTH_EVENT_TX_FRAME:
    case HEALTH_EVENT_RX_FRAME:
    case HEALTH_EVENT_EVAL_SUCCESS:
    case HEALTH_EVENT_RETRY_SENT:
        return e->error_code == ERR_NONE &&
               e->recovery_category == ERROR_CATEGORY_NONE &&
               e->drop_count == 0u;
    case HEALTH_EVENT_EVAL_FAILURE:
    case HEALTH_EVENT_DIAGNOSTIC:
        /* Unknown nonzero codes are intentionally allowed; classifier
         * normalises them before array indexing. */
        return e->error_code != ERR_NONE &&
               e->recovery_category == ERROR_CATEGORY_NONE &&
               e->drop_count == 0u;
    case HEALTH_EVENT_RECOVERY:
        return e->error_code == ERR_NONE &&
               category_mask(e->recovery_category) != 0u &&
               e->drop_count == 0u;
    case HEALTH_EVENT_DROPPED:
        return e->error_code == ERR_NONE &&
               e->recovery_category == ERROR_CATEGORY_NONE &&
               e->drop_count != 0u;
    default:
        return false;
    }
}

static bool valid_diagnostic(error_info_t info)
{
    return info.code > ERR_NONE && info.code <= ERR_UNKNOWN &&
           (info.category == ERROR_CATEGORY_APPLICATION ||
            category_mask(info.category) != 0u) &&
           (info.severity == ERROR_SEVERITY_INFO ||
            info.severity == ERROR_SEVERITY_WARNING ||
            info.severity == ERROR_SEVERITY_ERROR ||
            info.severity == ERROR_SEVERITY_CRITICAL);
}

static void record_diagnostic(
    health_context_t *ctx, error_info_t info, uint64_t now_ms)
{
    const size_t index = (size_t)info.code;
    ctx->counters.diagnostics = sat_add(ctx->counters.diagnostics, 1u);
    ctx->counters.by_code[index] = sat_add(ctx->counters.by_code[index], 1u);
    ctx->last_diagnostic = (health_diagnostic_t) {
        .valid = true, .info = info, .timestamp_ms = now_ms
    };

    const uint32_t mask = category_mask(info.category);
    if (mask != 0u) {
        ctx->last_operational_fault = ctx->last_diagnostic;
        if (info.severity == ERROR_SEVERITY_ERROR) {
            ctx->degraded_categories |= mask;
        } else if (info.severity == ERROR_SEVERITY_CRITICAL) {
            ctx->critical_latched = true;
        }
    }
}

health_status_t health_init(health_context_t *ctx, uint64_t now_ms)
{
    if (ctx == NULL) {
        return HEALTH_ERR_NULL_ARGUMENT;
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->start_ms = now_ms;
    ctx->last_event_ms = now_ms;
    return HEALTH_OK;
}

health_status_t health_record_event(
    health_context_t *ctx, const health_event_t *event, uint64_t now_ms)
{
    if (ctx == NULL || event == NULL) {
        return HEALTH_ERR_NULL_ARGUMENT;
    }
    if (!valid_event(event)) {
        return HEALTH_ERR_INVALID_EVENT;
    }
    if (now_ms < ctx->last_event_ms) {
        return HEALTH_ERR_TIME;
    }

    /* Classify first, preserving failure atomicity even if an unexpected
     * classifier result is returned. No unnormalised array index is used. */
    error_info_t info = {0};
    if (event->kind == HEALTH_EVENT_DIAGNOSTIC ||
        event->kind == HEALTH_EVENT_EVAL_FAILURE) {
        info = error_describe(event->error_code);
        if (!valid_diagnostic(info)) {
            return HEALTH_ERR_CLASSIFICATION;
        }
    }

    switch (event->kind) {
    case HEALTH_EVENT_TX_FRAME:
        ctx->counters.tx_frames = sat_add(ctx->counters.tx_frames, 1u);
        break;
    case HEALTH_EVENT_RX_FRAME:
        ctx->counters.rx_frames = sat_add(ctx->counters.rx_frames, 1u);
        break;
    case HEALTH_EVENT_EVAL_SUCCESS:
        ctx->counters.evaluations_ok =
            sat_add(ctx->counters.evaluations_ok, 1u);
        break;
    case HEALTH_EVENT_EVAL_FAILURE:
        ctx->counters.evaluations_failed =
            sat_add(ctx->counters.evaluations_failed, 1u);
        record_diagnostic(ctx, info, now_ms);
        break;
    case HEALTH_EVENT_RETRY_SENT:
        ctx->counters.retries_sent = sat_add(ctx->counters.retries_sent, 1u);
        ctx->counters.tx_frames = sat_add(ctx->counters.tx_frames, 1u);
        break;
    case HEALTH_EVENT_DIAGNOSTIC:
        record_diagnostic(ctx, info, now_ms);
        break;
    case HEALTH_EVENT_RECOVERY:
        ctx->degraded_categories &= ~category_mask(event->recovery_category);
        break;
    case HEALTH_EVENT_DROPPED:
        ctx->counters.dropped_events =
            sat_add(ctx->counters.dropped_events, event->drop_count);
        /* No fabricated diagnostic identifier: report loss separately. */
        ctx->degraded_categories |= HEALTH_DEGRADED_INTERNAL;
        break;
    default:
        return HEALTH_ERR_INVALID_EVENT;
    }
    ctx->last_event_ms = now_ms;
    return HEALTH_OK;
}

health_status_t health_snapshot(
    const health_context_t *ctx, uint64_t now_ms, health_snapshot_t *out)
{
    if (ctx == NULL || out == NULL) {
        return HEALTH_ERR_NULL_ARGUMENT;
    }
    if (now_ms < ctx->last_event_ms) {
        return HEALTH_ERR_TIME;
    }
    out->data = *ctx;
    out->uptime_ms = now_ms - ctx->start_ms;
    out->state = current_state(ctx);
    return HEALTH_OK;
}
