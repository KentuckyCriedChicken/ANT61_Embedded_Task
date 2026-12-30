#include "parser_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>
#define N(v,p) { .type=TOKEN_NUMBER,.value=(v),.position=(p) }
#define T(t,p) { .type=(t),.value=0,.position=(p) }
#define LEN(a) (sizeof(a)/sizeof((a)[0]))
static unsigned passed;
static const char *name;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL %s line %d: %s\n",name,__LINE__,#x); exit(1); } } while(0)
static double stack[130];
static void run(const char *label,const token_t *t,size_t n,size_t cap,parser_status_t expected,size_t pos,double value){
 name=label; double result=123456.25; parser_error_t e;
 for(size_t i=0;i<LEN(stack);++i) stack[i]=98765.25;
 parser_status_t s=parser_evaluate_postfix(t,n,stack+1,cap,&result,&e);
 CHECK(s==expected); CHECK(e.status==expected); CHECK(e.position==pos);
 CHECK(stack[0]==98765.25); CHECK(stack[cap+1]==98765.25);
 if(s==PARSER_OK){ CHECK(isfinite(result)); CHECK(fabs(result-value)<=1e-12+1e-12*fabs(value)); }
 else CHECK(result==123456.25);
 ++passed; printf("PASS %s\n",name);
}
#define OK(label,v,...) do { const token_t a[]={__VA_ARGS__}; run(label,a,LEN(a),128,PARSER_OK,PARSER_NO_POSITION,v); } while(0)
#define BAD(label,s,p,...) do { const token_t a[]={__VA_ARGS__}; run(label,a,LEN(a),128,s,p,0); } while(0)
static void directed(void){
 OK("integer",42,N(42,0)); OK("decimal",.25,N(.25,0));
 OK("add",5,N(2,0),N(3,2),T(TOKEN_ADD,1));
 OK("subtract",-5,N(3,0),N(8,2),T(TOKEN_SUBTRACT,1));
 OK("multiply",12,N(3,0),N(4,2),T(TOKEN_MULTIPLY,1));
 OK("divide",.25,N(2,0),N(8,2),T(TOKEN_DIVIDE,1));
 OK("left subtraction",3,N(8,0),N(3,2),T(TOKEN_SUBTRACT,1),N(2,4),T(TOKEN_SUBTRACT,3));
 OK("left division",2,N(12,0),N(3,3),T(TOKEN_DIVIDE,2),N(2,5),T(TOKEN_DIVIDE,4));
 OK("positive",5,N(5,1),T(TOKEN_UNARY_PLUS,0));
 OK("negative",-5,N(5,1),T(TOKEN_UNARY_MINUS,0));
 OK("double negative",5,N(5,2),T(TOKEN_UNARY_MINUS,1),T(TOKEN_UNARY_MINUS,0));
 OK("mixed unary",-5,N(5,2),T(TOKEN_UNARY_PLUS,1),T(TOKEN_UNARY_MINUS,0));
 OK("zero unary",0,N(0,1),T(TOKEN_UNARY_MINUS,0));
 OK("negative operand",-6,N(2,0),N(3,3),T(TOKEN_UNARY_MINUS,2),T(TOKEN_MULTIPLY,1));
 OK("sqrt",3,N(9,5),T(TOKEN_SQRT,0));
 OK("sqrt zero",0,N(0,5),T(TOKEN_SQRT,0));
 OK("sqrt fraction",.5,N(.25,5),T(TOKEN_SQRT,0));
 OK("nested sqrt",3,N(81,10),T(TOKEN_SQRT,5),T(TOKEN_SQRT,0));
 OK("ANT61",-6,N(2,6),N(4.25,8),N(8,13),T(TOKEN_MULTIPLY,12),T(TOKEN_ADD,7),T(TOKEN_SQRT,1),T(TOKEN_UNARY_MINUS,0));
 OK("sqrt irrational",1.4142135623730951,N(2,5),T(TOKEN_SQRT,0));
 BAD("divide zero",PARSER_ERR_DIV_ZERO,1,N(1,0),N(0,2),T(TOKEN_DIVIDE,1));
 BAD("divide negative zero",PARSER_ERR_DIV_ZERO,1,N(1,0),N(-0.0,2),T(TOKEN_DIVIDE,1));
 BAD("zero over zero",PARSER_ERR_DIV_ZERO,1,N(0,0),N(0,2),T(TOKEN_DIVIDE,1));
 BAD("computed zero",PARSER_ERR_DIV_ZERO,1,N(1,0),N(2,3),N(2,5),T(TOKEN_SUBTRACT,4),T(TOKEN_DIVIDE,1));
 BAD("negative sqrt",PARSER_ERR_DOMAIN,0,N(-4,5),T(TOKEN_SQRT,0));
 BAD("computed negative sqrt",PARSER_ERR_DOMAIN,0,N(2,5),N(3,7),T(TOKEN_SUBTRACT,6),T(TOKEN_SQRT,0));
 OK("sqrt negative zero",0,N(-0.0,5),T(TOKEN_SQRT,0));
 OK("tiny nonzero divisor",1,N(1e-200,0),N(1e-200,2),T(TOKEN_DIVIDE,1));
 BAD("positive infinity",PARSER_ERR_OVERFLOW,0,N(INFINITY,0));
 BAD("negative infinity",PARSER_ERR_OVERFLOW,0,N(-INFINITY,0));
 BAD("NaN",PARSER_ERR_OVERFLOW,0,N(NAN,0));
 BAD("add overflow",PARSER_ERR_OVERFLOW,1,N(DBL_MAX,0),N(DBL_MAX,2),T(TOKEN_ADD,1));
 BAD("subtract overflow",PARSER_ERR_OVERFLOW,1,N(-DBL_MAX,0),N(DBL_MAX,2),T(TOKEN_SUBTRACT,1));
 BAD("multiply overflow",PARSER_ERR_OVERFLOW,1,N(DBL_MAX,0),N(2,2),T(TOKEN_MULTIPLY,1));
 BAD("divide overflow",PARSER_ERR_OVERFLOW,1,N(DBL_MAX,0),N(.5,2),T(TOKEN_DIVIDE,1));
 OK("finite maximum",DBL_MAX,N(DBL_MAX,0));
 BAD("binary empty",PARSER_ERR_SYNTAX,0,T(TOKEN_ADD,0));
 BAD("binary one",PARSER_ERR_SYNTAX,1,N(1,0),T(TOKEN_MULTIPLY,1));
 BAD("unary empty",PARSER_ERR_SYNTAX,0,T(TOKEN_UNARY_MINUS,0));
 BAD("sqrt empty",PARSER_ERR_SYNTAX,0,T(TOKEN_SQRT,0));
 BAD("extra operands",PARSER_ERR_SYNTAX,PARSER_NO_POSITION,N(1,0),N(2,1));
 BAD("left parenthesis",PARSER_ERR_UNSUPPORTED,0,T(TOKEN_LEFT_PAREN,0));
 BAD("right parenthesis",PARSER_ERR_UNSUPPORTED,0,T(TOKEN_RIGHT_PAREN,0));
 BAD("unknown token",PARSER_ERR_UNSUPPORTED,0,T((token_type_t)99,0));
 const token_t one[]={N(1,0)}, two[]={N(1,0),N(2,2),T(TOKEN_ADD,1)};
 run("empty",one,0,128,PARSER_ERR_SYNTAX,PARSER_NO_POSITION,0);
 run("too many tokens",one,129,128,PARSER_ERR_CAPACITY,PARSER_NO_POSITION,0);
 run("zero capacity",one,1,0,PARSER_ERR_CAPACITY,0,0);
 run("exact single",one,1,1,PARSER_OK,PARSER_NO_POSITION,1);
 run("exact two",two,3,2,PARSER_OK,PARSER_NO_POSITION,3);
 run("one short",two,3,1,PARSER_ERR_CAPACITY,2,0);
 token_t max[128]; max[0]=(token_t)N(1,127); for(size_t i=1;i<128;++i) max[i]=(token_t)T(TOKEN_UNARY_PLUS,(uint16_t)(127-i));
 run("128 tokens",max,128,1,PARSER_OK,PARSER_NO_POSITION,1);
 for(size_t i=0;i<128;++i) max[i]=(token_t)N(1,(uint16_t)i);
 run("128 stack entries",max,128,128,PARSER_ERR_SYNTAX,PARSER_NO_POSITION,0);
 run("127 stack entries",max,128,127,PARSER_ERR_CAPACITY,127,0);
 double r=123456.25; parser_error_t e;
 name="null input"; CHECK(parser_evaluate_postfix(NULL,1,stack,128,&r,&e)==PARSER_ERR_NULL_ARGUMENT); CHECK(r==123456.25); ++passed;
 name="null stack"; CHECK(parser_evaluate_postfix(one,1,NULL,128,&r,&e)==PARSER_ERR_NULL_ARGUMENT); CHECK(r==123456.25); ++passed;
 name="null result"; CHECK(parser_evaluate_postfix(one,1,stack,128,NULL,&e)==PARSER_ERR_NULL_ARGUMENT); ++passed;
 name="optional error"; CHECK(parser_evaluate_postfix(one,1,stack,128,&r,NULL)==PARSER_OK); CHECK(r==1); ++passed;
 name="optional error failure"; r=123456.25; CHECK(parser_evaluate_postfix(one,0,stack,128,&r,NULL)==PARSER_ERR_SYNTAX); CHECK(r==123456.25); ++passed;
 name="recovery reused workspace"; for(unsigned i=0;i<1000;++i){ CHECK(parser_evaluate_postfix(two,3,stack,128,&r,&e)==PARSER_OK); CHECK(r==3); CHECK(parser_evaluate_postfix(two,2,stack,128,&r,&e)==PARSER_ERR_SYNTAX); CHECK(r==3); CHECK(parser_evaluate_postfix(one,1,stack,128,&r,&e)==PARSER_OK); CHECK(r==1); } ++passed;
 name="negative zero sign"; const token_t z[]={N(0,1),T(TOKEN_UNARY_MINUS,0)}; CHECK(parser_evaluate_postfix(z,2,stack,128,&r,&e)==PARSER_OK); CHECK(signbit(r)); ++passed;
 printf("%u directed tests passed\n",passed);
}
int main(int argc,char **argv){
 if(argc==1){directed();return 0;}
 if(strcmp(argv[1],"--postfix")!=0 || argc<3 || argc>130) return 2;
 token_t t[128]; size_t n=0;
 for(int i=2;i<argc;++i){ const char *a=argv[i]; token_type_t type=TOKEN_NUMBER; double v=0; char *end=NULL;
 if(!strcmp(a,"+"))type=TOKEN_ADD; else if(!strcmp(a,"-"))type=TOKEN_SUBTRACT; else if(!strcmp(a,"*"))type=TOKEN_MULTIPLY; else if(!strcmp(a,"/"))type=TOKEN_DIVIDE; else if(!strcmp(a,"NEG"))type=TOKEN_UNARY_MINUS; else if(!strcmp(a,"POS"))type=TOKEN_UNARY_PLUS; else if(!strcmp(a,"SQRT"))type=TOKEN_SQRT; else {v=strtod(a,&end); if(end==a || *end) return 2;}
 t[n]=(token_t){.type=type,.value=v,.position=(uint16_t)n}; ++n; }
 double r=0; parser_error_t e; if(parser_evaluate_postfix(t,n,stack,128,&r,&e)!=PARSER_OK)return 1; printf("%.17g\n",r); return 0;
}
