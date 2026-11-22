#!/usr/bin/env python3
"""Dependency-free cross-check: decode the frames produced by the C packer with the
signal definitions found in bms.dbc, and compare with the values the C test used.
(The real PC decoding with cantools is in decode_can.py.)"""
import re, sys

def load_dbc(path):
    msgs, cur = {}, None
    for line in open(path):
        m = re.match(r'BO_ (\d+) (\w+): (\d+)', line)
        if m:
            cur = int(m.group(1)); msgs[cur] = {"name": m.group(2), "sigs": {}}; continue
        s = re.match(r'\s+SG_ (\w+) : (\d+)\|(\d+)@1\+ \(([-\d.]+),([-\d.]+)\)', line)
        if s and cur is not None:
            msgs[cur]["sigs"][s.group(1)] = (int(s.group(2)), int(s.group(3)), float(s.group(4)), float(s.group(5)))
    return msgs

def decode(msg, data):
    raw = int.from_bytes(bytes(data), "little")
    out = {}
    for n, (start, ln, fac, off) in msg["sigs"].items():
        out[n] = ((raw >> start) & ((1 << ln) - 1)) * fac + off
    return out

msgs = load_dbc(sys.argv[1])
got = {}
for line in open(sys.argv[2]):
    p = line.split(); got[int(p[0], 16)] = decode(msgs[int(p[0], 16)], [int(x, 16) for x in p[1:]])

exp = {"AliveCounter": 11, "Fault_OV": 1, "Fault_CommLoss": 1, "Fault_UV": 0, "Fault_OT": 0,
       "Fault_OpenWire": 0, "SOC": 55.5, "CellMin": 2950, "CellMax": 4210}
for i in range(1, 13):
    exp[f"Bal_C{i}"] = 1 if i in (1, 3, 10, 12) else 0
bad = 0
for k, v in exp.items():
    if got[0x200][k] != v:
        print(f"MISMATCH {k}: dbc decode {got[0x200][k]} expected {v}"); bad += 1
volt = [3500 + i * 10 for i in range(12)]; volt[5] = 4210; volt[2] = 2950
for c in range(12):
    g = 0x201 + c // 4
    if got[g][f"Cell{c+1:02d}"] != volt[c]:
        print(f"MISMATCH Cell{c+1:02d}"); bad += 1
print("DBC cross-check:", "PASS" if not bad else f"{bad} mismatches")
sys.exit(1 if bad else 0)
