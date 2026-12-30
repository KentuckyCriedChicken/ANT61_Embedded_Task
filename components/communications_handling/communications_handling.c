#include "communications_handling.h"
#include <float.h>
#include <math.h>
#include <string.h>

_Static_assert(sizeof(double) == sizeof(uint64_t) && DBL_MANT_DIG == 53 &&
               DBL_MAX_EXP == 1024, "IEEE binary64 required");
_Static_assert((int)COMMS_BUFFER_SIZE >= (int)PACKET_MAX_WIRE_SIZE, "TX bound");

static void event(comms_context_t *c, health_event_kind_t kind,
                  error_code_t code, error_category_t category)
{
    const health_event_t e = {kind, code, category, 0u};
    c->emit(c->emit_user, &e, c->last_now_ms);
}
static void diag(comms_context_t *c, error_code_t code)
{
    if (code != ERR_NONE)
        event(c, HEALTH_EVENT_DIAGNOSTIC, code, ERROR_CATEGORY_NONE);
}
static void recovered(comms_context_t *c)
{
    event(c, HEALTH_EVENT_RECOVERY, ERR_NONE, ERROR_CATEGORY_COMMUNICATION);
}
static bool elapsed(uint64_t now, uint64_t start, uint64_t interval)
{
    return now - start >= interval;
}
static packet_t packet(uint8_t type, uint32_t session, uint16_t id)
{
    packet_t p = {0};
    p.version = PACKET_VERSION;
    p.message_type = type;
    p.session_id = session;
    p.request_id = id;
    return p;
}
static void clear_tx(comms_context_t *c)
{
    c->tx.pending = false;
    c->tx.claimed = false;
    c->tx.length = 0u;
}
static comms_status_t queue_tx(comms_context_t *c, const packet_t *p,
                                comms_tx_purpose_t purpose, bool retry)
{
    if (c->tx.pending) return COMMS_ERR_STATE;
    if (c->token_counter == UINT64_MAX) return COMMS_ERR_CAPACITY;
    uint8_t wire[COMMS_BUFFER_SIZE];
    size_t len = 0u;
    if (packet_encode(p, wire, sizeof wire, &len) != PACKET_OK)
        return COMMS_ERR_PACKET;
    ++c->token_counter;
    c->tx.pending = true;
    c->tx.claimed = false;
    c->tx.retry = retry;
    c->tx.purpose = purpose;
    c->tx.token = c->token_counter;
    c->tx.since_ms = c->last_now_ms;
    c->tx.session_id = p->session_id;
    c->tx.request_id = p->request_id;
    c->tx.length = len;
    memcpy(c->tx.bytes, wire, len);
    return COMMS_OK;
}
static bool a_active_request(const comms_a_data_t *a)
{
    return a->state == COMMS_A_REQUEST_TX || a->state == COMMS_A_WAIT_RESPONSE;
}
static bool a_active_handshake(const comms_a_data_t *a)
{
    return a->state == COMMS_A_HANDSHAKE_TX || a->state == COMMS_A_WAIT_HELLO_ACK;
}
static void a_publish(comms_a_data_t *a, comms_outcome_kind_t kind,
                      const packet_t *p)
{
    a->outcome = (comms_outcome_t){0};
    a->outcome.kind = kind;
    a->outcome.session_id = a->session_id;
    a->outcome.request_id = a->request.request_id;
    if (p != NULL) a->outcome.response = *p;
    a->outcome_ready = true;
}
static void a_recover(comms_context_t *c)
{
    comms_a_data_t *a = &c->role_data.a;
    a->state = COMMS_A_RECOVERY;
    a->recovery_since_ms = c->last_now_ms;
}
static void b_update(comms_context_t *c)
{
    comms_b_data_t *b = &c->role_data.b;
    if (b->state == COMMS_B_RECOVERY) return;
    if (b->session_id == 0u) b->state = COMMS_B_NO_SESSION;
    else if (b->worker_busy) b->state = COMMS_B_EVALUATING;
    else if (c->tx.pending || b->response_due || b->ack_due)
        b->state = COMMS_B_RESPONSE_PENDING;
    else b->state = COMMS_B_IDLE;
}
static void b_recover(comms_context_t *c)
{
    comms_b_data_t *b = &c->role_data.b;
    b->state = COMMS_B_RECOVERY;
    b->recovery_since_ms = c->last_now_ms;
    b->ack_due = false;
    b->response_due = false;
}
static void tx_failed(comms_context_t *c)
{
    clear_tx(c);
    diag(c, ERR_UART_FAILURE);
    if (c->role == COMMS_BOARD_A) {
        comms_a_data_t *a = &c->role_data.a;
        if (a_active_request(a)) a_publish(a, COMMS_TRANSPORT_FAILURE, NULL);
        a_recover(c);
    } else {
        /* Preserve current session/cache/worker. A's later retry can recover. */
        b_recover(c);
    }
}
static void b_schedule(comms_context_t *c)
{
    comms_b_data_t *b = &c->role_data.b;
    if (b->state == COMMS_B_RECOVERY || c->tx.pending) {
        b_update(c);
        return;
    }
    comms_status_t status = COMMS_OK;
    if (b->ack_due) {
        const packet_t p = packet(PACKET_HELLO_ACK, b->session_id, 0u);
        status = queue_tx(c, &p, COMMS_TX_B_ACK, b->ack_sent);
        if (status == COMMS_OK) b->ack_due = false;
    } else if (b->response_due && b->cache_valid) {
        status = queue_tx(c, &b->cached_response, COMMS_TX_B_RESPONSE, b->cache_sent);
        if (status == COMMS_OK) b->response_due = false;
    }
    if (status != COMMS_OK) {
        diag(c, ERR_INTERNAL_FAILURE);
        b_recover(c);
    }
    b_update(c);
}
static void a_timeout(comms_context_t *c)
{
    comms_a_data_t *a = &c->role_data.a;
    const bool handshake = a->state == COMMS_A_WAIT_HELLO_ACK;
    diag(c, ERR_COMM_TIMEOUT);
    if (a->retries >= COMMS_MAX_RETRANSMISSIONS) {
        diag(c, ERR_RETRY_EXHAUSTED);
        if (!handshake) a_publish(a, COMMS_RETRY_EXHAUSTED, NULL);
        a_recover(c);
        return;
    }
    packet_t p = handshake ? packet(PACKET_HELLO, a->session_id, 0u) : a->request;
    const comms_status_t status =
        queue_tx(c, &p, handshake ? COMMS_TX_A_HELLO : COMMS_TX_A_REQUEST, true);
    if (status != COMMS_OK) {
        diag(c, ERR_INTERNAL_FAILURE);
        if (!handshake) a_publish(a, COMMS_TRANSPORT_FAILURE, NULL);
        a_recover(c);
        return;
    }
    ++a->retries;
    a->state = handshake ? COMMS_A_HANDSHAKE_TX : COMMS_A_REQUEST_TX;
}

