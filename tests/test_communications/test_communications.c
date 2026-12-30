#include "communications_handling.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static unsigned long checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#x); exit(EXIT_FAILURE); \
} } while (0)

typedef struct { comms_context_t c; health_context_t h; } node_t;
static void health_sink(void *user, const health_event_t *e, uint64_t now)
{
    CHECK(health_record_event((health_context_t *)user, e, now) == HEALTH_OK);
}
static void init(node_t *n, comms_role_t role, uint64_t t)
{
    CHECK(health_init(&n->h,t)==HEALTH_OK);
    CHECK(comms_init(&n->c,role,health_sink,&n->h,t)==COMMS_OK);
}
static comms_tx_frame_t take(node_t *n, uint64_t t)
{
    comms_tx_frame_t f;
    CHECK(comms_take_tx(&n->c,&f,t)==COMMS_OK);
    CHECK(f.length>=PACKET_MIN_WIRE_SIZE && f.length<=PACKET_MAX_WIRE_SIZE);
    CHECK(f.bytes[f.length-1u]==0u);
    return f;
}
static packet_t decode(const comms_tx_frame_t *f)
{
    packet_t p;
    CHECK(packet_decode(f->bytes,f->length-1u,&p)==PACKET_OK);
    return p;
}
static void complete(node_t *n,const comms_tx_frame_t *f,uint64_t t)
{
    CHECK(comms_tx_complete(&n->c,f->token,true,t)==COMMS_OK);
}
static packet_t send(node_t *from,node_t *to,uint64_t t)
{
    const comms_tx_frame_t f=take(from,t);
    const packet_t p=decode(&f);
    complete(from,&f,t);
    /* Split arbitrary UART reads, including delimiter arrival separately. */
    const size_t split=f.length/2u;
    CHECK(comms_receive(&to->c,f.bytes,split,t)==COMMS_OK);
    CHECK(comms_receive(&to->c,f.bytes+split,f.length-split,t)==COMMS_OK);
    return p;
}
static void no_tx(node_t *n,uint64_t t)
{
    comms_tx_frame_t f;
    memset(&f,0xa5,sizeof f);
    unsigned char copy[sizeof f];
    memcpy(copy,&f,sizeof f);
    CHECK(comms_take_tx(&n->c,&f,t)==COMMS_NO_DATA);
    CHECK(memcmp(copy,&f,sizeof f)==0);
}
static void no_job(node_t *n)
{
    comms_eval_job_t j;
    memset(&j,0xa5,sizeof j);
    unsigned char copy[sizeof j];
    memcpy(copy,&j,sizeof j);
    CHECK(comms_b_take_job(&n->c,&j)==COMMS_NO_DATA);
    CHECK(memcmp(copy,&j,sizeof j)==0);
}
static comms_eval_job_t job(node_t *n)
{
    comms_eval_job_t j;
    CHECK(comms_b_take_job(&n->c,&j)==COMMS_OK);
    no_job(n);
    return j;
}
static comms_outcome_t outcome(node_t *a)
{
    comms_outcome_t o;
    CHECK(comms_a_take_outcome(&a->c,&o)==COMMS_OK);
    comms_outcome_t spare;
    memset(&spare,0x5a,sizeof spare);
    unsigned char copy[sizeof spare];
    memcpy(copy,&spare,sizeof spare);
    CHECK(comms_a_take_outcome(&a->c,&spare)==COMMS_NO_DATA);
    CHECK(memcmp(copy,&spare,sizeof spare)==0);
    return o;
}
static packet_t make(uint8_t type,uint32_t session,uint16_t id,
                     const uint8_t *data,size_t len)
{
    packet_t p={0};
    CHECK(len<=PACKET_MAX_PAYLOAD_SIZE);
    p.version=PACKET_VERSION;
    p.message_type=type; p.session_id=session; p.request_id=id;
    p.payload_length=(uint8_t)len;
    if(len) memcpy(p.payload,data,len);
    return p;
}
static comms_tx_frame_t wire(const packet_t *p)
{
    comms_tx_frame_t f={0};
    CHECK(packet_encode(p,f.bytes,sizeof f.bytes,&f.length)==PACKET_OK);
    return f;
}
static void inject(node_t *n,const packet_t *p,uint64_t t)
{
    comms_tx_frame_t f=wire(p);
    CHECK(comms_receive(&n->c,f.bytes,f.length,t)==COMMS_OK);
}
static packet_t request(uint32_t s,uint16_t i,const char *expr)
{
    return make(PACKET_EXPR_REQUEST,s,i,(const uint8_t *)expr,strlen(expr));
}
static packet_t control(uint8_t type,uint32_t s,uint16_t id)
{
    return make(type,s,id,NULL,0u);
}
static packet_t result8(uint32_t s,uint16_t id)
{
    const uint8_t bytes[]={0x40,0x20,0,0,0,0,0,0}; /* IEEE 754 8.0 */
    return make(PACKET_EXPR_RESULT,s,id,bytes,sizeof bytes);
}
static void handshake(node_t *a,node_t *b,uint32_t s,uint64_t t)
{
    CHECK(comms_a_start_session(&a->c,s,t)==COMMS_OK);
    CHECK(a->c.role_data.a.state==COMMS_A_HANDSHAKE_TX);
    const packet_t h=send(a,b,t);
    CHECK(h.message_type==PACKET_HELLO && h.request_id==0u && h.session_id==s);
    CHECK(a->c.role_data.a.state==COMMS_A_WAIT_HELLO_ACK);
    const packet_t ack=send(b,a,t);
    CHECK(ack.message_type==PACKET_HELLO_ACK && ack.request_id==0u && ack.session_id==s);
    CHECK(a->c.role_data.a.state==COMMS_A_READY);
    CHECK(b->c.role_data.b.state==COMMS_B_IDLE);
}
static void submit(node_t *a,const char *expr,uint64_t t)
{
    CHECK(comms_a_submit(&a->c,(const uint8_t *)expr,strlen(expr),t)==COMMS_OK);
}
static void eval_ok(node_t *b,const comms_eval_job_t *j,double v,uint64_t now)
{
    CHECK(comms_b_complete_eval(&b->c,j->session_id,j->request_id,PARSER_OK,v,
                                PARSER_NO_POSITION,now)==COMMS_OK);
}
static double value(const comms_outcome_t *o)
{
    CHECK(o->kind==COMMS_RESULT);
    double v=0.0;
    CHECK(comms_result_value(&o->response,&v)==COMMS_OK);
    return v;
}

