"""Independent decimal oracle for the compiled tokeniser."""
import math
import random
import subprocess
import sys

DIRECTED = [
    "0", "0000", ".0", "0.", ".5", "5.", "4.25", "0.1", "0001.2500",
    "9007199254740991", "9007199254740992", "9007199254740993",
    "9007199254740994", "9" * 128, "1" + "0" * 127, "." + "0" * 126 + "1",
    "0." + "0" * 125 + "9", "." + "1234567890" * 12, "0.333333333333333333",
    "12345678901234567890.09876543210987654321",
]


def main(executable):
    rng = random.Random(0xA612)
    literals = list(DIRECTED)
    for _ in range(300):
        digits = "".join(rng.choices("0123456789", k=rng.randint(1, 127)))
        point = rng.randrange(len(digits) + 1)
        literals.append(digits if rng.randrange(3) == 0 else digits[:point] + "." + digits[point:])

    exact = failures = 0
    max_abs = max_rel = 0.0
    worst = None
    for literal in literals:
        expected = float(literal)
        result = subprocess.run([executable, "--number", literal], check=True,
                                text=True, stdout=subprocess.PIPE)
        actual = float(result.stdout)
        absolute = abs(actual - expected)
        relative = absolute / abs(expected) if expected else 0.0
        passed = (math.isfinite(actual) and absolute <= 1e-12 + 1e-12 * abs(expected)
                  and (relative <= 1e-12 if expected else actual == 0))
        if not passed:
            print("FAIL", literal, actual, expected)
            failures += 1
        exact += actual.hex() == expected.hex()
        max_abs = max(max_abs, absolute)
        if relative > max_rel:
            max_rel, worst = relative, literal
    print(f"cases={len(literals)} distinct={len(set(literals))} passed={len(literals)-failures} "
          f"failed={failures} exact={exact}")
    print(f"max_absolute={max_abs:.17g} max_relative={max_rel:.17g} worst_relative_input={worst}")
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