comms_status_t comms_init(comms_context_t *c, comms_role_t role,
                          comms_health_fn emit, void *user, uint64_t now)
{
    if (c == NULL || emit == NULL) return COMMS_ERR_NULL;
    if (role != COMMS_BOARD_A && role != COMMS_BOARD_B) return COMMS_ERR_ARGUMENT;
    memset(c, 0, sizeof(*c));
    c->role = role;
    c->emit = emit;
    c->emit_user = user;
    c->last_now_ms = now;
    return COMMS_OK;
}

comms_status_t comms_tick(comms_context_t *c, uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    if (now < c->last_now_ms) return COMMS_ERR_TIME;
    c->last_now_ms = now;
    if (c->rx_state == COMMS_RX_COLLECT &&
        elapsed(now, c->rx_since_ms, COMMS_FRAME_TIMEOUT_MS)) {
        c->rx_state = COMMS_RX_DISCARD;
        c->rx_length = 0u;
        diag(c, ERR_MALFORMED_PACKET);
    }
    if (c->tx.pending && elapsed(now, c->tx.since_ms, COMMS_TX_TIMEOUT_MS))
        tx_failed(c);

    if (c->role == COMMS_BOARD_A) {
        comms_a_data_t *a = &c->role_data.a;
        if ((a->state == COMMS_A_WAIT_HELLO_ACK &&
             elapsed(now, a->wait_since_ms, COMMS_HANDSHAKE_TIMEOUT_MS)) ||
            (a->state == COMMS_A_WAIT_RESPONSE &&
             elapsed(now, a->wait_since_ms, COMMS_TRANSACTION_TIMEOUT_MS))) {
            a_timeout(c);
        } else if (a->state == COMMS_A_RECOVERY && !c->tx.pending &&
                   elapsed(now, a->recovery_since_ms, COMMS_RECOVERY_MS)) {
            a->state = COMMS_A_DISCONNECTED;
        }
    } else {
        comms_b_data_t *b = &c->role_data.b;
        if (b->state == COMMS_B_RECOVERY &&
            elapsed(now, b->recovery_since_ms, COMMS_RECOVERY_MS))
            b->state = COMMS_B_NO_SESSION;
        b_schedule(c);
    }
    return COMMS_OK;
}