static void test_normal(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,0x10203040u,0);
    const uint8_t bad[]={0xff};
    CHECK(comms_a_submit(&a.c,bad,sizeof bad,1)==COMMS_ERR_PACKET);
    CHECK(a.c.role_data.a.next_id==1u);
    CHECK(comms_a_submit(&a.c,bad,0u,1)==COMMS_ERR_ARGUMENT);
    submit(&a,"5+3",1);
    CHECK(comms_a_submit(&a.c,(const uint8_t*)"1",1,1)==COMMS_ERR_STATE);
    packet_t p=send(&a,&b,2);
    CHECK(p.message_type==PACKET_EXPR_REQUEST && p.request_id==1u);
    CHECK(b.c.role_data.b.state==COMMS_B_EVALUATING);
    comms_eval_job_t j=job(&b);
    CHECK(j.length==3u && memcmp(j.expression,"5+3",3)==0);
    CHECK(comms_b_complete_eval(&b.c,j.session_id,2,PARSER_OK,8.0,0,2)==COMMS_STALE);
    eval_ok(&b,&j,8.0,3);
    CHECK(b.c.role_data.b.state==COMMS_B_RESPONSE_PENDING);
    p=send(&b,&a,4);
    CHECK(p.message_type==PACKET_EXPR_RESULT);
    CHECK(p.payload[0]==0x40 && p.payload[1]==0x20);
    CHECK(a.c.role_data.a.state==COMMS_A_READY);
    CHECK(comms_a_submit(&a.c,(const uint8_t*)"1",1,4)==COMMS_ERR_STATE);
    comms_outcome_t o=outcome(&a);
    CHECK(o.request_id==1u && value(&o)==8.0);
    CHECK(b.h.counters.evaluations_ok==1u && a.h.counters.evaluations_ok==0u);
    CHECK(a.h.counters.tx_frames==2u && a.h.counters.rx_frames==2u);
    CHECK(b.h.counters.tx_frames==2u && b.h.counters.rx_frames==2u);

    submit(&a,"1/0",5); (void)send(&a,&b,5); j=job(&b);
    CHECK(comms_b_complete_eval(&b.c,j.session_id,j.request_id,PARSER_ERR_DIV_ZERO,
                                123.0,1,6)==COMMS_OK);
    p=send(&b,&a,6); o=outcome(&a);
    CHECK(o.kind==COMMS_EXPRESSION_ERROR && o.request_id==2u);
    CHECK(p.payload_length==2u && p.payload[0]==EXPR_ERR_DIVISION_BY_ZERO && p.payload[1]==1u);
    CHECK(b.h.counters.evaluations_failed==1u && a.h.counters.evaluations_failed==0u);
    CHECK(b.h.counters.by_code[ERR_DIVISION_BY_ZERO]==1u);
    CHECK(a.h.counters.by_code[ERR_DIVISION_BY_ZERO]==1u);
    health_snapshot_t s;
    CHECK(health_snapshot(&b.h,6,&s)==HEALTH_OK && s.state==HEALTH_HEALTHY);

    uint8_t max[PACKET_MAX_PAYLOAD_SIZE]; memset(max,'1',sizeof max);
    CHECK(comms_a_submit(&a.c,max,sizeof max,7)==COMMS_OK);
    p=send(&a,&b,7); CHECK(p.payload_length==PACKET_MAX_PAYLOAD_SIZE);
    j=job(&b); CHECK(j.length==PACKET_MAX_PAYLOAD_SIZE);
    CHECK(memcmp(j.expression,max,sizeof max)==0);
    CHECK(comms_b_complete_eval(&b.c,j.session_id,j.request_id,PARSER_ERR_SYNTAX,
                                0.0,128,7)==COMMS_OK);
    p=send(&b,&a,7); CHECK(p.payload_length==1u);
    o=outcome(&a); CHECK(o.kind==COMMS_EXPRESSION_ERROR);
    submit(&a,"-0",8); (void)send(&a,&b,8); j=job(&b);
    eval_ok(&b,&j,-0.0,8); (void)send(&b,&a,8); o=outcome(&a);
    CHECK(signbit(value(&o)));
    submit(&a,"1",9); (void)send(&a,&b,9); j=job(&b);
    eval_ok(&b,&j,INFINITY,9); p=send(&b,&a,9); o=outcome(&a);
    CHECK(o.kind==COMMS_EXPRESSION_ERROR && p.payload[0]==EXPR_ERR_OVERFLOW);
    double untouched=33.0; p=make(PACKET_EXPR_RESULT,1,1,(const uint8_t*)"12345678",8);
    p.payload[0]=0x7f; p.payload[1]=0xf0;
    CHECK(comms_result_value(&p,&untouched)==COMMS_ERR_PACKET && untouched==33.0);
    puts("PASS normal handshake, result/error, max payload, binary64, nonfinite rejection");
}

