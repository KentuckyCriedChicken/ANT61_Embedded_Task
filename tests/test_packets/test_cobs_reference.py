"""Independent split-and-slice COBS oracle and compiled C bridge tests."""

import random
import subprocess
import sys
from collections import Counter

KNOWN = {
    "": "01", "00": "0101", "12": "0212", "123456": "04123456",
    "120034": "02120234", "123400560078": "03123402560278",
    "12000034": "0212010234", "0012": "010212", "1200": "021201",
    "000000": "01010101",
}


def encode(data):
    blocks = []
    runs = data.split(b"\0")
    for index, run in enumerate(runs):
        full, tail = divmod(len(run), 254)
        for start in range(0, full * 254, 254):
            blocks.append(b"\xff" + run[start:start + 254])
        if tail or not full or index != len(runs) - 1:
            blocks.append(bytes([tail + 1]) + run[full * 254:])
    return b"".join(blocks)


def decode(frame):
    if not frame or 0 in frame:
        return None
    parts = []
    position = 0
    while position < len(frame):
        end = position + frame[position]
        if end > len(frame):
            return None
        parts.append(frame[position + 1:end])
        if end < len(frame) and frame[position] < 255:
            parts.append(b"\0")
        position = end
    return b"".join(parts)


def main(executable):
    rng = random.Random(0xC0B5)
    random_data = [rng.randbytes(n) for n in range(140) for _ in range(8)]
    samples = set(random_data)
    samples.update(bytes([n]) for n in range(256))
    for n in (139, 253, 254, 255, 508, 509, 762, 1024):
        samples.update((bytes(n), b"\xab" * n, (b"\0\xff" * n)[:n], rng.randbytes(n)))
    for n in (254, 508, 762):
        samples.update((b"x" * n + b"\0", b"x" * n + b"\0y"))
    for raw, stuffed in KNOWN.items():
        data, frame = bytes.fromhex(raw), bytes.fromhex(stuffed)
        if encode(data) != frame or decode(frame) != data:
            raise ValueError(f"Oracle disagrees with fixed vector {raw}")
        samples.add(data)

    # Each operation, input and capacity tuple executes once per configuration.
    requests = {}
    for data in sorted(samples):
        frame = encode(data)
        requests["E", len(frame), data] = ("COBS_OK", frame)
        requests["E", len(frame) - 1, data] = ("COBS_ERR_BUFFER_TOO_SMALL", b"")
        requests["D", len(data), frame] = ("COBS_OK", data)
        if data:
            requests["D", len(data) - 1, frame] = ("COBS_ERR_BUFFER_TOO_SMALL", b"")
    for n in (254, 508, 762):
        data = b"\xab" * n
        requests["D", n, encode(data) + b"\x01"] = ("COBS_OK", data)

    invalid = [b"", b"\0", b"\x02", b"\x04\x12\x34", b"\x02\0",
               b"\x03\x12\0", b"\xff" + b"x" * 253, b"\x01\0"]
    for frame in invalid:
        requests["D", len(frame), frame] = ("COBS_ERR_INVALID_ENCODING", b"")

    mutations = set()
    while len(mutations) < 1000:
        frame = bytearray(encode(rng.randbytes(rng.randrange(2, 300))))
        frame[rng.randrange(len(frame))] ^= 1 << rng.randrange(8)
        mutations.add(bytes(frame))
    counts = Counter()
    for frame in sorted(mutations):
        expected = decode(frame)
        status = "COBS_ERR_INVALID_ENCODING" if expected is None else "COBS_OK"
        counts[status] += 1
        requests["D", len(frame), frame] = (status, expected or b"")

    commands = "".join(f"{op} {cap} {data.hex()}\n" for op, cap, data in requests)
    result = subprocess.run([executable, "--hex"], input=commands, text=True,
                            stdout=subprocess.PIPE, check=True)
    lines = result.stdout.splitlines()
    if len(lines) != len(requests):
        raise ValueError(f"Expected {len(requests)} responses, got {len(lines)}")
    for key, line in zip(requests, lines):
        status, length, *payload = line.split()
        actual = bytes.fromhex("".join(payload))
        if (status, actual) != requests[key] or int(length) != len(actual):
            raise ValueError(f"{key}: {line}, expected {requests[key]}")
        op, _, data = key
        if op == "E" and status == "COBS_OK":
            if 0 in actual or decode(actual) != data:
                raise ValueError(f"Invalid C output for {data.hex()}")
            if len(data) < 254 and len(actual) != len(data) + 1:
                raise ValueError("Short-frame length mismatch")
            # This exact C output was also supplied to the C decoder.
            if requests["D", len(data), actual] != ("COBS_OK", data):
                raise ValueError("Missing round trip")
    print(f"{len(random_data)} seeded draws, {len(set(random_data))} distinct")
    print(f"{len(samples)} distinct payloads, {len(requests)} bridge cases")
    print(f"Mutations: {dict(counts)}")
    print(f"Request results: {dict(Counter(s for s, _ in requests.values()))}")


if __name__ == "__main__":
    main(sys.argv[1])