comms_status_t comms_take_tx(comms_context_t *c, comms_tx_frame_t *out, uint64_t now)
{
    if (c == NULL || out == NULL) return COMMS_ERR_NULL;
    const comms_status_t status = comms_tick(c, now);
    if (status != COMMS_OK) return status;
    if (!c->tx.pending || c->tx.claimed) return COMMS_NO_DATA;
    out->token = c->tx.token;
    out->length = c->tx.length;
    memcpy(out->bytes, c->tx.bytes, c->tx.length);
    memset(out->bytes + c->tx.length, 0, sizeof out->bytes - c->tx.length);
    c->tx.claimed = true;
    return COMMS_OK;
}

comms_status_t comms_tx_complete(comms_context_t *c, uint64_t token, bool sent,
                                 uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    const comms_status_t status = comms_tick(c, now);
    if (status != COMMS_OK) return status;
    if (!c->tx.pending || !c->tx.claimed || c->tx.token != token) return COMMS_STALE;
    if (!sent) {
        tx_failed(c);
        return COMMS_OK;
    }
    const comms_tx_purpose_t purpose = c->tx.purpose;
    const uint32_t session = c->tx.session_id;
    const uint16_t id = c->tx.request_id;
    const bool retry = c->tx.retry;
    clear_tx(c);
    event(c, retry ? HEALTH_EVENT_RETRY_SENT : HEALTH_EVENT_TX_FRAME,
          ERR_NONE, ERROR_CATEGORY_NONE);
    if (c->role == COMMS_BOARD_A) {
        comms_a_data_t *a = &c->role_data.a;
        /* Early matched response may already have completed the transaction. */
        if (purpose == COMMS_TX_A_HELLO && a->state == COMMS_A_HANDSHAKE_TX) {
            a->state = COMMS_A_WAIT_HELLO_ACK;
            a->sent = true;
            a->wait_since_ms = now;
        } else if (purpose == COMMS_TX_A_REQUEST && a->state == COMMS_A_REQUEST_TX) {
            a->state = COMMS_A_WAIT_RESPONSE;
            a->sent = true;
            a->wait_since_ms = now;
        }
    } else {
        comms_b_data_t *b = &c->role_data.b;
        if (purpose == COMMS_TX_B_ACK && session == b->session_id) b->ack_sent = true;
        if (purpose == COMMS_TX_B_RESPONSE && b->cache_valid &&
            session == b->cached_response.session_id && id == b->cached_response.request_id)
            b->cache_sent = true;
        b_schedule(c);
    }
    return COMMS_OK;
}

comms_status_t comms_transport_fault(comms_context_t *c, uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    if (now < c->last_now_ms) return COMMS_ERR_TIME;
    /* One explicit transport fault supersedes simultaneous timeout reports. */
    c->last_now_ms = now;
    c->rx_state = COMMS_RX_DISCARD;
    c->rx_length = 0u;
    tx_failed(c);
    return COMMS_OK;
}

