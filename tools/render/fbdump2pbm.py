#!/usr/bin/env python3
"""Convert a device `dumpfb` capture to PBM P4 for byte-comparison against the
render harness output (tools/render/pbm2png.py renders the same format).

Input: a serial capture text file (boot log lines are ignored). Looks for:
  fbenv persona=... voice=... ...   <- paint inputs, echoed for harness config
  fbbat '<battery status text>'
  fbhex <hex...>                    <- 100 bytes/row * 480 rows, bit 0 = black

Output: <out>.pbm (P4, bit 1 = black, i.e. our fb bits inverted) and the env
values printed as a shell-sourceable line for the harness.
"""
import re
import sys


def main(src, out):
    env = {}
    hexstr = None
    for line in open(src, "r", errors="replace"):
        if line.startswith("fbenv"):
            env = {}
            for m in re.finditer(r"(\w+)=(?:'([^']*)'|(\S+))", line):
                env[m.group(1)] = m.group(2) if m.group(2) is not None else m.group(3)
        elif line.startswith("fbbat "):
            env["bat"] = line.split("'", 2)[1] if "'" in line else ""
        elif line.startswith("fbhex "):
            hexstr = line[6:].strip()
    if hexstr is None:
        sys.exit(f"{src}: no fbhex line found")
    raw = bytes.fromhex(hexstr)
    if len(raw) != 48000:
        sys.exit(f"{src}: expected 48000 fb bytes, got {len(raw)}")
    with open(out, "wb") as f:
        f.write(b"P4\n800 480\n")
        f.write(bytes(~b & 0xFF for b in raw))  # fb bit 0 = black -> PBM 1 = black
    print(f"{out}: 800x480 P4 written")
    print("harness env:", " ".join(f"{k}={v}" for k, v in env.items() if k != "fbhex"))
    if "bat" in env:
        print(f"BAT_TEXT={env['bat']!r}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
