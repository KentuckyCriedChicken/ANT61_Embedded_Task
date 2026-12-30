"""Compare the compiled CRC with Python's independent standard-library CRC."""

import binascii
import random
import subprocess
import sys
from collections import Counter


def vectors():
    yield "001", b"123456789", 0x29B1
    yield "002", b"", 0xFFFF
    yield "004", b"\x00", 0xE1F0
    yield "005", b"\xff", 0xFF00
    for byte in range(256):
        yield "006", bytes([byte]), None
    yield "007", b"\x80\x00\xff\x00\x01", None
    data = bytes(range(137))
    yield "008", data, None
    for byte in (0, 255):
        yield "009", bytes([byte]) * len(data), None

    # Corrupt the decoded data and its big-endian trailer, MSB first.
    word = data + binascii.crc_hqx(data, 0xFFFF).to_bytes(2, "big")
    yield "013", word, 0
    bits = len(word) * 8
    value = int.from_bytes(word, "big")
    for start in range(bits):
        changed = value ^ (1 << (bits - start - 1))
        yield "011", changed.to_bytes(len(word), "big"), None

    for width in range(1, 17):
        # Flip every bit or just the endpoints. Widths 1 and 2 coincide.
        masks = {(1 << width) - 1, (1 << (width - 1)) | 1}
        for start in (0, 7, 1095, bits - width):
            for mask in sorted(masks):
                changed = value ^ (mask << (bits - start - width))
                yield "012", changed.to_bytes(len(word), "big"), None

    rng = random.Random(0xA61)
    for index in range(1104):
        yield "014", rng.randbytes(index % 138), None


def main(executable):
    cases = list(vectors())
    process = subprocess.run(
        [executable, "--hex"],
        input="".join(data.hex() + "\n" for _, data, _ in cases),
        text=True, stdout=subprocess.PIPE, check=True,
    )
    results = process.stdout.splitlines()
    if len(results) != len(cases):
        raise ValueError(f"Expected {len(cases)} replies, got {len(results)}")
    counts = Counter()
    for (test, data, fixed), result in zip(cases, results):
        expected = binascii.crc_hqx(data, 0xFFFF)
        actual = int(result, 16)
        if actual != expected or (fixed is not None and actual != fixed):
            raise ValueError(f"CRC-{test} {data.hex()}: C={actual:04x}, "
                             f"Python={expected:04x}, fixed={fixed}")
        if test in ("011", "012") and actual == 0:
            raise ValueError(f"CRC-{test} undetected corruption: {data.hex()}")
        counts[test] += 1
    for test, count in sorted(counts.items()):
        print(f"CRC-{test}: {count} passed")
    print(f"{len(cases)} Python comparisons passed")


if __name__ == "__main__":
    main(sys.argv[1])
