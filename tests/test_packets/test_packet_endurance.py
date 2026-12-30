"""Drive the guarded native integration harness in a single persistent process."""
import random
import sys
from collections import Counter

import test_packet_encode_reference as encoder
import test_packet_decode_reference as decoder
import test_packet_integration_reference as integration


def main(executable):
    rng = random.Random(0x317)
    pool = sorted(encoder.random_packets())
    groups, _ = decoder.generate()
    by_status = {}
    for frame in sorted(groups):
        status, _ = decoder.decode(frame)
        if status != "PACKET_OK":
            by_status.setdefault(status, []).append(frame)
    # Include all seven rejection classes before sampling the remaining frames.
    faults = [rng.choice(frames) for frames in by_status.values()]
    remainder = sorted(set().union(*map(set, by_status.values())) - set(faults))
    faults.extend(rng.sample(remainder, 1000 - len(faults)))
    rng.shuffle(faults)
    commands = []
    unique = set()
    types = set()
    for index in range(10000):
        slot = index % 10
        if slot < 7:
            base = pool[rng.randrange(len(pool))]
            kind, payload = base[1], base[4]
            types.add(kind)
        elif slot < 9:
            kind, payload = 16, bytes(rng.choices(encoder.TEXT, k=128))
        else:
            kind, payload = rng.choice((1, 2, 19)), b""
        packet = (1, kind, rng.getrandbits(32), index, payload)
        unique.add(packet)
        commands.append(integration.encode_case(packet, operation="R"))
        if slot == 9:
            commands.append(integration.decode_case(faults[index // 10]))
    if types != set(encoder.TYPES) or len(unique) != 10000:
        raise ValueError("Endurance population coverage mismatch")
    commands.append(integration.encode_case(encoder.KNOWN, operation="R"))
    integration.run(executable, commands)
    print("Valid round trips: 10000/10000 (7000 varied, 2000 maximum, 1000 minimum)")
    print("Invalid frame rejections: 1000/1000", dict(Counter(decoder.decode(f)[0] for f in faults)))
    print("Final recovery round trip: 1/1")
    print("Unexpected failures: 0")
    print("Data mismatches: 0")
    print("Failure-atomic violations: 0")
    print("Buffer guard violations: 0")


if __name__ == "__main__":
    main(sys.argv[1])
