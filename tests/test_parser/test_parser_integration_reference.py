import math
import random
import subprocess
import sys
rng = random.Random(6126)
def expression(depth):
    if depth == 0 or rng.random() < .25:
        v = rng.randint(0, 400) / 4
        return str(v), v
    a, x = expression(depth-1)
    op = rng.choice(['+', '-', '*', '/', 'sqrt', 'neg'])
    if op == 'sqrt':
        return f'sqrt(({a})*({a}))', math.sqrt(x*x)
    if op == 'neg':
        return f'-({a})', -x
    b, y = expression(depth-1)
    if op == '/' and y == 0:
        b, y = '1', 1
    z = {'+': lambda: x+y, '-': lambda: x-y, '*': lambda: x*y, '/': lambda: x/y}[op]()
    return f'({a}{op}{b})', z
for i in range(300):
    while True:
        s, expected = expression(4)
        if len(s) <= 128 and math.isfinite(expected):
            break
    p = subprocess.run([sys.argv[1], s], capture_output=True, text=True, timeout=10)
    if p.returncode or p.stderr:
        raise RuntimeError((i, s, p.returncode, p.stderr))
    actual = float(p.stdout.strip())
    if not math.isfinite(actual) or abs(actual-expected)>1e-12+1e-12*abs(expected):
        raise AssertionError((i,s,actual,expected))
print('300 numerical reference comparisons passed')
