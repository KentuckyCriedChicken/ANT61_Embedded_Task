#include "expression_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static unsigned count;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d case %u: %s\n",__LINE__,count,#x); exit(1); } } while(0)
static void good(const char *s,size_t n,double expected) {
 double r=12345; parser_error_t e={PARSER_ERR_INTERNAL,0}; ++count;
 CHECK(evaluate_expression(s,n,&r,&e)==PARSER_OK);
 CHECK(e.status==PARSER_OK && e.position==PARSER_NO_POSITION);
 CHECK(isfinite(r) && fabs(r-expected)<=1e-12+1e-12*fabs(expected));
}
static void bad(const char *s,size_t n,parser_status_t expected,size_t pos) {
 double r=12345; parser_error_t e={PARSER_OK,0}; ++count;
 parser_status_t st=evaluate_expression(s,n,&r,&e);
 CHECK(st!=PARSER_OK && (expected==PARSER_OK || st==expected));
 CHECK(e.status==st && r==12345);
 CHECK(e.position==PARSER_NO_POSITION || e.position<=n);
 if(pos!=PARSER_NO_POSITION) CHECK(e.position==pos);
}
int main(int argc,char **argv) {
 if(argc==2) { double r=0; parser_error_t e; parser_status_t s=evaluate_expression(argv[1],strlen(argv[1]),&r,&e); if(s!=PARSER_OK) {fprintf(stderr,"status=%d position=%zu\n",(int)s,e.position);return 1;} printf("%.17g\n",r);return 0; }
 const struct {const char *s;double r;} valid[]={
 {"0",0},{"1",1},{"42",42},{"2+3",5},{"2-3",-1},{"2*3",6},{"6/3",2},{"1/4",.25},{"0*5",0},{"7-7",0},
 {"2+3*4",14},{"(2+3)*4",20},{"8-3-2",3},{"12/3/2",2},{"2*3+4",10},{"2+8/4",4},{"8/4*2",4},{"8-(3-2)",7},{"12/(3/2)",8},{"2*(3+4*5)",46},
 {"-2",-2},{"+2",2},{"--2",2},{"+-2",-2},{"2*-3",-6},{"2--3",5},{"-(2+3)",-5},{"-2*-3",6},
 {"sqrt(0)",0},{"sqrt(1)",1},{"sqrt(4)",2},{"sqrt(2)",1.4142135623730951},{"sqrt(sqrt(81))",3},{"-sqrt(2+4.25*8)",-6},{"sqrt(9)+sqrt(16)",7},{"sqrt(4)*3",6},{"sqrt((2+7))",3},{"sqrt(-0)",0},
 {".5",.5},{"5.",5},{"0.25",.25},{"0002",2},{"1.25+2.75",4},{" 2 + 3 ",5},{"\t2\n*\r3",6},{"sqrt ( 9 )",3},{".5*.5",.25},{"1.0/2.0",.5}};
 for(size_t i=0;i<sizeof valid/sizeof valid[0];++i) good(valid[i].s,strlen(valid[i].s),valid[i].r);
 const char *invalid[]={"sqrt()","()","2(3+4)","(2+3","2+3)","1+","*2","1 2","1..2","2^3","1e3","sin(1)"};
 for(size_t i=0;i<sizeof invalid/sizeof invalid[0];++i) bad(invalid[i],strlen(invalid[i]),PARSER_OK,PARSER_NO_POSITION);
 const char *zero[]={"1/0","1/-0","0/0","2/(3-3)"};
 for(size_t i=0;i<4;++i) bad(zero[i],strlen(zero[i]),PARSER_ERR_DIV_ZERO,1);
 const char *domain[]={"sqrt(-1)","sqrt(2-3)","sqrt(-.5)","sqrt(-sqrt(4))"};
 for(size_t i=0;i<4;++i) bad(domain[i],strlen(domain[i]),PARSER_ERR_DOMAIN,0);
 char buf[129]; memset(buf,' ',sizeof buf); buf[127]='2';
 good(buf,128,2); bad(buf,129,PARSER_ERR_LENGTH,PARSER_NO_POSITION); bad(buf,0,PARSER_ERR_LENGTH,PARSER_NO_POSITION); bad(NULL,1,PARSER_ERR_NULL_ARGUMENT,PARSER_NO_POSITION);
 const char raw[]={'2','+','3'}; good(raw,sizeof raw,5);
 const char nul[]={'2','\0','3'}; bad(nul,sizeof nul,PARSER_OK,PARSER_NO_POSITION);
 const char nonascii[]={'2',(char)0xff}; bad(nonascii,sizeof nonascii,PARSER_OK,PARSER_NO_POSITION);
 memset(buf,'-',127);buf[127]='1';good(buf,128,-1);
 memset(buf,' ',128);bad(buf,128,PARSER_OK,PARSER_NO_POSITION);
 ++count; CHECK(evaluate_expression("1",1,NULL,NULL)==PARSER_ERR_NULL_ARGUMENT);
 double r=0; ++count; CHECK(evaluate_expression("2",1,&r,NULL)==PARSER_OK && r==2);
 ++count; CHECK(evaluate_expression("1/0",3,&r,NULL)==PARSER_ERR_DIV_ZERO && r==2);
 CHECK(count==80); printf("%u directed integration tests passed\n",count);
 for(unsigned i=0;i<1000;++i){good("2+3",3,5);bad("1/0",3,PARSER_ERR_DIV_ZERO,1);good("sqrt(9)",7,3);}
 puts("1000 recovery cycles passed"); return 0;
}
