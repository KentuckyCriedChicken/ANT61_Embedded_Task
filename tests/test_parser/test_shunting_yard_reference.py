"""Independent reference: Python AST postorder, not another Shunting Yard.
No evaluation or eval() is performed. Compares types, source positions and
numeric token payloads using the real C tokenizer and converter."""
import ast
import io
import random
import subprocess
import sys
import tokenize
from pathlib import Path

NUMBER, ADD, SUB, MUL, DIV, POS, NEG, SQRT = range(8)
BIN = {ast.Add: (ADD, "+"), ast.Sub: (SUB, "-"),
       ast.Mult: (MUL, "*"), ast.Div: (DIV, "/")}
UNARY = {ast.UAdd: POS, ast.USub: NEG}
SEED = 0xA61
COUNT = 300


def reference(expression):
    root = ast.parse(expression, mode="eval").body
    lex = list(tokenize.generate_tokens(io.StringIO(expression).readline))

    def walk(node):
        if isinstance(node, ast.Constant) and type(node.value) in (int, float):
            return [(NUMBER, node.col_offset, float(node.value))]
        if isinstance(node, ast.UnaryOp):
            return walk(node.operand) + [(UNARY[type(node.op)], node.col_offset, 0.0)]
        if isinstance(node, ast.BinOp):
            kind, symbol = BIN[type(node.op)]
            # The binary operator is between the left and right AST spans.
            # Parentheses/whitespace in this interval do not count.
            positions = [
                t.start[1] for t in lex
                if t.type == tokenize.OP and t.string == symbol
                and node.left.end_col_offset <= t.start[1] < node.right.col_offset
            ]
            if len(positions) != 1:
                raise AssertionError((expression, ast.dump(node), positions))
            return walk(node.left) + walk(node.right) + [(kind, positions[0], 0.0)]
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
                and node.func.id == "sqrt" and len(node.args) == 1
                and not node.keywords):
            return walk(node.args[0]) + [(SQRT, node.func.col_offset, 0.0)]
        raise AssertionError(f"Unsupported reference AST: {ast.dump(node)}")

    return walk(root)


def corpus():
    rng = random.Random(SEED)
    # Exact representable decimals avoid conflating conversion and parsing.
    numbers = ("0", "1", "2", "3", "9", "42", ".5", "4.25", "7.5", "8.")
    def expression(depth):
        if depth <= 0 or rng.random() < 0.22:
            return rng.choice(numbers)
        kind = rng.randrange(4)
        if kind == 0:
            return rng.choice(("+", "-", "--", "+-", "-+-")) + expression(depth-1)
        if kind == 1:
            return "sqrt(" + expression(depth-1) + ")"
        if kind == 2:
            return "(" + expression(depth-1) + ")"
        a, b = expression(depth-1), expression(depth-1)
        op = rng.choice(("+", "-", "*", "/"))
        ws = rng.choice(("", " ", "\t"))
        # Sometimes omit parentheses so precedence is tested, not assumed.
        return a + ws + op + ws + b

    chosen = dict.fromkeys((
        "2+3*4", "2*3+4", "8-3-2", "8/4/2", "2*-3", "--5",
        "2--3", "sqrt(sqrt(9))", "-sqrt(4)+2", "sqrt(4+sqrt(9))",
        "sqrt(-4)", "5/0", "2*(3+4)", "2\t+ 3 *4", "4.25+.5",
        "-" * 127 + "5", "1+" * 63 + "1 ",
        "5" + " " * 127,
    ))
    while len(chosen) < COUNT:
        expr = expression(rng.randrange(1, 6))
        if 1 <= len(expr) <= 128:
            chosen.setdefault(expr, None)
    return list(chosen)


def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage: test_shunting_yard_reference.py <extended-test-exe>")
    executable = str(Path(sys.argv[1]).resolve(strict=True))
    for i, expression in enumerate(corpus(), 1):
        expected = reference(expression)
        result = subprocess.run(
            [executable, "--postfix", expression],
            capture_output=True, text=True, check=False, timeout=10
        )
        if result.returncode:
            raise AssertionError(
                f"Case {i}: {expression!r}\nC exit {result.returncode}\n{result.stderr}"
            )
        actual = []
        for line in result.stdout.splitlines():
            kind, position, value = line.split()
            actual.append((int(kind), int(position), float(value)))
        if actual != expected:
            raise AssertionError(
                f"Case {i}: {expression!r}\nExpected: {expected}\nActual:   {actual}"
            )
    print(f"{COUNT}/{COUNT} independent AST comparisons passed (seed 0x{SEED:X}).")


if __name__ == "__main__":
    main()
