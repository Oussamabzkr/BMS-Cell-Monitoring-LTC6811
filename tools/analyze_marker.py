#!/usr/bin/env python3
"""A10: statistics of a logic-analyzer marker channel exported as CSV (PulseView or Saleae style).

  python3 tools/analyze_marker.py capture.csv --col 1            # PC0 read-cycle marker in column 1
  python3 tools/analyze_marker.py capture.csv --col 1 --time-col 0

Reports for the HIGH pulses (read cycle duration) and for the rising-edge period (cycle time):
count, min, average, max. The file may be in seconds (default) or give --scale 1e-9 for ns."""
import argparse, csv, sys

def load(path, tcol, col, scale):
    pts = []
    with open(path, newline="") as f:
        for row in csv.reader(f):
            try:
                t = float(row[tcol]) * scale
                v = int(float(row[col]))
            except (ValueError, IndexError):
                continue                       # header or comment line
            pts.append((t, 1 if v else 0))
    return pts

def stats(vals):
    return (len(vals), min(vals), sum(vals) / len(vals), max(vals)) if vals else (0, 0, 0, 0)

def analyze(pts):
    rises, widths, last_rise = [], [], None
    prev = None
    for t, v in pts:
        if prev is not None and v != prev:
            if v == 1: rises.append(t); last_rise = t
            elif last_rise is not None: widths.append(t - last_rise); last_rise = None
        prev = v
    periods = [b - a for a, b in zip(rises, rises[1:])]
    return widths, periods

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("csv"); ap.add_argument("--col", type=int, default=1)
    ap.add_argument("--time-col", type=int, default=0); ap.add_argument("--scale", type=float, default=1.0)
    a = ap.parse_args()
    pts = load(a.csv, a.time_col, a.col, a.scale)
    if len(pts) < 3: sys.exit("no numeric samples found: check --col / --time-col")
    w, p = analyze(pts)
    for name, vals in (("pulse width (read cycle)", w), ("rising-edge period (cycle time)", p)):
        n, lo, avg, hi = stats(vals)
        print(f"{name}: n={n} min={lo*1e3:.3f} ms avg={avg*1e3:.3f} ms max={hi*1e3:.3f} ms")