static void test_retry_duplicate(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    CHECK(comms_a_start_session(&a.c,1,0)==COMMS_OK);
    (void)send(&a,&b,0);
    /* Drop first ACK after the sender actually transmits it. */
    comms_tx_frame_t f=take(&b,0); complete(&b,&f,0);
    no_tx(&a,199);
    CHECK(comms_tick(&a.c,200)==COMMS_OK);
    packet_t p=send(&a,&b,200);
    CHECK(p.message_type==PACKET_HELLO && a.h.counters.retries_sent==1u);
    p=send(&b,&a,200);
    CHECK(p.message_type==PACKET_HELLO_ACK && b.h.counters.retries_sent==1u);
    CHECK(a.c.role_data.a.state==COMMS_A_READY);
    submit(&a,"5+3",201);
    const packet_t original=send(&a,&b,201);
    comms_eval_job_t j=job(&b);
    no_tx(&a,400);
    p=send(&a,&b,401);
    CHECK(p.request_id==original.request_id && p.payload_length==original.payload_length);
    CHECK(memcmp(p.payload,original.payload,p.payload_length)==0);
    p=send(&b,&a,401);
    CHECK(p.message_type==PACKET_BUSY);
    CHECK(a.c.role_data.a.wait_since_ms==401);
    no_job(&b);
    /* BUSY near the deadline does not extend it. */
    p=control(PACKET_BUSY,1,1);
    inject(&a,&p,600);
    CHECK(a.c.role_data.a.wait_since_ms==401);
    eval_ok(&b,&j,8.0,600);
    f=take(&b,600); complete(&b,&f,600); /* lost result */
    p=send(&a,&b,601);
    CHECK(p.request_id==1u);
    no_job(&b);
    p=send(&b,&a,601);
    CHECK(p.message_type==PACKET_EXPR_RESULT);
    comms_outcome_t o=outcome(&a);
    CHECK(value(&o)==8.0);
    CHECK(b.h.counters.evaluations_ok==1u && b.h.counters.evaluations_failed==0u);
    CHECK(a.h.counters.retries_sent==3u); /* 1 HELLO, 2 request */
    CHECK(b.h.counters.retries_sent==2u); /* 1 ACK, 1 cached result */
    CHECK(a.h.counters.by_code[ERR_COMM_TIMEOUT]==3u);
    puts("PASS lost handshake ACK, BUSY, lost result, identical retry, cached replay");
}

