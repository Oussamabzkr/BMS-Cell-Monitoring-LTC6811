#!/usr/bin/env python3
"""A11 Definition-of-Done check. Run from the repository root:  python3 tools/check_evidence.py
Fails if evidence files are missing or the README still has unfilled [X] placeholders."""
import os, re, sys

REQUIRED = {
    "README.md": "project README",
    "docs/traceability.md": "traceability matrix (from tests/fi_core.py)",
    "docs/measurements_A10.md": "timing results table",
    "dbc/bms.dbc": "CAN database",
    "evidence/fault_injection_results.csv": "fault injection run log",
    "evidence/spi_frame_decoded.png": "logic analyzer screenshot, decoded SPI frame (mode 3)",
    "evidence/pec15_unit_test.log": "PEC15 unit test log incl. corrupted frame",
    "evidence/soc_error_plot.png": "Simulink SOC error plot",
    "evidence/read_cycle_capture.csv": "logic analyzer export of the read-cycle marker",
    "evidence/demo.mp4": "demo video (any common video extension is accepted)",
}
bad = 0
for path, why in REQUIRED.items():
    ok = os.path.exists(path)
    if not ok and path.endswith(".mp4"):
        ok = any(os.path.exists(f"evidence/demo{e}") for e in (".mov", ".mkv", ".webm", ".mp4"))
    print(("OK      " if ok else "MISSING ") + f"{path:42s} {why}"); bad += 0 if ok else 1

for path in ("README.md", "docs/measurements_A10.md"):
    if os.path.exists(path):
        txt = open(path, encoding="utf-8").read()
        n = len(re.findall(r"\[X\]", txt))
        empty = len(re.findall(r"^\|.*\|\s*\|\s*\|", txt, re.M)) if path.endswith("A10.md") else 0
        if n: print(f"PLACEHOLDER {path}: {n} x [X] still to fill"); bad += 1
        if empty: print(f"EMPTY CELLS {path}: {empty} table rows still have blank cells"); bad += 1

if os.path.exists("docs/traceability.md"):
    t = open("docs/traceability.md", encoding="utf-8").read()
    if "FAKE" in t: print("TRACEABILITY comes from the FAKE harness run: rerun with --port on the hardware"); bad += 1
    if "NOT COVERED" in t: print("TRACEABILITY has uncovered requirements (A-REQ-06/07?)"); bad += 1
    if "**FAIL**" in t: print("TRACEABILITY contains failing tests"); bad += 1

print("\nDefinition of Done:", "REACHED" if not bad else f"NOT YET ({bad} open items)")
sys.exit(1 if bad else 0)