comms_status_t comms_a_start_session(comms_context_t *c, uint32_t session, uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_A || session == 0u) return COMMS_ERR_ARGUMENT;
    const comms_status_t step = comms_tick(c, now);
    if (step != COMMS_OK) return step;
    comms_a_data_t *a = &c->role_data.a;
    if (a->state != COMMS_A_DISCONNECTED || a->outcome_ready || c->tx.pending)
        return COMMS_ERR_STATE;
    if (session == a->session_id || session == a->previous_session)
        return COMMS_ERR_ARGUMENT;
    const packet_t p = packet(PACKET_HELLO, session, 0u);
    const comms_status_t status = queue_tx(c, &p, COMMS_TX_A_HELLO, false);
    if (status != COMMS_OK) return status;
    a->previous_session = a->session_id;
    a->session_id = session;
    a->next_id = 1u;
    a->retries = 0u;
    a->sent = false;
    a->state = COMMS_A_HANDSHAKE_TX;
    return COMMS_OK;
}
comms_status_t comms_a_submit(comms_context_t *c, const uint8_t *expression,
                              size_t length, uint64_t now)
{
    if (c == NULL || expression == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_A || length == 0u || length > PACKET_MAX_PAYLOAD_SIZE)
        return COMMS_ERR_ARGUMENT;
    const comms_status_t step = comms_tick(c, now);
    if (step != COMMS_OK) return step;
    comms_a_data_t *a = &c->role_data.a;
    if (a->state != COMMS_A_READY || a->outcome_ready || c->tx.pending ||
        a->next_id == 0u || a->next_id > UINT16_MAX) return COMMS_ERR_STATE;
    packet_t p = packet(PACKET_EXPR_REQUEST, a->session_id, (uint16_t)a->next_id);
    p.payload_length = (uint8_t)length;
    memcpy(p.payload, expression, length);
    const comms_status_t status = queue_tx(c, &p, COMMS_TX_A_REQUEST, false);
    if (status != COMMS_OK) return status;
    a->request = p;
    ++a->next_id; /* 65536 is representable; next session before reuse. */
    a->state = COMMS_A_REQUEST_TX;
    a->retries = 0u;
    a->sent = false;
    return COMMS_OK;
}
comms_status_t comms_a_take_outcome(comms_context_t *c, comms_outcome_t *out)
{
    if (c == NULL || out == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_A) return COMMS_ERR_STATE;
    if (!c->role_data.a.outcome_ready) return COMMS_NO_DATA;
    *out = c->role_data.a.outcome;
    c->role_data.a.outcome_ready = false;
    return COMMS_OK;
}

static error_code_t remote_diagnostic(uint8_t code)
{
    switch (code) {
    case EXPR_ERR_SYNTAX: return ERR_EXPRESSION_SYNTAX;
    case EXPR_ERR_UNSUPPORTED: return ERR_UNSUPPORTED_OPERATION;
    case EXPR_ERR_DIVISION_BY_ZERO: return ERR_DIVISION_BY_ZERO;
    case EXPR_ERR_DOMAIN: return ERR_MATH_DOMAIN;
    case EXPR_ERR_OVERFLOW: return ERR_NUMERIC_OVERFLOW;
    /* Remote internal/capacity error is not a local internal/system failure. */
    default: return ERR_UNEXPECTED_RESPONSE;
    }
}
static void cancel_unclaimed(comms_context_t *c)
{
    if (c->tx.pending && !c->tx.claimed) clear_tx(c);
}
static void a_receive(comms_context_t *c, const packet_t *p)
{
    comms_a_data_t *a = &c->role_data.a;
    if (p->session_id != a->session_id || a->session_id == 0u) {
        diag(c, ERR_UNEXPECTED_RESPONSE);
        return;
    }
    const bool attempted = a->sent || (c->tx.pending && c->tx.claimed);
    if (a_active_handshake(a) && attempted &&
        p->message_type == PACKET_HELLO_ACK && p->request_id == 0u) {
        cancel_unclaimed(c);
        a->state = COMMS_A_READY;
        recovered(c); /* matching handshake completes verified link recovery */
        return;
    }
    if (!a_active_request(a) || !attempted || p->request_id != a->request.request_id) {
        diag(c, ERR_UNEXPECTED_RESPONSE);
        return;
    }
    switch (p->message_type) {
    case PACKET_BUSY:
        /* Advisory only: do not reset timeout or retry budget. */
        return;
    case PACKET_EXPR_RESULT:
        a_publish(a, COMMS_RESULT, p);
        recovered(c);
        break;
    case PACKET_EXPR_ERROR:
        a_publish(a, COMMS_EXPRESSION_ERROR, p);
        diag(c, remote_diagnostic(p->payload[0]));
        recovered(c);
        break;
    case PACKET_PROTOCOL_ERROR:
        a_publish(a, COMMS_PROTOCOL_ERROR, p);
        diag(c, ERR_UNEXPECTED_RESPONSE);
        break;
    default:
        diag(c, ERR_UNEXPECTED_RESPONSE);
        return;
    }
    cancel_unclaimed(c);
    if (a->next_id > UINT16_MAX) a_recover(c);
    else a->state = COMMS_A_READY;
}