static void test_conflict(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,11,0);
    packet_t p=request(11,1,"1+1"); inject(&b,&p,1);
    comms_eval_job_t j=job(&b);
    p=request(11,1,"2+2"); inject(&b,&p,1);
    comms_tx_frame_t f=take(&b,1); p=decode(&f); complete(&b,&f,1);
    CHECK(p.message_type==PACKET_PROTOCOL_ERROR && p.payload[0]==COMMS_PROTOCOL_CONFLICT);
    no_job(&b);
    eval_ok(&b,&j,2.0,2);
    f=take(&b,2); complete(&b,&f,2);
    p=request(11,1,"2+2"); inject(&b,&p,3);
    f=take(&b,3); p=decode(&f); complete(&b,&f,3);
    CHECK(p.message_type==PACKET_PROTOCOL_ERROR && p.payload[0]==COMMS_PROTOCOL_CONFLICT);
    p=request(11,2,"3"); inject(&b,&p,4); j=job(&b); eval_ok(&b,&j,3.0,4);
    f=take(&b,4); complete(&b,&f,4);
    p=request(11,1,"1+1"); inject(&b,&p,5);
    f=take(&b,5); p=decode(&f); complete(&b,&f,5);
    CHECK(p.message_type==PACKET_PROTOCOL_ERROR && p.payload[0]==COMMS_PROTOCOL_STALE_ID);
    p=request(11,0,"1"); inject(&b,&p,6);
    f=take(&b,6); p=decode(&f); complete(&b,&f,6);
    CHECK(p.payload[0]==COMMS_PROTOCOL_BAD_ID);
    p=request(12,3,"1"); inject(&b,&p,7);
    no_tx(&b,7); no_job(&b);
    CHECK(b.h.counters.evaluations_ok==2u);
    puts("PASS conflicting active/cached ID, older IDs, zero ID, wrong session");
}

static void test_restart(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,21,0);
    submit(&a,"2",1); (void)send(&a,&b,1);
    const comms_eval_job_t old=job(&b);
    packet_t p=control(PACKET_HELLO,21,0); inject(&b,&p,2);
    comms_tx_frame_t f=take(&b,2); complete(&b,&f,2);
    CHECK(b.c.role_data.b.worker_busy);
    p=control(PACKET_HELLO,22,0); inject(&b,&p,3);
    f=take(&b,3); p=decode(&f); complete(&b,&f,3);
    CHECK(p.message_type==PACKET_HELLO_ACK && p.session_id==22u);
    p=request(22,1,"8"); inject(&b,&p,4);
    f=take(&b,4); p=decode(&f); complete(&b,&f,4);
    CHECK(p.message_type==PACKET_BUSY && p.session_id==22u);
    no_job(&b);
    CHECK(comms_b_complete_eval(&b.c,old.session_id,old.request_id,PARSER_OK,2.0,0,5)==COMMS_STALE);
    CHECK(b.h.counters.evaluations_ok==1u); no_tx(&b,5);
    p=request(22,1,"8"); inject(&b,&p,6);
    comms_eval_job_t fresh=job(&b); CHECK(fresh.session_id==22u);
    CHECK(comms_b_complete_eval(&b.c,old.session_id,old.request_id,PARSER_OK,2.0,0,6)==COMMS_STALE);
    eval_ok(&b,&fresh,8.0,7);
    f=take(&b,7); p=decode(&f); complete(&b,&f,7);
    CHECK(p.session_id==22 && p.request_id==1 && p.message_type==PACKET_EXPR_RESULT);
    p=control(PACKET_HELLO,21,0); inject(&b,&p,8); no_tx(&b,8);
    CHECK(b.c.role_data.b.session_id==22u);
    /* Undispatched work may be cancelled safely. */
    p=request(22,2,"3"); inject(&b,&p,9);
    p=control(PACKET_HELLO,23,0); inject(&b,&p,9);
    f=take(&b,9); complete(&b,&f,9); no_job(&b);
    CHECK(b.c.role_data.b.state==COMMS_B_IDLE);
    puts("PASS repeated/new HELLO, old worker drain, stale completion, previous session, cancel undispatched");
}

