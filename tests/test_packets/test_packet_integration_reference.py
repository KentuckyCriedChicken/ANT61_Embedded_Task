"""Interoperate with the public C packet APIs through a persistent test process."""

import random
import subprocess
import sys
from collections import Counter

import test_cobs_reference as cobs
import test_packet_decode_reference as decoder
import test_packet_encode_reference as encoder

STATUS = ("PACKET_OK", "PACKET_ERR_NULL_ARGUMENT", "PACKET_ERR_BUFFER_TOO_SMALL",
          "PACKET_ERR_FRAME_LENGTH", "PACKET_ERR_COBS", "PACKET_ERR_CRC",
          "PACKET_ERR_VERSION", "PACKET_ERR_MESSAGE_TYPE", "PACKET_ERR_PAYLOAD_LENGTH",
          "PACKET_ERR_PAYLOAD_FORMAT")


def fields(packet, capacity=160, operation="E"):
    version, kind, session, request, payload = packet
    return f"{operation}{capacity} {version:x} {kind:x} {session:x} {request:x} {payload.hex()}"


def decode_case(frame):
    status, packet = decoder.decode(frame)
    expected = str(STATUS.index(status))
    if packet is not None:
        version, kind, session, request, payload = packet
        expected += f" {version} {kind} {session} {request} {len(payload)} {payload.hex().upper()}"
    return "D" + frame.hex(), expected.rstrip()


def encode_case(packet, capacity=160, operation="E"):
    wire = encoder.reference(packet)
    if capacity < len(wire):
        return fields(packet, capacity), "2"
    return fields(packet, capacity, operation), "0 " + wire.hex().upper()


def run(executable, cases):
    process = subprocess.run([executable, "--bridge"], text=True, check=True,
                             input="".join(command + "\n" for command, _ in cases),
                             stdout=subprocess.PIPE)
    replies = process.stdout.splitlines()
    if len(replies) != len(cases):
        raise ValueError("Bridge reply count mismatch")
    for (command, expected), actual in zip(cases, replies):
        if actual.rstrip() != expected:
            raise ValueError(f"{command}: expected {expected}, got {actual}")
    return replies


def mixed_sequence(packets, faults):
    known = encoder.KNOWN
    short = (1, 1, 0, 0, b"")
    maximum = (1, 16, 0x00120034, 0xAB00, b"x" * 128)
    damaged = decoder.KNOWN[:-3] + b"7" + decoder.KNOWN[-2:]
    malformed = b"\xff" + decoder.KNOWN[1:]
    version = decoder.make_frame((2, *known[1:]), 3)
    valid = decode_case(decoder.KNOWN)
    large = decode_case(encoder.reference(maximum)[:-1])
    small = decode_case(encoder.reference(short)[:-1])
    invalid = (fields((1, 16, 0, 0, b"\0")), "9")
    sequence = [
        valid, decode_case(damaged), decode_case(malformed), valid, decode_case(version), valid,
        large, small, decode_case(damaged), large, small, large,
        encode_case(known), encode_case(known, 15), encode_case(known), invalid, encode_case(known),
    ]
    rng = random.Random(0x316)
    while len(sequence) < 1024:
        packet = rng.choice(packets)
        choices = (encode_case(packet), encode_case(packet, 0), invalid,
                   decode_case(encoder.reference(packet)[:-1]), decode_case(rng.choice(faults)))
        sequence.append(rng.choice(choices))
    return sequence


def main(executable):
    packets = sorted({p for p, _, _, status in encoder.cases() if status == "PACKET_OK"})
    groups, mutations = decoder.generate()
    faults = sorted(f for f in groups if groups[f] != "valid")
    if len(packets) < 1000 or len(faults) < 1000:
        raise ValueError("Insufficient integration population")
    if {len(p[4]) for p in packets if p[1] == 16} != set(range(1, 129)):
        raise ValueError("Missing expression length")
    if {p[1] for p in packets} != set(encoder.TYPES):
        raise ValueError("Missing message type")

    cases = []
    for packet in packets:
        wire = encoder.reference(packet)
        if decoder.decode(wire[:-1]) != ("PACKET_OK", packet):
            raise ValueError(f"Python round trip failed for {packet}")
        cases.extend((encode_case(packet, len(wire), "R"), decode_case(wire[:-1]),
                      encode_case(packet, len(wire) - 1), encode_case(packet, 0)))
    replies = run(executable, cases)
    for packet, reply in zip(packets, replies[::4]):
        actual = bytes.fromhex(reply.split()[1])
        if decoder.decode(actual[:-1]) != ("PACKET_OK", packet):
            raise ValueError(f"Python rejected C frame {actual.hex()}")

    # Pair every independently classified fault with a successful decode first.
    pairs = []
    for index, frame in enumerate(faults):
        predecessor = encoder.reference(packets[index % len(packets)])
        pairs.extend((decode_case(predecessor[:-1]), decode_case(frame)))
    run(executable, pairs)
    sequence = mixed_sequence(packets, faults)
    run(executable, sequence)
    print("Packets", len(packets), "types", dict(Counter(p[1] for p in packets)))
    print("CRC containing zero", sum(0 in cobs.decode(encoder.reference(p)[:-1])[-2:]
                                     for p in packets))
    print("Candidate faults", len(faults), dict(Counter(decoder.decode(f)[0] for f in faults)))
    print("Mutations", dict(Counter(decoder.decode(f)[0] for f in mutations)))
    print("Mixed", len(sequence), dict(Counter((cmd[0], STATUS[int(reply.split()[0])])
                                              for cmd, reply in sequence)))
    print("Bridge commands", len(cases) + len(pairs) + len(sequence))


if __name__ == "__main__":
    main(sys.argv[1])
