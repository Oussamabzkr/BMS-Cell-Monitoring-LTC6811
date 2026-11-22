"""Tiny DBC reader/encoder for little-endian unsigned signals (all that bms.dbc uses).
No dependencies, so the fault-injection tests run anywhere. cantools stays the reference decoder
in tools/decode_can.py; tools/check_dbc.py cross-checks this file against the C packer."""
import re

def load_dbc(path):
    msgs, cur = {}, None
    for line in open(path):
        m = re.match(r'BO_ (\d+) (\w+): (\d+)', line)
        if m:
            cur = int(m.group(1))
            msgs[cur] = {"id": cur, "name": m.group(2), "dlc": int(m.group(3)), "sigs": {}}
            continue
        s = re.match(r'\s+SG_ (\w+) : (\d+)\|(\d+)@1\+ \(([-\d.]+),([-\d.]+)\)', line)
        if s and cur is not None:
            msgs[cur]["sigs"][s.group(1)] = (int(s.group(2)), int(s.group(3)), float(s.group(4)), float(s.group(5)))
    return msgs

def decode(msg, data):
    raw = int.from_bytes(bytes(data), "little")
    return {n: ((raw >> st) & ((1 << ln) - 1)) * fac + off for n, (st, ln, fac, off) in msg["sigs"].items()}

def encode(msg, values):
    raw = 0
    for n, v in values.items():
        st, ln, fac, off = msg["sigs"][n]
        r = int(round((v - off) / fac))
        if not 0 <= r < (1 << ln):
            raise ValueError(f"{n}={v} out of range")
        raw |= r << st
    return list(raw.to_bytes(msg["dlc"], "little"))

def by_name(msgs):
    return {m["name"]: m for m in msgs.values()}
