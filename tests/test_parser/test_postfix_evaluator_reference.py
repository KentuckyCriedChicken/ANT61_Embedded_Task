import math, random, subprocess, sys
rng = random.Random(0xA612)
def tree(depth):
    if not depth or rng.random()<.25:
        v=rng.randint(0,1000)/8
        return [str(v)],v
    a,x=tree(depth-1)
    op=rng.choice(['+','-','*','/','NEG','POS','SQRT'])
    if op=='NEG': return a+[op],-x
    if op=='POS': return a+[op],+x
    if op=='SQRT':
        if x<0: a=a+['NEG']; x=-x
        return a+[op],math.sqrt(x)
    b,y=tree(depth-1)
    if op=='/' and y==0: b=['1']; y=1
    v={'+':lambda:x+y,'-':lambda:x-y,'*':lambda:x*y,'/':lambda:x/y}[op]()
    return a+b+[op],v
max_abs=max_rel=0.0
for i in range(300):
    tokens,expected=tree(5)
    assert len(tokens)<=128 and math.isfinite(expected)
    actual=float(subprocess.check_output([sys.argv[1],'--postfix',*tokens],text=True))
    err=abs(actual-expected)
    if not math.isfinite(actual) or err>1e-12+1e-12*abs(expected):
        raise AssertionError((i,tokens,expected,actual))
    max_abs=max(max_abs,err)
    if expected: max_rel=max(max_rel,err/abs(expected))
print(f'300/300 numerical comparisons passed; max abs={max_abs:.17g}; max rel={max_rel:.17g}')
