#include "communications_handling.h"
#include <stdio.h>

/* Isolated link/smoke app. This simulates a worker result; it is not actual
 * UART, FreeRTOS queue or parser execution. Static caller storage is attributed
 * to main, not the portable communications component. */
static comms_context_t a,b;
static health_context_t ha,hb;
static bool health_ok = true;
static comms_tx_frame_t frame;
static comms_eval_job_t job;
static comms_outcome_t answer;

static void health_sink(void *user,const health_event_t *event,uint64_t now)
{
    if (health_record_event((health_context_t *)user,event,now)!=HEALTH_OK)
        health_ok=false;
}
static bool transfer(comms_context_t *from,comms_context_t *to,uint64_t now)
{
    return comms_take_tx(from,&frame,now)==COMMS_OK &&
           comms_tx_complete(from,frame.token,true,now)==COMMS_OK &&
           comms_receive(to,frame.bytes,frame.length,now)==COMMS_OK;
}
void app_main(void)
{
    double value=0.0;
    if (health_init(&ha,0)!=HEALTH_OK || health_init(&hb,0)!=HEALTH_OK ||
        comms_init(&a,COMMS_BOARD_A,health_sink,&ha,0)!=COMMS_OK ||
        comms_init(&b,COMMS_BOARD_B,health_sink,&hb,0)!=COMMS_OK ||
        comms_a_start_session(&a,1,0)!=COMMS_OK ||
        !transfer(&a,&b,0) || !transfer(&b,&a,0) ||
        comms_a_submit(&a,(const uint8_t *)"5+3",3,1)!=COMMS_OK ||
        !transfer(&a,&b,1) ||
        comms_b_take_job(&b,&job)!=COMMS_OK ||
        comms_b_return_job(&b,job.session_id,job.request_id,1)!=COMMS_OK ||
        comms_b_take_job(&b,&job)!=COMMS_OK ||
        comms_b_complete_eval(&b,job.session_id,job.request_id,PARSER_OK,8.0,
                              PARSER_NO_POSITION,2)!=COMMS_OK ||
        !transfer(&b,&a,2) || comms_a_take_outcome(&a,&answer)!=COMMS_OK ||
        answer.kind!=COMMS_RESULT ||
        comms_result_value(&answer.response,&value)!=COMMS_OK ||
        comms_tick(&a,3)!=COMMS_OK || value!=8.0 || !health_ok ||
        hb.counters.evaluations_ok!=1u ||
        comms_transport_fault(&a,4)!=COMMS_OK ||
        a.role_data.a.state!=COMMS_A_RECOVERY || !health_ok) {
        puts("COMMUNICATIONS TARGET SMOKE FAILED");
        return;
    }
    printf("Context: %zu B; TX copy: %zu B; eval job: %zu B; outcome: %zu B\n",
           sizeof(comms_context_t),sizeof(comms_tx_frame_t),
           sizeof(comms_eval_job_t),sizeof(comms_outcome_t));
    puts("COMMUNICATIONS TARGET SMOKE PASSED");
}
