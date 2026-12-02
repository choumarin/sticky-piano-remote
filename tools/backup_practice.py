#!/usr/bin/env python3
"""Back up the device's played-time data before flashing (AGENTS.md rule).

Captures `backuppractice` over serial and writes a dated file. Restore on
device: paste the pb/sel lines' args as one `restorepractice` command.

Usage: backup_practice.py [outdir]   (default ~/.sticky-piano-backups)
"""
import datetime
import os
import re
import sys
import time

import serial

PORT, BAUD = "/dev/ttyACM0", 115200


def main(outdir):
    os.makedirs(outdir, exist_ok=True)
    ser = serial.Serial(PORT, BAUD, timeout=1)
    time.sleep(0.3)
    ser.reset_input_buffer()
    ser.write(b"backuppractice\n")
    buf = b""
    t0 = time.time()
    while time.time() - t0 < 10:
        buf += ser.read(512)
        if b"practice-backup end" in buf:
            break
    ser.close()
    text = buf.decode(errors="replace")
    if "practice-backup end" not in text:
        sys.exit("no complete backup response — is the device on and quiet?")
    lines = [l for l in text.splitlines() if re.match(r"^(practice-backup|pb |sel )", l)]
    blobs, sel = [], "0"
    for l in lines:
        m = re.match(r"pb (\d) ([0-9a-f]{32})$", l.strip())
        if m:
            blobs.append((int(m.group(1)), m.group(2)))
        else:
            s = re.match(r"sel (\d+)$", l.strip())
            if s:
                sel = s.group(1)
    blobs.sort()
    restore_line = "restorepractice " + "".join(b for _, b in blobs) + f" sel {sel}"
    path = os.path.join(outdir, f"practice-{datetime.datetime.now():%Y%m%d-%H%M%S}.txt")
    open(path, "w").write("\n".join(lines) + "\n"
                          + f"# recovery (device, session-free): {restore_line}\n")
    print(f"backup saved: {path} ({len(lines)} lines)")
    print(f"restore command (device must be session-free):\n  {restore_line}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1
         else os.path.expanduser("~/.sticky-piano-backups"))
