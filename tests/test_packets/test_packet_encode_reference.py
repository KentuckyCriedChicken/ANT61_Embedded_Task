"""Compare complete frames and independently inspect the compiled encoder output."""

import binascii
import random
import struct
import subprocess
import sys
from collections import Counter

import test_cobs_reference as cobs

KNOWN = (1, 0x10, 0x12345678, 1, b"5+3")
TYPES = (1, 2, 0x10, 0x11, 0x12, 0x13, 0x14)
TEXT = bytes(range(32, 127)) + b"\t\r\n"


def reference(packet):
    version, kind, session, request, payload = packet
    protected = struct.pack(">BBIHB", version, kind, session, request, len(payload)) + payload
    crc = binascii.crc_hqx(protected, 0xFFFF)
    return cobs.encode(protected + crc.to_bytes(2, "big")) + b"\0"


def inspect(packet, wire):
    if len(wire) != len(packet[4]) + 13 or wire[-1] != 0 or wire.count(0) != 1:
        raise ValueError("Wire length or delimiter mismatch")
    raw = cobs.decode(wire[:-1])
    if raw is None or len(raw) != len(packet[4]) + 11:
        raise ValueError("Invalid COBS or decoded size")
    header = struct.unpack(">BBIHB", raw[:9])
    if header != (*packet[:4], len(packet[4])) or raw[9:-2] != packet[4]:
        raise ValueError("Header or payload mismatch")
    if int.from_bytes(raw[-2:], "big") != binascii.crc_hqx(raw[:-2], 0xFFFF):
        raise ValueError("CRC mismatch")
    return raw


def random_packets():
    rng = random.Random(0xA614)
    packets = set()
    while len(packets) < 1120:
        kind = TYPES[len(packets) % len(TYPES)]
        payload = b""
        if kind == 0x10:
            payload = bytes(rng.choices(TEXT, k=rng.randint(1, 128)))
        elif kind == 0x11:
            payload = struct.pack(">d", rng.uniform(-1e100, 1e100))
        elif kind == 0x12:
            payload = bytes([rng.randint(1, 7)])
            if rng.getrandbits(1):
                payload += bytes([rng.randrange(128)])
        elif kind == 0x14:
            payload = rng.randbytes(1)
        packets.add((1, kind, rng.getrandbits(32), rng.getrandbits(16), payload))
    return packets


def cases():
    valid = random_packets()
    valid.add(KNOWN)
    for kind in (1, 2, 0x13):
        valid.add((1, kind, 0, 0, b""))
        valid.add((1, kind, 0xFFFFFFFF, 0xFFFF, b""))
    for length in range(1, 129):
        valid.add((1, 0x10, 0x00120034, 0xAB00, b"x" * length))
    for expression in (b"5/0", b"sqrt(-4)", b"2+*3", b"sin(5)", TEXT):
        valid.add((1, 0x10, 0x12345678, 1, expression))
    for bits in (0, 1 << 63, 1, (1 << 63) + 1, 0x7FEFFFFFFFFFFFFF, 0xFFEFFFFFFFFFFFFF):
        valid.add((1, 0x11, 0, 0, bits.to_bytes(8, "big")))
    for code in range(1, 8):
        for suffix in (b"", b"\0", b"\x7f"):
            valid.add((1, 0x12, 0, 0, bytes([code]) + suffix))
    for code in range(256):
        valid.add((1, 0x14, 0, 0, bytes([code])))

    for packet in sorted(valid):
        size = len(packet[4]) + 13
        for capacity in (size, size - 1, 0):
            status = "PACKET_OK" if capacity == size else "PACKET_ERR_BUFFER_TOO_SMALL"
            yield packet, len(packet[4]), capacity, status

    for version in range(256):
        if version != 1:
            yield (version, 1, 0, 0, b""), 0, 160, "PACKET_ERR_VERSION"
    for kind in range(256):
        if kind not in TYPES:
            yield (1, kind, 0, 0, b""), 0, 160, "PACKET_ERR_MESSAGE_TYPE"
    bad_lengths = {1: [1], 2: [1], 0x13: [1], 0x10: [0], 0x11: [0, 7, 9],
                   0x12: [0, 3], 0x14: [0, 2]}
    for kind, lengths in bad_lengths.items():
        for length in lengths + [129, 255]:
            payload = bytes(length) if length <= 128 else b""
            yield (1, kind, 0, 0, payload), length, 160, "PACKET_ERR_PAYLOAD_LENGTH"
    for byte in range(256):
        if byte not in TEXT:
            yield (1, 0x10, 0, 0, bytes([65, byte, 66])), 3, 160, "PACKET_ERR_PAYLOAD_FORMAT"
        if byte not in range(1, 8):
            yield (1, 0x12, 0, 0, bytes([byte])), 1, 160, "PACKET_ERR_PAYLOAD_FORMAT"
        if byte >= 128:
            yield (1, 0x12, 0, 0, bytes([1, byte])), 2, 160, "PACKET_ERR_PAYLOAD_FORMAT"
    for bits in (0x7FF0000000000000, 0xFFF0000000000000, 0x7FF8000000000000,
                 0x7FF0000000000001, 0xFFFFFFFFFFFFFFFF):
        yield (1, 0x11, 0, 0, bits.to_bytes(8, "big")), 8, 160, "PACKET_ERR_PAYLOAD_FORMAT"


def main(executable):
    tests = list(cases())
    commands = [
        f"{cap} {v:x} {kind:x} {session:x} {request:x} {length} {payload.hex()}\n"
        for (v, kind, session, request, payload), length, cap, _ in tests
    ]
    if len(set(commands)) != len(commands):
        raise ValueError("Duplicate bridge request")
    run = subprocess.run([executable, "--hex"], input="".join(commands), text=True,
                         stdout=subprocess.PIPE, check=True)
    replies = run.stdout.splitlines()
    if len(replies) != len(tests):
        raise ValueError("Missing or extra responses")
    counts = Counter()
    zero_crc_bytes = 0
    for (packet, declared, capacity, expected), line in zip(tests, replies):
        status, length, *hex_bytes = line.split()
        wire = bytes.fromhex("".join(hex_bytes))
        target = reference(packet) if expected == "PACKET_OK" else b""
        if status != expected or int(length) != len(target) or wire != target:
            raise ValueError(f"{packet} length={declared} cap={capacity}: "
                             f"expected {expected} {target.hex()}, got {line}")
        counts[status] += 1
        if wire:
            raw = inspect(packet, wire)
            zero_crc_bytes += 0 in raw[-2:]
            if packet == KNOWN:
                if raw[:-2] != bytes.fromhex("01 10 12 34 56 78 00 01 03 35 2B 33"):
                    raise ValueError("Known packet mismatch")
                print("Known raw", raw.hex(" "), "wire", wire.hex(" "))
    if not zero_crc_bytes:
        raise ValueError("No CRC with a zero byte exercised")
    print("Distinct packets", len({(p, n) for p, n, _, _ in tests}))
    print("Bridge requests", len(tests), "CRC containing zero", zero_crc_bytes)
    print(dict(counts))


if __name__ == "__main__":
    main(sys.argv[1])
