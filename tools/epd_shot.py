#!/usr/bin/env python3
# Needs: pip install pyserial pillow. Example: tools/epd_shot.py /dev/ttyACM1 shot- "shot 1796955000 0" "menushot 2 1"
# Usage: shot.py <port> <out-prefix> <command> [<command> ...]
# Sends each shot/menushot command to the board and saves the returned frame as a PNG
# (3x scale, black on white, red border so the 200x200 edge is visible).
import sys, time, serial
from PIL import Image, ImageOps

port, prefix, cmds = sys.argv[1], sys.argv[2], sys.argv[3:]
s = serial.Serial(); s.port = port; s.baudrate = 115200; s.timeout = 0.2
s.dtr = False; s.rts = False
s.open()
s.rts = True; time.sleep(0.15); s.rts = False; time.sleep(3.5)  # wake the board

def read_line(deadline):
    buf = b""
    while time.time() < deadline:
        ch = s.read(1)
        if not ch: continue
        if ch == b"\n": return buf.decode(errors="replace").rstrip("\r")
        buf += ch
    return None

for n, c in enumerate(cmds):
    s.reset_input_buffer()
    s.write((c + "\n").encode())
    deadline = time.time() + 20
    rows, w, h = [], 0, 0
    while True:
        line = read_line(deadline)
        if line is None: print("timeout on", c); break
        if line.startswith("SHOT "): _, w, h = line.split(); w, h = int(w), int(h); continue
        if line == "END": break
        if w and len(line) == ((w + 7) // 8) * 2: rows.append(bytes.fromhex(line)); continue
        if line.strip(): print(line)
    if len(rows) != h or not h: continue
    im = Image.frombytes("1", (w, h), b"".join(rows))
    # Canvas bit 1 = white on this board (palette index 1); keep as is, check visually.
    im = im.convert("RGB").resize((w * 3, h * 3), Image.NEAREST)
    im = ImageOps.expand(im, border=3, fill=(228, 0, 43))
    out = f"{prefix}{n}.png"; im.save(out); print("saved", out, "for", c)
