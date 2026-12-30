"""Independent decoder checks. Only the test executable calls production C."""

import binascii
import math
import random
import struct
import subprocess
import sys
from collections import Counter

import test_cobs_reference as cobs
import test_packet_encode_reference as vectors

KNOWN = bytes.fromhex("07011012345678080103352B336FD7")
RAW = bytes.fromhex("011012345678000103352B336FD7")
LENGTHS = {1: {0}, 2: {0}, 16: range(1, 129), 17: {8}, 18: {1, 2}, 19: {0}, 20: {1}}


def make_frame(packet, declared):
    version, kind, session, request, payload = packet
    body = struct.pack(">BBIHB", version, kind, session, request, declared) + payload
    return cobs.encode(body + struct.pack(">H", binascii.crc_hqx(body, 0xFFFF)))


def decode(frame):
    if not 12 <= len(frame) <= 140:
        return "PACKET_ERR_FRAME_LENGTH", None
    raw = cobs.decode(frame)
    if raw is None:
        return "PACKET_ERR_COBS", None
    if not 11 <= len(raw) <= 139:
        return "PACKET_ERR_FRAME_LENGTH", None
    if binascii.crc_hqx(raw[:-2], 0xFFFF) != int.from_bytes(raw[-2:], "big"):
        return "PACKET_ERR_CRC", None
    version, kind, session, request, size = struct.unpack(">BBIHB", raw[:9])
    payload = raw[9:-2]
    if version != 1:
        return "PACKET_ERR_VERSION", None
    if kind not in LENGTHS:
        return "PACKET_ERR_MESSAGE_TYPE", None
    if size != len(payload) or size not in LENGTHS[kind]:
        return "PACKET_ERR_PAYLOAD_LENGTH", None
    if kind == 16 and any(b not in (9, 10, 13) and not 32 <= b <= 126 for b in payload):
        return "PACKET_ERR_PAYLOAD_FORMAT", None
    if kind == 17 and not math.isfinite(struct.unpack(">d", payload)[0]):
        return "PACKET_ERR_PAYLOAD_FORMAT", None
    if kind == 18 and (payload[0] not in range(1, 8) or (size == 2 and payload[1] > 127)):
        return "PACKET_ERR_PAYLOAD_FORMAT", None
    return "PACKET_OK", (version, kind, session, request, payload)


def generate():
    groups = {}
    # Reuse the encoder suite's field vectors without its capacity repetitions.
    for packet, declared, capacity, expected in vectors.cases():
        if capacity != 160 and expected != "PACKET_OK":
            continue
        frame = make_frame(packet, declared)
        status, fields = decode(frame)
        if status != expected or (status == "PACKET_OK" and fields != packet):
            raise ValueError(f"Generator and oracle disagree for {packet}")
        groups[frame] = "valid" if fields else "semantic"

    if make_frame(vectors.KNOWN, 3) != KNOWN or cobs.decode(KNOWN) != RAW:
        raise ValueError("Known frame mismatch")

    for version, kind, declared, expected in (
        (1, 16, 2, "PACKET_ERR_PAYLOAD_LENGTH"),
        (1, 16, 4, "PACKET_ERR_PAYLOAD_LENGTH"),
        (2, 16, 3, "PACKET_ERR_VERSION"),
        (2, 255, 255, "PACKET_ERR_VERSION"),
        (1, 255, 255, "PACKET_ERR_MESSAGE_TYPE"),
    ):
        frame = make_frame((version, kind, 0x12345678, 1, b"5+3"), declared)
        if decode(frame)[0] != expected:
            raise ValueError("Semantic precedence mismatch")
        groups[frame] = "semantic"

    # A: Keep the old trailer, or flip the trailer itself. Re-stuff every case.
    for index in range(len(RAW)):
        for bit in range(8):
            damaged = bytearray(RAW)
            damaged[index] ^= 1 << bit
            groups[cobs.encode(bytes(damaged))] = "integrity"
    groups[cobs.encode(RAW[:11] + b"7" + RAW[12:])] = "integrity"

    for size in (10, 140):
        encoded = cobs.encode(bytes(size))
        if len(encoded) != size + 1 or cobs.decode(encoded) != bytes(size):
            raise ValueError("External length boundary mismatch")
        groups[encoded] = "length"
    for frame in (b"", b"x" * 160):
        groups[frame] = "length"
    for frame in (KNOWN + b"\0", KNOWN[:4] + b"\0" + KNOWN[5:], KNOWN[:-1],
                  b"\xff" + KNOWN[1:], b"\0" + KNOWN[1:]):
        groups[frame] = "framing"

    rng = random.Random(0xDEC315)
    originals = sorted(frame for frame, group in groups.items() if group == "valid")
    mutations = set()
    while len(mutations) < 1200:
        damaged = bytearray(rng.choice(originals))
        for index in rng.sample(range(len(damaged)), rng.randint(1, 3)):
            damaged[index] ^= 1 << rng.randrange(8)
        mutations.add(bytes(damaged))
    for frame in sorted(mutations):
        groups.setdefault(frame, "mutation")
    return groups, mutations


def main(executable):
    groups, mutations = generate()
    maximum = make_frame((1, 16, 0x00120034, 0xAB00, b"x" * 128), 128)
    corrupt = bytes.fromhex("07011012345678080103352B376FD7")
    # One destination across maximum -> short -> repeated short -> CRC failure.
    frames = [maximum, KNOWN, KNOWN, corrupt] + list(groups)
    result = subprocess.run([executable, "--hex"], input="".join(f.hex() + "\n" for f in frames),
                            text=True, stdout=subprocess.PIPE, check=True)
    lines = result.stdout.splitlines()
    if len(lines) != len(frames):
        raise ValueError("Missing or extra responses")
    for frame, line in zip(frames, lines):
        status, fields = decode(frame)
        expected = f"{status} unchanged"
        if fields:
            version, kind, session, request, payload = fields
            expected = (f"PACKET_OK {version:02X} {kind:02X} {session:08X} "
                        f"{request:04X} {len(payload)}" + "".join(f" {b:02X}" for b in payload))
        if line != expected:
            raise ValueError(f"{frame.hex()} expected {expected}, got {line}")

    for group in sorted(set(groups.values())):
        counts = Counter(decode(f)[0] for f, category in groups.items() if category == group)
        print(group, dict(counts))
    print("All mutations", dict(Counter(decode(f)[0] for f in mutations)))
    print("Distinct", len(groups), "bridge calls", len(frames))
    print("Zero-containing CRCs", sum(0 in cobs.decode(f)[-2:] for f in groups if groups[f] == "valid"))
    print("Version 2", make_frame((2, 16, 0x12345678, 1, b"5+3"), 3).hex())


if __name__ == "__main__":
    main(sys.argv[1])
