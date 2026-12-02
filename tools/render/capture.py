#!/usr/bin/env python3
"""Drive the device serial console: per screen state, paint + dumpfb capture."""
import os
import subprocess
import sys
import time

import serial

PORT, BAUD = "/dev/ttyACM0", 115200
STATES = [("persona0", "persona 0"), ("noone", "noone"), ("main", "main")]  # name, paint arg


def main(outdir):
    os.makedirs(outdir, exist_ok=True)
    ser = serial.Serial(PORT, BAUD, timeout=1)
    time.sleep(0.2)
    ser.reset_input_buffer()
    # opening DTR resets the board; wait for the boot banner (or timeout)
    boot = b""
    t0 = time.time()
    while time.time() - t0 < 20 and b"Sticky Piano Remote" not in boot:
        boot += ser.read(256)
    if b"Sticky Piano Remote" not in boot:
        print("WARNING: no boot banner seen; continuing anyway")
    for i, (name, paint) in enumerate(STATES):
        ser.write(f"paint {paint}\n".encode())
        time.sleep(3)  # let the e-ink refresh (~0.5-1.8 s) settle
        got_clean = False
        for attempt in range(4):  # async device logs can interleave mid-dump; retry
            ser.reset_input_buffer()
            ser.write(b"dumpfb\n")
            cap = b""
            t0 = time.time()
            while time.time() - t0 < 90:
                cap += ser.read(4096)
                if b"fbhex" in cap:
                    line = cap.split(b"fbhex", 1)[1].strip()
                    if len(line) >= 96000:
                        break
            txt = cap.decode(errors="replace")
            hexpart = txt.split("fbhex", 1)[1].strip().split("\n", 1)[0] if "fbhex" in txt else ""
            hexpart = hexpart.strip()
            if len(hexpart) == 96000 and all(c in "0123456789abcdef" for c in hexpart):
                got_clean = True
                break
            print(f"  {name}: interleaved/dirty dump (len {len(hexpart)}), retrying")
        path = f"{outdir}/{name}.txt"
        open(path, "w").write(txt)
        print(f"{path}: {'clean' if got_clean else 'STILL DIRTY'} ({len(txt)} bytes)")
    ser.close()


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")