static void test_frame(void)
{
    node_t b; init(&b,COMMS_BOARD_B,0);
    const packet_t h=control(PACKET_HELLO,101,0);
    comms_tx_frame_t f=wire(&h);
    /* All split positions for a valid frame. */
    for(size_t split=0;split<=f.length;++split) {
        init(&b,COMMS_BOARD_B,0);
        CHECK(comms_receive(&b.c,f.bytes,split,0)==COMMS_OK);
        CHECK(comms_receive(&b.c,f.bytes+split,f.length-split,1)==COMMS_OK);
        comms_tx_frame_t ack=take(&b,1);
        CHECK(decode(&ack).message_type==PACKET_HELLO_ACK); complete(&b,&ack,1);
        CHECK(b.h.counters.rx_frames==1u);
    }
    init(&b,COMMS_BOARD_B,0);
    uint8_t zeros[4]={0}; CHECK(comms_receive(&b.c,zeros,sizeof zeros,0)==COMMS_OK);
    CHECK(b.h.counters.diagnostics==0u && b.h.counters.rx_frames==0u);
    CHECK(comms_receive(&b.c,f.bytes,1,1)==COMMS_OK);
    CHECK(comms_tick(&b.c,50)==COMMS_OK && b.c.rx_state==COMMS_RX_COLLECT);
    CHECK(comms_tick(&b.c,51)==COMMS_OK && b.c.rx_state==COMMS_RX_DISCARD);
    no_tx(&b,51);
    CHECK(comms_receive(&b.c,f.bytes+1,f.length-1u,51)==COMMS_OK);
    CHECK(b.c.rx_state==COMMS_RX_IDLE);
    CHECK(b.h.counters.by_code[ERR_MALFORMED_PACKET]==1u);

    uint8_t oversized[PACKET_MAX_ENCODED_SIZE+3]; memset(oversized,1,sizeof oversized);
    oversized[sizeof oversized-1u]=0;
    CHECK(comms_receive(&b.c,oversized,sizeof oversized,52)==COMMS_OK);
    CHECK(b.h.counters.by_code[ERR_MALFORMED_PACKET]==2u);
    CHECK(b.h.counters.rx_frames==0u);
    /* Directed CRC corruption using the verified packet decoder as oracle. */
    bool found=false;
    comms_tx_frame_t corrupt=f;
    for(size_t i=1;i+1u<f.length && !found;++i) {
        corrupt=f; corrupt.bytes[i]^=0x80u;
        if(corrupt.bytes[i]==0u) continue;
        packet_t ignored;
        if(packet_decode(corrupt.bytes,corrupt.length-1u,&ignored)==PACKET_ERR_CRC) found=true;
    }
    CHECK(found);
    CHECK(comms_receive(&b.c,corrupt.bytes,corrupt.length,53)==COMMS_OK);
    CHECK(b.h.counters.by_code[error_from_packet_status(PACKET_ERR_CRC)]==1u);
    CHECK(b.h.counters.rx_frames==0u); no_tx(&b,53);

    uint8_t concat[2*COMMS_BUFFER_SIZE];
    memcpy(concat,f.bytes,f.length); memcpy(concat+f.length,f.bytes,f.length);
    CHECK(comms_receive(&b.c,concat,f.length*2u,54)==COMMS_OK);
    CHECK(b.h.counters.rx_frames==2u);
    comms_tx_frame_t ack=take(&b,54); complete(&b,&ack,54); no_tx(&b,54);

    uint8_t max[128]; memset(max,'8',sizeof max);
    packet_t q=make(PACKET_EXPR_REQUEST,101,1,max,sizeof max);
    f=wire(&q); CHECK(f.length==PACKET_MAX_WIRE_SIZE);
    for(size_t i=0;i<f.length;++i)
        CHECK(comms_receive(&b.c,f.bytes+i,1,55)==COMMS_OK);
    comms_eval_job_t j=job(&b); CHECK(j.length==128u);
    puts("PASS fragment splits, empty delimiters, frame timeout, oversize, CRC, concatenation, 141-byte wire");
}

