"""Reset the board, run all Unity cases, and fail on missing/failing results."""
import re
import sys
import time

import serial


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: run_serial.py PORT")
    output = bytearray()
    sent = menu = False
    with serial.Serial(sys.argv[1], 115200, timeout=0.3) as connection:
        connection.dtr = False
        connection.rts = True
        time.sleep(0.1)
        connection.rts = False
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline:
            output.extend(connection.read(8192))
            if not menu and b"Press ENTER" in output:
                connection.write(b"\n")
                menu = True
            if not sent and b"Enter test" in output:
                connection.write(b"*\n")
                sent = True
            result = re.search(rb"(\d+) Tests (\d+) Failures (\d+) Ignored", output)
            if sent and result:
                break
    sys.stdout.write(output.decode(errors="replace"))
    if not sent or not result or int(result[1]) == 0 or int(result[2]) != 0 or int(result[3]) != 0:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
