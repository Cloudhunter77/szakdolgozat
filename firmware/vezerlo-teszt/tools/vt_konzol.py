#!/usr/bin/env python3
"""Parancsok küldése a vezérlő élesztő firmware-ének (TTY nélkül is – Claude Code-hoz).

  python vt_konzol.py /dev/ttyACM0                      # csak a boot log + önteszt
  python vt_konzol.py /dev/ttyACM0 "adc" "w5500" "can self"
  python vt_konzol.py /dev/ttyACM0 --timeout 40 "can dump 30"

A port megnyitása a beépített USB-n (303a:1001) újraindítja a C6-ot – ezért minden futás az öntesztet is mutatja.
"""
import sys
import time

import serial

PROMPT = b"vezerlo>"
args = sys.argv[1:]
port = args.pop(0) if args and not args[0].startswith("--") else "/dev/ttyACM0"
timeout = 20.0
if "--timeout" in args:
    i = args.index("--timeout")
    timeout = float(args[i + 1])
    del args[i : i + 2]
cmds = args

s = serial.Serial()
s.port, s.baudrate, s.timeout = port, 115200, 0.1
s.dtr = False
s.rts = False
s.open()


def read_until_prompt(limit):
    buf = b""
    end = time.time() + limit
    nudged = False
    while time.time() < end:
        chunk = s.read(256)
        if chunk:
            buf += chunk
            sys.stdout.write(chunk.decode(errors="replace"))
            sys.stdout.flush()
            if buf.rstrip().endswith(PROMPT):
                return True
        elif not nudged and not buf and time.time() > end - limit + 3:
            s.write(b"\n")  # ha nem indult újra, kérjünk új promptot
            nudged = True
    return False


try:
    if not read_until_prompt(12):
        print("\n[nincs prompt 12 s alatt]")
        sys.exit(1)
    for c in cmds:
        s.write((c + "\n").encode())
        if not read_until_prompt(timeout):
            print(f"\n[időtúllépés: {c}]")
            sys.exit(1)
    print()
finally:
    s.close()
