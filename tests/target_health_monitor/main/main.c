#include "health_monitor.h"
#include <inttypes.h>
#include <stdio.h>

/* The test app holds its own state; not mutable state in the core. */
static health_context_t health;
static health_snapshot_t snapshot;

void app_main(void)
{
    const health_event_t tx = {
        HEALTH_EVENT_TX_FRAME, ERR_NONE, ERROR_CATEGORY_NONE, 0u
    };
    const health_event_t failed_eval = {
        HEALTH_EVENT_EVAL_FAILURE, ERR_DIVISION_BY_ZERO, ERROR_CATEGORY_NONE, 0u
    };
    const health_event_t dropped = {
        HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_NONE, 3u
    };
    const health_event_t recovery = {
        HEALTH_EVENT_RECOVERY, ERR_NONE, ERROR_CATEGORY_INTERNAL, 0u
    };
    if (health_init(&health, 0u) != HEALTH_OK ||
        health_record_event(&health, &tx, 1u) != HEALTH_OK ||
        health_record_event(&health, &failed_eval, 2u) != HEALTH_OK ||
        health_record_event(&health, &dropped, 3u) != HEALTH_OK ||
        health_snapshot(&health, 4u, &snapshot) != HEALTH_OK ||
        snapshot.state != HEALTH_DEGRADED ||
        health_record_event(&health, &recovery, 5u) != HEALTH_OK ||
        health_snapshot(&health, 6u, &snapshot) != HEALTH_OK ||
        snapshot.state != HEALTH_HEALTHY ||
        snapshot.data.counters.tx_frames != 1u ||
        snapshot.data.counters.evaluations_failed != 1u ||
        snapshot.data.counters.by_code[ERR_DIVISION_BY_ZERO] != 1u) {
        puts("HEALTH TARGET SMOKE FAILED");
        return;
    }
    printf("Context: %zu B, snapshot: %zu B, event: %zu B\n",
           sizeof(health_context_t), sizeof(health_snapshot_t), sizeof(health_event_t));
    printf("Uptime: %" PRIu64 " ms\n", snapshot.uptime_ms);
    puts("HEALTH TARGET SMOKE PASSED");
}