static bool same_job(const comms_eval_job_t *job, const packet_t *p)
{
    return job->session_id == p->session_id && job->request_id == p->request_id;
}
static bool same_payload(const comms_eval_job_t *job, const packet_t *p)
{
    return job->length == p->payload_length &&
           memcmp(job->expression, p->payload, job->length) == 0;
}
static void b_aux(comms_context_t *c, uint8_t type, const packet_t *request, uint8_t code)
{
    /* Advisory replies are best effort; no extra unbounded TX queue.
     * A's bounded timeout handles an occupied slot. Cached terminal reply
     * and handshake ACK have priority. */
    if (c->tx.pending || c->role_data.b.ack_due || c->role_data.b.response_due) return;
    packet_t p = packet(type, request->session_id, request->request_id);
    if (type == PACKET_PROTOCOL_ERROR) {
        p.payload_length = 1u;
        p.payload[0] = code;
    }
    if (queue_tx(c, &p, COMMS_TX_B_AUX, false) != COMMS_OK)
        diag(c, ERR_INTERNAL_FAILURE);
    b_update(c);
}
static void b_conflict(comms_context_t *c, const packet_t *p, uint8_t code)
{
    diag(c, ERR_UNEXPECTED_RESPONSE);
    b_aux(c, PACKET_PROTOCOL_ERROR, p, code);
}
static void b_receive(comms_context_t *c, const packet_t *p)
{
    comms_b_data_t *b = &c->role_data.b;
    if (b->state == COMMS_B_RECOVERY) return;
    if (p->message_type == PACKET_HELLO) {
        if (p->session_id == 0u || p->request_id != 0u ||
            p->session_id == b->previous_session) {
            diag(c, ERR_UNEXPECTED_RESPONSE);
            return;
        }
        if (p->session_id != b->session_id) {
            cancel_unclaimed(c);
            b->previous_session = b->session_id;
            b->session_id = p->session_id;
            b->highest_id = 0u;
            b->cache_valid = false;
            b->cache_sent = false;
            b->response_due = false;
            b->ack_sent = false;
            /* Unclaimed old application job may be cancelled. A dispatched
             * job must drain; its tagged old completion never enters cache. */
            if (b->worker_busy && !b->job_dispatched) b->worker_busy = false;
        }
        /* Same-session HELLO is idempotent. Avoid redundant queued ACKs. */
        if (!(c->tx.pending && c->tx.purpose == COMMS_TX_B_ACK &&
              c->tx.session_id == b->session_id))
            b->ack_due = true;
        b_schedule(c);
        return;
    }
    if (p->message_type != PACKET_EXPR_REQUEST || b->session_id == 0u ||
        p->session_id != b->session_id) {
        diag(c, ERR_UNEXPECTED_RESPONSE);
        return;
    }
    if (p->request_id == 0u) {
        b_conflict(c, p, COMMS_PROTOCOL_BAD_ID);
        return;
    }
    if (b->cache_valid && same_job(&b->cached_job, p)) {
        if (!same_payload(&b->cached_job, p)) {
            b_conflict(c, p, COMMS_PROTOCOL_CONFLICT);
        } else if (!(c->tx.pending && c->tx.purpose == COMMS_TX_B_RESPONSE &&
                     c->tx.session_id == p->session_id && c->tx.request_id == p->request_id)) {
            b->response_due = true;
            b_schedule(c);
        }
        return;
    }
    if (b->worker_busy && same_job(&b->job, p)) {
        if (!same_payload(&b->job, p)) b_conflict(c, p, COMMS_PROTOCOL_CONFLICT);
        else b_aux(c, PACKET_BUSY, p, 0u);
        return;
    }
    if (p->request_id <= b->highest_id) {
        b_conflict(c, p, COMMS_PROTOCOL_STALE_ID);
        return;
    }
    /* Preserve any promised terminal response until it can be queued. */
    if (b->worker_busy || b->response_due ||
        (c->tx.pending && c->tx.purpose == COMMS_TX_B_RESPONSE)) {
        b_aux(c, PACKET_BUSY, p, 0u);
        return;
    }
    b->job = (comms_eval_job_t){0};
    b->job.session_id = p->session_id;
    b->job.request_id = p->request_id;
    b->job.length = p->payload_length;
    memcpy(b->job.expression, p->payload, p->payload_length);
    b->highest_id = p->request_id;
    b->worker_busy = true;
    b->job_dispatched = false;
    if (b->ack_sent) recovered(c); /* current-session request after actual ACK */
    b_update(c);
}
static void receive_packet(comms_context_t *c, const packet_t *p)
{
    event(c, HEALTH_EVENT_RX_FRAME, ERR_NONE, ERROR_CATEGORY_NONE);
    if (c->role == COMMS_BOARD_A) a_receive(c, p);
    else b_receive(c, p);
}
comms_status_t comms_receive(comms_context_t *c, const uint8_t *bytes,
                             size_t length, uint64_t now)
{
    if (c == NULL || (length != 0u && bytes == NULL)) return COMMS_ERR_NULL;
    const comms_status_t step = comms_tick(c, now);
    if (step != COMMS_OK) return step;
    for (size_t i = 0u; i < length; ++i) {
        const uint8_t byte = bytes[i];
        if (byte == PACKET_DELIMITER) {
            if (c->rx_state == COMMS_RX_COLLECT) {
                packet_t p;
                const packet_status_t status = packet_decode(c->rx, c->rx_length, &p);
                c->rx_state = COMMS_RX_IDLE;
                c->rx_length = 0u;
                if (status == PACKET_OK) receive_packet(c, &p);
                else diag(c, error_from_packet_status(status));
            } else {
                c->rx_state = COMMS_RX_IDLE;
                c->rx_length = 0u;
            }
        } else if (c->rx_state != COMMS_RX_DISCARD) {
            if (c->rx_state == COMMS_RX_IDLE) {
                c->rx_state = COMMS_RX_COLLECT;
                c->rx_since_ms = now;
            }
            if (c->rx_length >= PACKET_MAX_ENCODED_SIZE) {
                c->rx_state = COMMS_RX_DISCARD;
                c->rx_length = 0u;
                diag(c, ERR_MALFORMED_PACKET);
            } else c->rx[c->rx_length++] = byte;
        }
    }
    return COMMS_OK;
}

