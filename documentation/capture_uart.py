"""Record both Wokwi debug consoles for 45 seconds using ESP-IDF's pySerial."""

import sys
import time
from contextlib import ExitStack
from datetime import datetime, timezone

import serial


def capture():
    with ExitStack() as stack:
        consoles = {}
        for board, port in (("board_a", 4000), ("board_b", 4001)):
            consoles[board] = stack.enter_context(
                serial.serial_for_url(
                    f"rfc2217://localhost:{port}", baudrate=115200, timeout=0.1
                )
            )
        end = time.monotonic() + 45
        buffers = {board: bytearray() for board in consoles}
        while time.monotonic() < end:
            for board, console in consoles.items():
                buf = buffers[board]
                buf.extend(console.read(console.in_waiting or 1))
                while b"\n" in buf:
                    line, _, rest = buf.partition(b"\n")
                    buf[:] = rest
                    stamp = datetime.now(timezone.utc).isoformat(timespec="milliseconds")
                    print(stamp, board, line.rstrip(b"\r").decode(errors="replace"), flush=True)


if __name__ == "__main__":
    try:
        capture()
    except (OSError, serial.SerialException) as error:
        sys.exit(f"UART capture stopped: {error}")
