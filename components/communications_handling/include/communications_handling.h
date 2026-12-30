#ifndef COMMUNICATIONS_HANDLING_H
#define COMMUNICATIONS_HANDLING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "packet_handling.h"
#include "health_monitor.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    COMMS_TRANSACTION_TIMEOUT_MS = 200,
    COMMS_HANDSHAKE_TIMEOUT_MS = 200,
    COMMS_TX_TIMEOUT_MS = 200,
    COMMS_FRAME_TIMEOUT_MS = 50,
    COMMS_RECOVERY_MS = 1000,
    COMMS_MAX_RETRANSMISSIONS = 3,
    COMMS_BUFFER_SIZE = PACKET_RECOMMENDED_BUFFER_SIZE
};

/* Provisional local protocol-error registry; does not change packet codec. */
enum {
    COMMS_PROTOCOL_CONFLICT = 1,
    COMMS_PROTOCOL_STALE_ID = 2,
    COMMS_PROTOCOL_BAD_ID = 3
};

typedef enum { COMMS_BOARD_A = 0, COMMS_BOARD_B } comms_role_t;
typedef enum {
    COMMS_OK = 0, COMMS_NO_DATA, COMMS_STALE,
    COMMS_ERR_NULL, COMMS_ERR_ARGUMENT, COMMS_ERR_STATE,
    COMMS_ERR_TIME, COMMS_ERR_PACKET, COMMS_ERR_CAPACITY
} comms_status_t;

/* Seven A states, five B states. Separate RX and TX substates. */
typedef enum {
    COMMS_A_DISCONNECTED = 0, COMMS_A_HANDSHAKE_TX, COMMS_A_WAIT_HELLO_ACK,
    COMMS_A_READY, COMMS_A_REQUEST_TX, COMMS_A_WAIT_RESPONSE, COMMS_A_RECOVERY
} comms_a_state_t;
typedef enum {
    COMMS_B_NO_SESSION = 0, COMMS_B_IDLE, COMMS_B_EVALUATING,
    COMMS_B_RESPONSE_PENDING, COMMS_B_RECOVERY
} comms_b_state_t;
typedef enum {
    COMMS_RX_IDLE = 0, COMMS_RX_COLLECT, COMMS_RX_DISCARD
} comms_rx_state_t;

typedef enum {
    COMMS_RESULT = 0, COMMS_EXPRESSION_ERROR, COMMS_PROTOCOL_ERROR,
    COMMS_RETRY_EXHAUSTED, COMMS_TRANSPORT_FAILURE
} comms_outcome_kind_t;

typedef struct {
    comms_outcome_kind_t kind;
    uint32_t session_id;
    uint16_t request_id;
    packet_t response; /* Valid only for RESULT, EXPRESSION_ERROR, PROTOCOL_ERROR. */
} comms_outcome_t;

typedef struct {
    uint32_t session_id;
    uint16_t request_id;
    uint8_t length;
    uint8_t expression[PACKET_MAX_PAYLOAD_SIZE]; /* not NUL terminated */
} comms_eval_job_t;

typedef struct {
    uint64_t token;
    size_t length;
    uint8_t bytes[COMMS_BUFFER_SIZE];
} comms_tx_frame_t;

/* Callback must immediately copy the event if queued, must never block
 * indefinitely or re-enter the context. Integration owns queue/drop accounting.
 * Timestamp is owner processing time; health task uses its own monotonic time. */
typedef void (*comms_health_fn)(void *user, const health_event_t *event,
                                uint64_t now_ms);

/* Storage is public solely for static caller allocation and white-box tests.
 * Only the communication owner may read/write this context. */
typedef enum {
    COMMS_TX_A_HELLO = 0, COMMS_TX_A_REQUEST, COMMS_TX_B_ACK,
    COMMS_TX_B_RESPONSE, COMMS_TX_B_AUX
} comms_tx_purpose_t;
typedef struct {
    bool pending, claimed, retry;
    comms_tx_purpose_t purpose;
    uint64_t token, since_ms;
    uint32_t session_id;
    uint16_t request_id;
    size_t length;
    uint8_t bytes[COMMS_BUFFER_SIZE];
} comms_tx_slot_t;