comms_status_t comms_b_take_job(comms_context_t *c, comms_eval_job_t *out)
{
    if (c == NULL || out == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_B) return COMMS_ERR_STATE;
    comms_b_data_t *b = &c->role_data.b;
    if (!b->worker_busy || b->job_dispatched) return COMMS_NO_DATA;
    *out = b->job;
    b->job_dispatched = true;
    return COMMS_OK;
}
comms_status_t comms_b_return_job(comms_context_t *c, uint32_t session,
                                  uint16_t id, uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_B) return COMMS_ERR_STATE;
    const comms_status_t step = comms_tick(c, now);
    if (step != COMMS_OK) return step;
    comms_b_data_t *b = &c->role_data.b;
    if (!b->worker_busy || !b->job_dispatched ||
        session != b->job.session_id || id != b->job.request_id) return COMMS_STALE;
    /* Adapter guarantees that the job was NEVER delivered to worker. */
    b->job_dispatched = false;
    if (session != b->session_id) {
        b->worker_busy = false;
        b_schedule(c);
        return COMMS_STALE;
    }
    b_update(c);
    return COMMS_OK;
}
static uint8_t expression_error(error_code_t code)
{
    switch (code) {
    case ERR_EXPRESSION_LENGTH:
    case ERR_EXPRESSION_SYNTAX: return EXPR_ERR_SYNTAX;
    case ERR_UNSUPPORTED_OPERATION: return EXPR_ERR_UNSUPPORTED;
    case ERR_DIVISION_BY_ZERO: return EXPR_ERR_DIVISION_BY_ZERO;
    case ERR_MATH_DOMAIN: return EXPR_ERR_DOMAIN;
    case ERR_NUMERIC_OVERFLOW: return EXPR_ERR_OVERFLOW;
    case ERR_CAPACITY_EXCEEDED: return EXPR_ERR_CAPACITY;
    default: return EXPR_ERR_INTERNAL;
    }
}
static void encode_double(double value, uint8_t *out)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    for (size_t i = 0u; i < 8u; ++i)
        out[i] = (uint8_t)(bits >> (56u - (unsigned int)i * 8u));
}
comms_status_t comms_result_value(const packet_t *p, double *out)
{
    if (p == NULL || out == NULL) return COMMS_ERR_NULL;
    if (p->version != PACKET_VERSION || p->message_type != PACKET_EXPR_RESULT ||
        p->payload_length != 8u) return COMMS_ERR_PACKET;
    uint64_t bits = 0u;
    for (size_t i = 0u; i < 8u; ++i) bits = (bits << 8u) | p->payload[i];
    /* Reject NaN/Inf before converting. */
    if ((bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000))
        return COMMS_ERR_PACKET;
    double value;
    memcpy(&value, &bits, sizeof value);
    *out = value;
    return COMMS_OK;
}
comms_status_t comms_b_complete_eval(comms_context_t *c, uint32_t session,
                                      uint16_t id, parser_status_t status,
                                      double result, size_t position,
                                      uint64_t now)
{
    if (c == NULL) return COMMS_ERR_NULL;
    if (c->role != COMMS_BOARD_B) return COMMS_ERR_STATE;
    const comms_status_t step = comms_tick(c, now);
    if (step != COMMS_OK) return step;
    comms_b_data_t *b = &c->role_data.b;
    if (!b->worker_busy || !b->job_dispatched ||
        session != b->job.session_id || id != b->job.request_id) return COMMS_STALE;

    error_code_t code = status == PARSER_OK ? ERR_NONE : error_from_parser_status(status);
    if (status != PARSER_OK && code == ERR_NONE) code = ERR_UNKNOWN;
    if (code == ERR_NONE && !isfinite(result)) code = ERR_NUMERIC_OVERFLOW;
    if (code == ERR_NONE) event(c, HEALTH_EVENT_EVAL_SUCCESS, ERR_NONE, ERROR_CATEGORY_NONE);
    else event(c, HEALTH_EVENT_EVAL_FAILURE, code, ERROR_CATEGORY_NONE);
    b->worker_busy = false;
    b->job_dispatched = false;
    if (session != b->session_id) {
        /* This was a real local evaluation but no longer a current response. */
        b_schedule(c);
        return COMMS_STALE;
    }

    packet_t p = packet(code == ERR_NONE ? PACKET_EXPR_RESULT : PACKET_EXPR_ERROR,
                        session, id);
    if (code == ERR_NONE) {
        p.payload_length = 8u;
        encode_double(result, p.payload);
    } else {
        p.payload[0] = expression_error(code);
        p.payload_length = 1u;
        if (position < PACKET_MAX_PAYLOAD_SIZE && position <= b->job.length) {
            p.payload[1] = (uint8_t)position;
            p.payload_length = 2u;
        }
    }
    b->cached_job = b->job;
    b->cached_response = p;
    b->cache_valid = true;
    b->cache_sent = false;
    b->response_due = true;
    b_schedule(c);
    return COMMS_OK;
}
