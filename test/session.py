"""Drive the console over serial: send commands, print what comes back.

    python test/session.py COM7 "status" "selftest" "loot"
"""
import sys, time, serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM7"
cmds = sys.argv[2:] or ["status"]

s = serial.Serial(port, 115200, timeout=0.2)
s.setDTR(False); s.setRTS(True); time.sleep(0.15); s.setRTS(False)
time.sleep(3.0)
s.reset_input_buffer()

for c in cmds:
    s.write((c + "\n").encode())
    t0 = time.time(); buf = b""
    wait = 12.0 if c.startswith("selftest") else 2.5
    while time.time() - t0 < wait:
        buf += s.read(4096)
    print(f"--- {c}")
    print(buf.decode("utf-8", "replace").replace("\r", "").strip())
s.close()
