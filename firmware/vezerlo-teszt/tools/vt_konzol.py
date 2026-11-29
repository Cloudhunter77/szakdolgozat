#!/usr/bin/env python3
"""Parancsok küldése a vezérlő élesztő firmware-ének (TTY nélkül is – Claude Code-hoz).

  python vt_konzol.py /dev/ttyACM0                      # csak a boot log + önteszt
  python vt_konzol.py /dev/ttyACM0 "adc" "w5500" "can self"
  python vt_konzol.py /dev/ttyACM0 --timeout 40 "can dump 30"

A port megnyitása a beépített USB-n (303a:1001) újraindítja a C6-ot – ezért minden futás az öntesztet is mutatja.
"""
import re
import sys
import time

import serial

args = sys.argv[1:]
PROMPT = b"vezerlo>"
if "--prompt" in args:  # a vezerlo-c6 CHIP shellje: "> " (színkódokkal)
    i = args.index("--prompt")
    PROMPT = args[i + 1].encode()
    del args[i : i + 2]
boot_wait = 12.0
if "--boot" in args:
    i = args.index("--boot")
    boot_wait = float(args[i + 1])
    del args[i : i + 2]
ANSI = re.compile(rb"\x1b\[[0-9;]*m")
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
            if ANSI.sub(b"", buf).rstrip().endswith(PROMPT.rstrip()):
                return True
        elif not nudged and not buf and time.time() > end - limit + 3:
            s.write(b"\n")  # ha nem indult újra, kérjünk új promptot
            nudged = True
    return False


try:
    if not read_until_prompt(boot_wait):
        # a prompt után még jöhetett log (pl. a vezerlo-c6-nál): egy Enter → új prompt
        s.write(b"\n")
        if not read_until_prompt(5):
            print(f"\n[nincs prompt {boot_wait:.0f} s alatt]")
            sys.exit(1)
    for c in cmds:
        s.write((c + "\n").encode())
        if not read_until_prompt(timeout):
            print(f"\n[időtúllépés: {c}]")
            sys.exit(1)
    print()
finally:
    s.close()
