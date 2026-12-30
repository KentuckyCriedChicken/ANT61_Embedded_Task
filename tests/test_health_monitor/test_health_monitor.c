#include "health_monitor.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long checks;

#define CHECK(condition) do { \
    ++checks; \
    if (!(condition)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void event(health_context_t *ctx, health_event_kind_t kind,
                  error_code_t code, error_category_t category,
                  uint32_t drops, uint64_t time)
{
    const health_event_t e = {kind, code, category, drops};
    CHECK(health_record_event(ctx, &e, time) == HEALTH_OK);
}

static void ordinary(health_context_t *ctx, health_event_kind_t kind, uint64_t t)
{
    event(ctx, kind, ERR_NONE, ERROR_CATEGORY_NONE, 0u, t);
}

static void diag(health_context_t *ctx, error_code_t code, uint64_t t)
{
    event(ctx, HEALTH_EVENT_DIAGNOSTIC, code, ERROR_CATEGORY_NONE, 0u, t);
}

static void recover(health_context_t *ctx, error_category_t category, uint64_t t)
{
    event(ctx, HEALTH_EVENT_RECOVERY, ERR_NONE, category, 0u, t);
}

static health_snapshot_t snap(const health_context_t *ctx, uint64_t t)
{
    health_snapshot_t s;
    CHECK(health_snapshot(ctx, t, &s) == HEALTH_OK);
    return s;
}

static void check_info(error_info_t actual, error_info_t expected)
{
    CHECK(actual.code == expected.code);
    CHECK(actual.category == expected.category);
    CHECK(actual.severity == expected.severity);
    CHECK(actual.action == expected.action);
}

/* Independent reference mapping; do not call the production mask helper. */
static uint32_t expected_mask(error_category_t category)
{
    if (category == ERROR_CATEGORY_COMMUNICATION) return UINT32_C(1);
    if (category == ERROR_CATEGORY_INTERNAL) return UINT32_C(2);
    if (category == ERROR_CATEGORY_SYSTEM) return UINT32_C(4);
    return 0u;
}

static void test_initial_and_counts(void)
{
    health_context_t a, b;
    CHECK(health_init(&a, 1000u) == HEALTH_OK);
    CHECK(health_init(&b, 2000u) == HEALTH_OK);
    health_snapshot_t s = snap(&a, 1000u);
    CHECK(s.state == HEALTH_HEALTHY);
    CHECK(s.uptime_ms == 0u);
    CHECK(s.data.last_event_ms == 1000u);
    CHECK(!s.data.critical_latched);
    CHECK(s.data.degraded_categories == 0u);
    CHECK(!s.data.last_diagnostic.valid && !s.data.last_operational_fault.valid);
    CHECK(s.data.counters.tx_frames == 0u && s.data.counters.rx_frames == 0u);
    CHECK(s.data.counters.evaluations_ok == 0u &&
          s.data.counters.evaluations_failed == 0u);
    CHECK(s.data.counters.retries_sent == 0u && s.data.counters.diagnostics == 0u);
    CHECK(s.data.counters.dropped_events == 0u);
    for (size_t i = 0; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        CHECK(s.data.counters.by_code[i] == 0u);
    }

    ordinary(&a, HEALTH_EVENT_TX_FRAME, 1001u);
    ordinary(&a, HEALTH_EVENT_RX_FRAME, 1001u);
    ordinary(&a, HEALTH_EVENT_RX_FRAME, 1002u);
    ordinary(&a, HEALTH_EVENT_RETRY_SENT, 1003u);
    ordinary(&a, HEALTH_EVENT_EVAL_SUCCESS, 1004u);
    event(&a, HEALTH_EVENT_EVAL_FAILURE, ERR_DIVISION_BY_ZERO,
          ERROR_CATEGORY_NONE, 0u, 1005u);

    s = snap(&a, 1010u);
    CHECK(s.uptime_ms == 10u);
    CHECK(s.data.last_event_ms == 1005u);
    CHECK(s.data.counters.tx_frames == 2u);
    CHECK(s.data.counters.rx_frames == 2u);
    CHECK(s.data.counters.retries_sent == 1u);
    CHECK(s.data.counters.evaluations_ok == 1u);
    CHECK(s.data.counters.evaluations_failed == 1u);
    CHECK(s.data.counters.diagnostics == 1u);
    CHECK(s.data.counters.by_code[ERR_DIVISION_BY_ZERO] == 1u);
    CHECK(s.data.last_diagnostic.valid);
    CHECK(s.data.last_diagnostic.timestamp_ms == 1005u);
    CHECK(!s.data.last_operational_fault.valid);
    CHECK(s.state == HEALTH_HEALTHY);
    check_info(s.data.last_diagnostic.info, error_describe(ERR_DIVISION_BY_ZERO));

    /* A snapshot in the future does not advance the event clock. */
    diag(&a, ERR_COMM_TIMEOUT, 1006u);
    s = snap(&a, 1010u);
    CHECK(s.data.counters.retries_sent == 1u);
    CHECK(s.data.counters.tx_frames == 2u);
    CHECK(s.data.counters.diagnostics == 2u);

    /* Independent Board A and Board B state. */
    s = snap(&b, 2005u);
    CHECK(s.uptime_ms == 5u && s.state == HEALTH_HEALTHY);
    CHECK(s.data.counters.tx_frames == 0u && s.data.counters.diagnostics == 0u);
    CHECK(s.data.counters.evaluations_ok == 0u);
    CHECK(!s.data.last_diagnostic.valid);
    puts("PASS initial state, event counts, time, local failures, independent contexts");
}

static void test_all_codes(void)
{
    /* Use the real frozen classifier as an oracle for classification.
     * Independently evaluate monitoring policy; do not duplicate its table. */
    for (size_t i = 1; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        const error_code_t code = (error_code_t)i;
        const error_info_t ref = error_describe(code);
        CHECK(ref.code == code);
        health_context_t c;
        CHECK(health_init(&c, 0u) == HEALTH_OK);
        diag(&c, code, 1u);
        health_snapshot_t s = snap(&c, 2u);
        CHECK(s.data.counters.diagnostics == 1u);
        CHECK(s.data.counters.evaluations_failed == 0u);
        for (size_t j = 0; j < HEALTH_ERROR_CODE_COUNT; ++j) {
            CHECK(s.data.counters.by_code[j] == (i == j ? 1u : 0u));
        }
        CHECK(s.data.last_diagnostic.valid);
        check_info(s.data.last_diagnostic.info, ref);
        CHECK(s.data.last_diagnostic.timestamp_ms == 1u);

        const uint32_t mask = expected_mask(ref.category);
        if (mask == 0u) {
            CHECK(ref.category == ERROR_CATEGORY_APPLICATION);
            CHECK(s.state == HEALTH_HEALTHY);
            CHECK(!s.data.last_operational_fault.valid);
        } else {
            CHECK(s.data.last_operational_fault.valid);
            check_info(s.data.last_operational_fault.info, ref);
            CHECK(s.data.last_operational_fault.timestamp_ms == 1u);
            const health_state_t expected =
                ref.severity == ERROR_SEVERITY_CRITICAL ? HEALTH_FAULTED :
                ref.severity == ERROR_SEVERITY_ERROR ? HEALTH_DEGRADED :
                HEALTH_HEALTHY;
            CHECK(s.state == expected);
            CHECK(s.data.degraded_categories ==
                  (ref.severity == ERROR_SEVERITY_ERROR ? mask : 0u));

            /* Degrading faults stay active until recovery; unrelated
             * mathematical failure must not replace last operational record. */
            diag(&c, ERR_EXPRESSION_SYNTAX, 3u);
            s = snap(&c, 3u);
            CHECK(s.data.last_diagnostic.info.code == ERR_EXPRESSION_SYNTAX);
            CHECK(s.data.last_operational_fault.info.code == code);
            CHECK(s.data.last_operational_fault.timestamp_ms == 1u);
            CHECK(s.state == expected);
            ordinary(&c, HEALTH_EVENT_RX_FRAME, 4u);
            CHECK(snap(&c, 4u).state == expected);
            recover(&c, ref.category, 5u);
            s = snap(&c, 5u);
            CHECK(s.state == (expected == HEALTH_FAULTED ? HEALTH_FAULTED : HEALTH_HEALTHY));
            CHECK(s.data.counters.diagnostics == 2u);
            CHECK(s.data.last_operational_fault.info.code == code);
            CHECK(s.data.counters.by_code[i] == 1u);
        }
    }
    health_context_t c;
    CHECK(health_init(&c, 0u) == HEALTH_OK);
    const error_code_t unknowns[] = {
        (error_code_t)-1, (error_code_t)((unsigned int)ERR_UNKNOWN + 1u),
        (error_code_t)9999
    };
    for (size_t i = 0; i < sizeof(unknowns)/sizeof(unknowns[0]); ++i) {
        diag(&c, unknowns[i], (uint64_t)i);
        CHECK(c.last_diagnostic.info.code == ERR_UNKNOWN);
    }
    CHECK(c.counters.by_code[ERR_UNKNOWN] == 3u);
    CHECK(c.counters.diagnostics == 3u);
    CHECK(c.counters.by_code[ERR_NONE] == 0u);
    puts("PASS every diagnostic, unknown normalisation, per-code counters and severity policy");
}

static error_code_t find_code(error_category_t cat, error_severity_t sev)
{
    for (size_t i = 1; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        const error_info_t info = error_describe((error_code_t)i);
        if (info.category == cat && info.severity == sev) return info.code;
    }
    return ERR_NONE;
}

static void test_recovery(void)
{
    health_context_t c;
    CHECK(health_init(&c, 50u) == HEALTH_OK);
    const error_code_t comm = find_code(ERROR_CATEGORY_COMMUNICATION, ERROR_SEVERITY_ERROR);
    CHECK(comm != ERR_NONE); /* expected frozen policy: e.g. retry exhaustion */
    diag(&c, comm, 51u);
    event(&c, HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_NONE, 7u, 52u);
    CHECK(c.degraded_categories ==
          (HEALTH_DEGRADED_COMMUNICATION | HEALTH_DEGRADED_INTERNAL));
    CHECK(c.counters.dropped_events == 7u);
    CHECK(c.counters.diagnostics == 1u);
    CHECK(c.last_diagnostic.info.code == comm);
    recover(&c, ERROR_CATEGORY_SYSTEM, 53u);
    CHECK(snap(&c, 53u).state == HEALTH_DEGRADED);
    recover(&c, ERROR_CATEGORY_COMMUNICATION, 54u);
    CHECK(c.degraded_categories == HEALTH_DEGRADED_INTERNAL);
    CHECK(snap(&c, 54u).state == HEALTH_DEGRADED);
    recover(&c, ERROR_CATEGORY_INTERNAL, 55u);
    CHECK(snap(&c, 55u).state == HEALTH_HEALTHY);
    CHECK(c.counters.dropped_events == 7u && c.counters.diagnostics == 1u);

    error_code_t critical = ERR_NONE;
    for (size_t i = 1; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        const error_info_t info = error_describe((error_code_t)i);
        if (expected_mask(info.category) != 0u && info.severity == ERROR_SEVERITY_CRITICAL) {
            critical = info.code;
            break;
        }
    }
    CHECK(critical != ERR_NONE);
    diag(&c, critical, 56u);
    CHECK(snap(&c, 56u).state == HEALTH_FAULTED);
    recover(&c, ERROR_CATEGORY_SYSTEM, 57u);
    recover(&c, ERROR_CATEGORY_COMMUNICATION, 57u);
    recover(&c, ERROR_CATEGORY_INTERNAL, 57u);
    CHECK(snap(&c, 57u).state == HEALTH_FAULTED);
    CHECK(c.critical_latched);
    CHECK(c.counters.diagnostics == 2u);
    CHECK(health_init(&c, 60u) == HEALTH_OK);
    CHECK(snap(&c, 60u).state == HEALTH_HEALTHY);
    CHECK(c.counters.diagnostics == 0u && c.counters.dropped_events == 0u);
    puts("PASS independent degradation, loss accounting, verified recovery, critical latch");
}

static void test_saturation(void)
{
    health_context_t c;
    CHECK(health_init(&c, 0u) == HEALTH_OK);
    /* White-box boundary seeding avoids billions of iterations. */
    c.counters.tx_frames = UINT32_MAX - 1u;
    c.counters.rx_frames = UINT32_MAX - 1u;
    c.counters.evaluations_ok = UINT32_MAX - 1u;
    c.counters.evaluations_failed = UINT32_MAX - 1u;
    c.counters.retries_sent = UINT32_MAX - 1u;
    c.counters.diagnostics = UINT32_MAX - 1u;
    c.counters.dropped_events = UINT32_MAX - 2u;
    for (size_t i = 1; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        c.counters.by_code[i] = UINT32_MAX - 1u;
    }
    for (unsigned int i = 0; i < 2u; ++i) {
        ordinary(&c, HEALTH_EVENT_TX_FRAME, 0u);
        ordinary(&c, HEALTH_EVENT_RX_FRAME, 0u);
        ordinary(&c, HEALTH_EVENT_EVAL_SUCCESS, 0u);
        ordinary(&c, HEALTH_EVENT_RETRY_SENT, 0u);
        event(&c, HEALTH_EVENT_EVAL_FAILURE, ERR_EXPRESSION_SYNTAX,
              ERROR_CATEGORY_NONE, 0u, 0u);
        event(&c, HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_NONE, 10u, 0u);
        for (size_t j = 1; j < HEALTH_ERROR_CODE_COUNT; ++j) {
            diag(&c, (error_code_t)j, 0u);
        }
    }
    CHECK(c.counters.tx_frames == UINT32_MAX);
    CHECK(c.counters.rx_frames == UINT32_MAX);
    CHECK(c.counters.evaluations_ok == UINT32_MAX);
    CHECK(c.counters.evaluations_failed == UINT32_MAX);
    CHECK(c.counters.retries_sent == UINT32_MAX);
    CHECK(c.counters.diagnostics == UINT32_MAX);
    CHECK(c.counters.dropped_events == UINT32_MAX);
    CHECK(c.counters.by_code[ERR_NONE] == 0u);
    for (size_t i = 1; i < HEALTH_ERROR_CODE_COUNT; ++i) {
        CHECK(c.counters.by_code[i] == UINT32_MAX);
    }
    puts("PASS saturation of every counter");
}

static void test_invalid(void)
{
    health_context_t c;
    CHECK(health_init(NULL, 0u) == HEALTH_ERR_NULL_ARGUMENT);
    CHECK(health_init(&c, UINT64_MAX - 100u) == HEALTH_OK);
    ordinary(&c, HEALTH_EVENT_TX_FRAME, UINT64_MAX - 10u);
    unsigned char original[sizeof(c)];
    memcpy(original, &c, sizeof(c));
    const health_event_t bad[] = {
        {(health_event_kind_t)999, ERR_NONE, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_TX_FRAME, ERR_CRC_MISMATCH, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_RX_FRAME, ERR_NONE, ERROR_CATEGORY_INTERNAL, 0u},
        {HEALTH_EVENT_EVAL_SUCCESS, ERR_NONE, ERROR_CATEGORY_NONE, 1u},
        {HEALTH_EVENT_RETRY_SENT, ERR_NONE, ERROR_CATEGORY_NONE, 1u},
        {HEALTH_EVENT_EVAL_FAILURE, ERR_NONE, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_DIAGNOSTIC, ERR_NONE, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_DIAGNOSTIC, ERR_CRC_MISMATCH, ERROR_CATEGORY_SYSTEM, 0u},
        {HEALTH_EVENT_EVAL_FAILURE, ERR_DIVISION_BY_ZERO, ERROR_CATEGORY_NONE, 1u},
        {HEALTH_EVENT_RECOVERY, ERR_NONE, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_RECOVERY, ERR_NONE, ERROR_CATEGORY_APPLICATION, 0u},
        {HEALTH_EVENT_RECOVERY, ERR_NONE, (error_category_t)999, 0u},
        {HEALTH_EVENT_RECOVERY, ERR_CRC_MISMATCH, ERROR_CATEGORY_INTERNAL, 0u},
        {HEALTH_EVENT_RECOVERY, ERR_NONE, ERROR_CATEGORY_INTERNAL, 1u},
        {HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_NONE, 0u},
        {HEALTH_EVENT_DROPPED, ERR_CRC_MISMATCH, ERROR_CATEGORY_NONE, 2u},
        {HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_INTERNAL, 2u}
    };
    for (size_t i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i) {
        CHECK(health_record_event(&c, &bad[i], UINT64_MAX) == HEALTH_ERR_INVALID_EVENT);
        CHECK(memcmp(original, &c, sizeof(c)) == 0);
    }
    const health_event_t good = {HEALTH_EVENT_TX_FRAME, ERR_NONE, ERROR_CATEGORY_NONE, 0u};
    CHECK(health_record_event(NULL, &good, UINT64_MAX) == HEALTH_ERR_NULL_ARGUMENT);
    CHECK(health_record_event(&c, NULL, UINT64_MAX) == HEALTH_ERR_NULL_ARGUMENT);
    CHECK(health_record_event(&c, &good, UINT64_MAX - 11u) == HEALTH_ERR_TIME);
    CHECK(memcmp(original, &c, sizeof(c)) == 0);

    health_snapshot_t s;
    unsigned char old[sizeof(s)];
    memset(&s, 0xA5, sizeof(s));
    memcpy(old, &s, sizeof(s));
    CHECK(health_snapshot(&c, UINT64_MAX - 11u, &s) == HEALTH_ERR_TIME);
    CHECK(memcmp(old, &s, sizeof(s)) == 0);
    CHECK(health_snapshot(NULL, UINT64_MAX, &s) == HEALTH_ERR_NULL_ARGUMENT);
    CHECK(memcmp(old, &s, sizeof(s)) == 0);
    CHECK(health_snapshot(&c, UINT64_MAX, NULL) == HEALTH_ERR_NULL_ARGUMENT);
    CHECK(memcmp(original, &c, sizeof(c)) == 0);
    CHECK(snap(&c, UINT64_MAX).uptime_ms == 100u);
    CHECK(memcmp(original, &c, sizeof(c)) == 0);
    puts("PASS malformed events, null pointers, backward time, atomicity, UINT64_MAX");
}

static void test_repeated(void)
{
    health_context_t c;
    CHECK(health_init(&c, 0u) == HEALTH_OK);
    /* 5,000 repeated cycles; no reset between cycles. */
    for (uint64_t i = 0; i < 5000u; ++i) {
        ordinary(&c, HEALTH_EVENT_TX_FRAME, i);
        ordinary(&c, HEALTH_EVENT_RX_FRAME, i);
        ordinary(&c, HEALTH_EVENT_EVAL_SUCCESS, i);
        ordinary(&c, HEALTH_EVENT_RETRY_SENT, i);
        event(&c, HEALTH_EVENT_EVAL_FAILURE, ERR_DIVISION_BY_ZERO,
              ERROR_CATEGORY_NONE, 0u, i);
        event(&c, HEALTH_EVENT_DROPPED, ERR_NONE, ERROR_CATEGORY_NONE, 2u, i);
        CHECK(snap(&c, i).state == HEALTH_DEGRADED);
        recover(&c, ERROR_CATEGORY_INTERNAL, i);
        CHECK(snap(&c, i).state == HEALTH_HEALTHY);
    }
    const health_snapshot_t s = snap(&c, 5000u);
    CHECK(s.uptime_ms == 5000u);
    CHECK(s.data.counters.tx_frames == 10000u);
    CHECK(s.data.counters.rx_frames == 5000u);
    CHECK(s.data.counters.evaluations_ok == 5000u);
    CHECK(s.data.counters.evaluations_failed == 5000u);
    CHECK(s.data.counters.retries_sent == 5000u);
    CHECK(s.data.counters.diagnostics == 5000u);
    CHECK(s.data.counters.by_code[ERR_DIVISION_BY_ZERO] == 5000u);
    CHECK(s.data.counters.dropped_events == 10000u);
    CHECK(!s.data.last_operational_fault.valid);
    puts("PASS 5000 repeated mixed event cycles");
}

int main(void)
{
    puts("=== Health monitor independent verification ===");
    test_initial_and_counts();
    test_all_codes();
    test_recovery();
    test_saturation();
    test_invalid();
    test_repeated();
    printf("Context: %zu B; snapshot: %zu B; event: %zu B\n",
           sizeof(health_context_t), sizeof(health_snapshot_t), sizeof(health_event_t));
    printf("ALL HEALTH MONITOR TESTS PASSED (%lu checks)\n", checks);
    return EXIT_SUCCESS;
}