typedef struct {
    comms_a_state_t state;
    uint32_t session_id, previous_session, next_id;
    uint64_t wait_since_ms, recovery_since_ms;
    unsigned int retries;
    bool sent, outcome_ready;
    packet_t request;
    comms_outcome_t outcome;
} comms_a_data_t;

typedef struct {
    comms_b_state_t state;
    uint32_t session_id, previous_session;
    uint16_t highest_id;
    uint64_t recovery_since_ms;
    bool worker_busy, job_dispatched;
    bool cache_valid, cache_sent, response_due;
    bool ack_due, ack_sent;
    comms_eval_job_t job, cached_job;
    packet_t cached_response;
} comms_b_data_t;

typedef struct {
    comms_role_t role;
    comms_health_fn emit;
    void *emit_user;
    uint64_t last_now_ms, token_counter;
    comms_rx_state_t rx_state;
    uint64_t rx_since_ms;
    size_t rx_length;
    uint8_t rx[COMMS_BUFFER_SIZE];
    comms_tx_slot_t tx;
    union { comms_a_data_t a; comms_b_data_t b; } role_data;
} comms_context_t;

/* Initialise before all other calls; no dynamic allocation.
 * All objects non-overlapping, owner serialises all calls. Time must be
 * monotonic uint64_t ms. Equal timestamps accepted; backward time rejected.
 * Time-bearing operations service due timeouts first, even if later refused
 * for state reasons. Outputs unchanged on non-OK. */
comms_status_t comms_init(comms_context_t *ctx, comms_role_t role,
                          comms_health_fn emit, void *user, uint64_t now_ms);
comms_status_t comms_tick(comms_context_t *ctx, uint64_t now_ms);
comms_status_t comms_receive(comms_context_t *ctx, const uint8_t *bytes,
                             size_t length, uint64_t now_ms);

/* Transfer exactly one TX intention to the transport adapter. The caller
 * owns this copy. Report actual complete-frame transmission, not queueing.
 * On timeout/failure, adapter must stop/flush old TX before claiming another
 * and resynchronise with a delimiter as needed. Tokens reject stale callbacks.
 * The core cannot cancel a physical UART operation. */
comms_status_t comms_take_tx(comms_context_t *ctx, comms_tx_frame_t *out,
                             uint64_t now_ms);
comms_status_t comms_tx_complete(comms_context_t *ctx, uint64_t token,
                                 bool sent, uint64_t now_ms);

/* Report a distinct RX/transport fault (e.g. UART FIFO overflow). Fault takes
 * precedence over timeouts at the same timestamp; invalidate partial frame
 * and outstanding TX, enter bounded recovery. Adapter must flush/quiesce UART. */
comms_status_t comms_transport_fault(comms_context_t *ctx, uint64_t now_ms);

/* Session ID is supplied by adapter, nonzero and fresh. Request IDs 1..65535;
 * zero reserved for handshake. Recovery ends in DISCONNECTED; adapter
 * supplies a fresh session rather than reusing one. */
comms_status_t comms_a_start_session(comms_context_t *ctx, uint32_t session_id,
                                     uint64_t now_ms);
comms_status_t comms_a_submit(comms_context_t *ctx, const uint8_t *expression,
                              size_t length, uint64_t now_ms);
comms_status_t comms_a_take_outcome(comms_context_t *ctx, comms_outcome_t *out);

/* Board B application task receives copied job and later posts a tagged
 * completion to owner, never calls the context concurrently. One worker,
 * one outstanding job, no duplicate dispatch. Known completion from an
 * invalidated session frees worker and logs outcome, but returns STALE. */
comms_status_t comms_b_take_job(comms_context_t *ctx, comms_eval_job_t *out);
/* Use ONLY when adapter can prove the copied job was never delivered (e.g.
 * queue send failed). Makes current job available again or cancels stale job.
 * Never call after successful delivery, even if completion is delayed. */
comms_status_t comms_b_return_job(comms_context_t *ctx, uint32_t session_id,
                                  uint16_t request_id, uint64_t now_ms);
comms_status_t comms_b_complete_eval(comms_context_t *ctx, uint32_t session_id,
                                      uint16_t request_id, parser_status_t status,
                                      double result, size_t position,
                                      uint64_t now_ms);

/* Decode an already packet-validated finite big-endian result. */
comms_status_t comms_result_value(const packet_t *packet, double *out);

#ifdef __cplusplus
}
#endif
#endif