static void test_deadlines(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,31,0);
    submit(&a,"1",1);
    comms_tx_frame_t f=take(&a,100);
    CHECK(a.c.role_data.a.state==COMMS_A_REQUEST_TX);
    no_tx(&a,100);
    complete(&a,&f,150); /* wait starts at completion, not submission */
    CHECK(a.c.role_data.a.wait_since_ms==150u);
    no_tx(&a,349);
    for(unsigned int i=0;i<3u;++i) {
        uint64_t t=350u+(uint64_t)i*200u;
        packet_t busy=control(PACKET_BUSY,31,1); inject(&a,&busy,t-1u);
        f=take(&a,t);
        packet_t p=decode(&f); CHECK(p.session_id==31u && p.request_id==1u);
        CHECK(p.payload_length==1u && p.payload[0]=='1');
        complete(&a,&f,t);
    }
    no_tx(&a,950);
    CHECK(a.c.role_data.a.state==COMMS_A_RECOVERY);
    comms_outcome_t o=outcome(&a); CHECK(o.kind==COMMS_RETRY_EXHAUSTED);
    CHECK(a.h.counters.retries_sent==3u && a.h.counters.by_code[ERR_COMM_TIMEOUT]==4u);
    CHECK(a.h.counters.by_code[ERR_RETRY_EXHAUSTED]==1u);
    packet_t p=result8(31,1); inject(&a,&p,951);
    CHECK(comms_a_take_outcome(&a.c,&o)==COMMS_NO_DATA);
    CHECK(comms_a_start_session(&a.c,32,1949)==COMMS_ERR_STATE);
    CHECK(comms_tick(&a.c,1950)==COMMS_OK);
    CHECK(a.c.role_data.a.state==COMMS_A_DISCONNECTED);
    CHECK(comms_a_start_session(&a.c,31,1950)==COMMS_ERR_ARGUMENT);
    CHECK(comms_a_start_session(&a.c,32,1950)==COMMS_OK);
    /* Lost all four HELLO frames also recover without fake application outcome. */
    for(unsigned int i=0;i<4u;++i) {
        uint64_t t=1950u+(uint64_t)i*200u;
        f=take(&a,t); p=decode(&f); CHECK(p.message_type==PACKET_HELLO);
        complete(&a,&f,t);
    }
    CHECK(comms_tick(&a.c,2750)==COMMS_OK && a.c.role_data.a.state==COMMS_A_RECOVERY);
    CHECK(comms_a_take_outcome(&a.c,&o)==COMMS_NO_DATA);

    /* Transport watchdog and token mismatch; no fictitious TX count. */
    init(&a,COMMS_BOARD_A,0); handshake(&a,&b,41,3000);
    submit(&a,"1",3001);
    f=take(&a,3001);
    CHECK(comms_tx_complete(&a.c,f.token+1u,true,3001)==COMMS_STALE);
    CHECK(comms_tick(&a.c,3201)==COMMS_OK && a.c.role_data.a.state==COMMS_A_RECOVERY);
    CHECK(comms_tx_complete(&a.c,f.token,true,3201)==COMMS_STALE);
    o=outcome(&a); CHECK(o.kind==COMMS_TRANSPORT_FAILURE);
    CHECK(a.h.counters.tx_frames==1u && a.h.counters.by_code[ERR_UART_FAILURE]==1u);
    puts("PASS exact deadlines, three retries, exhaustion, recovery, handshake exhaustion, TX watchdog");
}

static void test_late_and_rollover(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,51,0);
    submit(&a,"8",1);
    comms_tx_frame_t f=take(&a,1); complete(&a,&f,1);
    packet_t p=result8(52,1); inject(&a,&p,2);
    p=result8(51,2); inject(&a,&p,2);
    comms_outcome_t o; CHECK(comms_a_take_outcome(&a.c,&o)==COMMS_NO_DATA);
    /* At the deadline a retry becomes queued but has not been claimed.
     * Accept a late matched terminal result and cancel that unsent retry. */
    p=result8(51,1); inject(&a,&p,201);
    no_tx(&a,201); o=outcome(&a); CHECK(value(&o)==8.0);
    CHECK(a.h.counters.retries_sent==0u);
    submit(&a,"8",202); f=take(&a,202);
    p=result8(51,2); inject(&a,&p,202); /* response before TX notification */
    o=outcome(&a); CHECK(value(&o)==8.0);
    CHECK(comms_a_submit(&a.c,(const uint8_t*)"8",1,202)==COMMS_ERR_STATE);
    complete(&a,&f,203);
    CHECK(a.c.role_data.a.state==COMMS_A_READY);
    /* Seed request ID at its final value: no wrap/reuse. */
    a.c.role_data.a.next_id=UINT16_MAX;
    submit(&a,"8",204); f=take(&a,204); complete(&a,&f,204);
    CHECK(decode(&f).request_id==UINT16_MAX);
    p=result8(51,UINT16_MAX); inject(&a,&p,205); o=outcome(&a); CHECK(value(&o)==8.0);
    CHECK(a.c.role_data.a.state==COMMS_A_RECOVERY);
    CHECK(comms_tick(&a.c,1205)==COMMS_OK);
    handshake(&a,&b,53,1205);
    submit(&a,"8",1206); f=take(&a,1206); CHECK(decode(&f).request_id==1u);
    complete(&a,&f,1206);
    p=make(PACKET_PROTOCOL_ERROR,53,1,(const uint8_t[]){COMMS_PROTOCOL_CONFLICT},1);
    inject(&a,&p,1207); o=outcome(&a); CHECK(o.kind==COMMS_PROTOCOL_ERROR);
    puts("PASS stale/mismatched response, late cancellation, early completion, ID rollover, terminal protocol error");
}

