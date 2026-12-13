"""Strict grammar check for the hashcat 22000 lines the board emits.
This is the same field layout hashcat parses, so a length or field mistake
shows up here before it wastes a capture.

    python test/check22000.py hashes.txt
"""
import sys

def hexok(s, n=None, even=True, minlen=0):
    if len(s) % 2 and even:
        return False
    if n is not None and len(s) != n:
        return False
    if len(s) < minlen:
        return False
    try:
        bytes.fromhex(s)
    except ValueError:
        return False
    return True

def check(line):
    f = line.strip().split("*")
    if len(f) != 9 or f[0] != "WPA":
        return "field count/prefix"
    if f[1] == "01":
        if not hexok(f[2], 32): return "pmkid"
        if not hexok(f[3], 12): return "ap mac"
        if not hexok(f[4], 12): return "sta mac"
        if not hexok(f[5], None, True, 2): return "essid"
        if f[6] or f[7] or f[8]: return "pmkid tail must be empty"
        return None
    if f[1] == "02":
        if not hexok(f[2], 32): return "mic"
        if not hexok(f[3], 12): return "ap mac"
        if not hexok(f[4], 12): return "sta mac"
        if not hexok(f[5], None, True, 2): return "essid"
        if not hexok(f[6], 64): return "anonce"
        if not hexok(f[7], None, True, 198): return "eapol"
        if not hexok(f[8], 2): return "message pair"
        return None
    return "unknown type " + f[1]

path = sys.argv[1] if len(sys.argv) > 1 else "hashes.txt"
bad = good = 0
for i, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
    line = line.strip()
    if not line:
        continue
    err = check(line)
    if err:
        bad += 1
        print(f"  line {i}: FAIL {err}")
    else:
        good += 1
        print(f"  line {i}: PASS type {line[:7]}")
print(f"\n{good} valid, {bad} invalid")
sys.exit(0 if bad == 0 else 1)