static void test_backpressure(void)
{
    node_t b; init(&b,COMMS_BOARD_B,0);
    packet_t p=control(PACKET_HELLO,61,0); inject(&b,&p,0);
    comms_tx_frame_t ack=take(&b,0); complete(&b,&ack,0);
    p=request(61,1,"8"); inject(&b,&p,1);
    const comms_eval_job_t j=job(&b);
    inject(&b,&p,2);
    comms_tx_frame_t f=take(&b,2); CHECK(decode(&f).message_type==PACKET_BUSY);
    eval_ok(&b,&j,8.0,3);
    no_tx(&b,3); /* BUSY still physically in flight, final retained */
    complete(&b,&f,4);
    f=take(&b,4); CHECK(decode(&f).message_type==PACKET_EXPR_RESULT);
    CHECK(comms_tx_complete(&b.c,f.token,false,4)==COMMS_OK);
    CHECK(b.c.role_data.b.state==COMMS_B_RECOVERY);
    CHECK(b.c.role_data.b.cache_valid);
    CHECK(comms_tick(&b.c,1004)==COMMS_OK);
    inject(&b,&p,1004);
    f=take(&b,1004); CHECK(decode(&f).message_type==PACKET_EXPR_RESULT);
    complete(&b,&f,1004); no_job(&b);
    CHECK(b.h.counters.evaluations_ok==1u);
    CHECK(b.h.counters.by_code[ERR_UART_FAILURE]==1u);
    puts("PASS in-flight BUSY backpressure, deferred final, failed TX, cache replay after B recovery");
}

static void test_dispatch_delivery(void)
{
    node_t b; init(&b,COMMS_BOARD_B,0);
    packet_t p=control(PACKET_HELLO,63,0); inject(&b,&p,0);
    comms_tx_frame_t f=take(&b,0); complete(&b,&f,0);
    p=request(63,1,"8"); inject(&b,&p,1);
    comms_eval_job_t j=job(&b);
    CHECK(comms_b_return_job(&b.c,63,2,1)==COMMS_STALE);
    no_job(&b);
    CHECK(comms_b_return_job(&b.c,j.session_id,j.request_id,1)==COMMS_OK);
    CHECK(b.h.counters.evaluations_failed==0u && b.h.counters.evaluations_ok==0u);
    j=job(&b); eval_ok(&b,&j,8.0,2);
    f=take(&b,2);
    p=request(63,2,"8"); inject(&b,&p,2); no_job(&b);
    complete(&b,&f,3); inject(&b,&p,3); j=job(&b);
    CHECK(j.request_id==2u);
    /* New session, old dispatch demonstrably never delivered. */
    p=control(PACKET_HELLO,64,0); inject(&b,&p,4);
    CHECK(comms_b_return_job(&b.c,j.session_id,j.request_id,4)==COMMS_STALE);
    f=take(&b,4); complete(&b,&f,4);
    p=request(64,1,"8"); inject(&b,&p,5); j=job(&b);
    CHECK(j.session_id==64u && b.h.counters.evaluations_ok==1u);
    puts("PASS failed job handoff rollback, no new job during final TX, old undelivered dispatch cancellation");
}

static void test_transport_fault(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    handshake(&a,&b,65,0);
    submit(&a,"8",1);
    comms_tx_frame_t f=take(&a,1); complete(&a,&f,1);
    packet_t p=result8(65,1); f=wire(&p);
    CHECK(comms_receive(&a.c,f.bytes,3,2)==COMMS_OK);
    CHECK(comms_transport_fault(&a.c,3)==COMMS_OK);
    CHECK(a.c.rx_state==COMMS_RX_DISCARD && a.c.role_data.a.state==COMMS_A_RECOVERY);
    CHECK(a.h.counters.by_code[ERR_UART_FAILURE]==1u);
    CHECK(a.h.counters.rx_frames==1u);
    comms_outcome_t o=outcome(&a);
    CHECK(o.kind==COMMS_TRANSPORT_FAILURE);
    CHECK(comms_receive(&a.c,f.bytes+3,f.length-3u,4)==COMMS_OK);
    CHECK(a.c.rx_state==COMMS_RX_IDLE && a.h.counters.rx_frames==1u);
    CHECK(comms_tick(&a.c,1003)==COMMS_OK);
    handshake(&a,&b,66,1003);
    CHECK(a.c.role_data.a.state==COMMS_A_READY);
    puts("PASS explicit UART transport fault, partial frame discard, terminal failure, fresh session");
}

static void test_invalid_and_endurance(void)
{
    node_t a,b; init(&a,COMMS_BOARD_A,0); init(&b,COMMS_BOARD_B,0);
    CHECK(comms_init(NULL,COMMS_BOARD_A,health_sink,&a.h,0)==COMMS_ERR_NULL);
    CHECK(comms_init(&a.c,(comms_role_t)999,health_sink,&a.h,0)==COMMS_ERR_ARGUMENT);
    CHECK(comms_a_start_session(&a.c,0,0)==COMMS_ERR_ARGUMENT);
    CHECK(comms_receive(&a.c,NULL,1,0)==COMMS_ERR_NULL);
    CHECK(comms_receive(&a.c,NULL,0,0)==COMMS_OK);
    CHECK(comms_a_start_session(&b.c,1,0)==COMMS_ERR_ARGUMENT);
    CHECK(comms_b_complete_eval(&a.c,1,1,PARSER_OK,1.0,0,0)==COMMS_ERR_STATE);
    handshake(&a,&b,71,1);
    unsigned char before[sizeof a.c];
    memcpy(before,&a.c,sizeof a.c);
    CHECK(comms_tick(&a.c,0)==COMMS_ERR_TIME);
    CHECK(memcmp(before,&a.c,sizeof a.c)==0);
    for(unsigned int i=0;i<2000u;++i) {
        const uint64_t t=2u+(uint64_t)i;
        submit(&a,"8",t);
        packet_t p=send(&a,&b,t);
        CHECK(p.request_id==(uint16_t)(i+1u));
        const comms_eval_job_t j=job(&b);
        if(i%5u==0u) {
            CHECK(comms_b_complete_eval(&b.c,j.session_id,j.request_id,PARSER_ERR_DIV_ZERO,
                                        0.0,0u,t)==COMMS_OK);
            p=send(&b,&a,t); CHECK(p.payload[0]==EXPR_ERR_DIVISION_BY_ZERO);
            comms_outcome_t o=outcome(&a); CHECK(o.kind==COMMS_EXPRESSION_ERROR);
        } else {
            eval_ok(&b,&j,(double)i,t);
            (void)send(&b,&a,t); comms_outcome_t o=outcome(&a);
            CHECK(value(&o)==(double)i);
        }
    }
    CHECK(b.h.counters.evaluations_ok==1600u && b.h.counters.evaluations_failed==400u);
    CHECK(a.h.counters.tx_frames==2001u && b.h.counters.tx_frames==2001u);
    CHECK(a.h.counters.rx_frames==2001u && b.h.counters.rx_frames==2001u);
    CHECK(a.h.counters.retries_sent==0u && b.h.counters.retries_sent==0u);

    init(&a,COMMS_BOARD_A,UINT64_MAX-250u);
    CHECK(comms_a_start_session(&a.c,1,UINT64_MAX-250u)==COMMS_OK);
    comms_tx_frame_t f=take(&a,UINT64_MAX-249u);
    complete(&a,&f,UINT64_MAX-249u);
    CHECK(comms_tick(&a.c,UINT64_MAX-50u)==COMMS_OK);
    CHECK(a.c.role_data.a.state==COMMS_A_WAIT_HELLO_ACK);
    CHECK(comms_tick(&a.c,UINT64_MAX-49u)==COMMS_OK);
    CHECK(a.c.role_data.a.state==COMMS_A_HANDSHAKE_TX);
    init(&a,COMMS_BOARD_A,0);
    a.c.token_counter=UINT64_MAX;
    CHECK(comms_a_start_session(&a.c,1,0)==COMMS_ERR_CAPACITY);
    CHECK(!a.c.tx.pending && a.c.role_data.a.state==COMMS_A_DISCONNECTED);
    puts("PASS argument/time bounds, 2000 mixed round trips, uint64 time and token saturation");
}

int main(void)
{
    puts("=== Communications independent verification ===");
    test_normal();
    test_retry_duplicate();
    test_conflict();
    test_restart();
    test_frame();
    test_deadlines();
    test_late_and_rollover();
    test_backpressure();
    test_dispatch_delivery();
    test_transport_fault();
    test_invalid_and_endurance();
    printf("Context: %zu B; TX copy: %zu B; eval job: %zu B; outcome: %zu B\n",
           sizeof(comms_context_t),sizeof(comms_tx_frame_t),
           sizeof(comms_eval_job_t),sizeof(comms_outcome_t));
    printf("ALL COMMUNICATIONS TESTS PASSED (%lu checks)\n",checks);
    return EXIT_SUCCESS;
}
