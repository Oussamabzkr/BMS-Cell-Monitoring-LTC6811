"""A9 fault-injection core. Pure Python, no third-party packages (python-can only for the real bus).

  Target        : sends control frames, decodes BMS frames, measures detection latency
  FakeBus       : virtual-time model of the system, written from the requirements.
                  It only proves the TEST HARNESS works. It is NOT evidence about your firmware.
  RealBus       : python-can 'slcan' on the Blue Pill gateway (hardware run).
  SCENARIOS     : one entry per injected fault; run_all() returns results; write_reports() makes
                  docs/traceability.md and evidence/fault_injection_results.csv.
"""
import csv, os, re, subprocess, sys, time, datetime
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
import dbc_lite

DBC = os.path.join(os.path.dirname(__file__), "..", "dbc", "bms.dbc")
PROFILE_H = os.path.join(os.path.dirname(__file__), "cell_profile_table.h")

CYCLE_S = 0.100
DETECT_MAX_S = 1.0      # 3 debounce cycles = 0.3 s, plus serial latency and scheduling margin
PERIOD_TOL_S = 0.020    # tolerance on the average period seen through the serial gateway
HOLD_BASE = 3           # profile step with no fault and a balancing pattern

REQUIREMENTS = {
    "A-REQ-01": "Over-voltage (>= 4200 mV) and under-voltage (<= 3000 mV) detected after 3 cycles",
    "A-REQ-02": "Over-temperature (aux channel >= 4000 mV) detected after 3 cycles",
    "A-REQ-03": "Open wire (cell reading >= 6000 mV) detected after 3 cycles, not reported as over-voltage",
    "A-REQ-04": "Communication loss (bad PEC or no answer) detected after 3 cycles",
    "A-REQ-05": "Passive balancing: cell above 3800 mV and more than 50 mV above the minimum",
    "A-REQ-06": "(text from your requirements table - no test yet)",
    "A-REQ-07": "(text from your requirements table - no test yet)",
    "A-CAN-01": "BMS_Status and cell frames carry the measured cell voltages (mV)",
    "A-CAN-02": "BMS_Status published every 100 ms with an alive counter that increments modulo 16",
    "A-CAN-03": "Faults are latched on CAN until a clear command is received",
}
FAULT_BITS = ["Fault_OV", "Fault_UV", "Fault_OT", "Fault_OpenWire", "Fault_CommLoss"]

def load_profile(path=PROFILE_H):
    txt = open(path).read()
    rows = re.findall(r'\{\s*((?:\d+\s*,\s*){11}\d+)\s*\}', txt)
    return [[int(x) for x in r.split(",")] for r in rows]

# ----------------------------------------------------------------------------- buses
class RealBus:
    def __init__(self, port, baud=115200):
        import can
        self._can = can
        self.bus = can.Bus(interface="slcan", channel=port, ttyBaudrate=baud, bitrate=500000)
    def now(self): return time.monotonic()
    def send(self, can_id, data):
        self.bus.send(self._can.Message(arbitration_id=can_id, data=bytes(data), is_extended_id=False))
    def recv(self, timeout):
        m = self.bus.recv(timeout)
        return None if m is None else (m.arbitration_id, list(m.data))
    def close(self): self.bus.shutdown()

class FakeBus:
    """Virtual time. Rules come from REQUIREMENTS, not from the C code."""
    def __init__(self, profile):
        self.profile, self.t = profile, 0.0
        self.q, self.next_cycle = [], CYCLE_S
        self.mode, self.hold = 0, 255
        self.alive = 0
        self._reset_state()
        self.cells = list(profile[0]); self.cells = [c // 10 for c in self.cells]
    def _reset_state(self):
        self.flags, self.comm = 0, 0
        self.deb = {"ov": [0]*12, "uv": [0]*12, "ow": [0]*12, "ot": 0}
        self.bal = 0
    def now(self): return self.t
    def close(self): pass
    def send(self, can_id, data):
        if can_id == 0x7F0:
            self.mode = data[0]
            if len(data) > 1: self.hold = data[1]
        elif can_id == 0x7F1 and data and data[0] == 0xA5:
            self._reset_state()
    def _cycle(self, ts):
        step = self.hold if self.hold < len(self.profile) else 0
        raw = list(self.profile[step]); aux = 25000
        if self.mode == 2: raw[3] = 36000
        if self.mode == 3: raw[3] = 0xFFFF
        if self.mode == 6: raw[0] = 43000
        if self.mode == 5: aux = 42000
        mv = [r // 10 for r in raw]
        if self.mode in (1, 4):
            self.comm += 1
            if self.comm >= 3: self.flags |= 0x10
        else:
            self.comm = 0
            self.cells = mv
            for i, v in enumerate(mv):
                self.deb["ow"][i] = self.deb["ow"][i] + 1 if v >= 6000 else 0
                self.deb["ov"][i] = self.deb["ov"][i] + 1 if 4200 <= v < 6000 else 0
                self.deb["uv"][i] = self.deb["uv"][i] + 1 if v <= 3000 else 0
                if self.deb["ow"][i] >= 3: self.flags |= 0x08
                if self.deb["ov"][i] >= 3: self.flags |= 0x01
                if self.deb["uv"][i] >= 3: self.flags |= 0x02
            self.deb["ot"] = self.deb["ot"] + 1 if aux // 10 >= 4000 else 0
            if self.deb["ot"] >= 3: self.flags |= 0x04
            mn = min(mv)
            self.bal = sum(1 << i for i, v in enumerate(mv) if v > 3800 and v > mn + 50)
        self.alive = (self.alive + 1) & 0xF
        c = self.cells
        st = [(self.alive & 0xF) | (((self.bal >> 8) & 0xF) << 4), self.flags, 0,
              min(c) & 0xFF, min(c) >> 8, max(c) & 0xFF, max(c) >> 8, self.bal & 0xFF]
        self.q.append((ts, 0x200, st))
        for g in range(3):
            d = []
            for i in range(4): d += [c[g*4+i] & 0xFF, c[g*4+i] >> 8]
            self.q.append((ts + 0.002 * (g + 1), 0x201 + g, d))
    def recv(self, timeout):
        end = self.t + timeout
        while True:
            if self.q and self.q[0][0] <= end:
                ts, i, d = self.q.pop(0); self.t = max(self.t, ts); return (i, d)
            if self.next_cycle <= end:
                self._cycle(self.next_cycle); self.next_cycle += CYCLE_S; continue
            self.t = end
            return None

# ----------------------------------------------------------------------------- target
class Target:
    def __init__(self, bus, dbc_path=DBC, profile=None):
        self.bus = bus
        self.msgs = dbc_lite.load_dbc(dbc_path)
        self.named = dbc_lite.by_name(self.msgs)
        self.profile = profile or load_profile()
        self.status, self.cells, self.log = None, {}, []   # log: (t, name, signals)
    def send(self, name, **vals):
        m = self.named[name]
        self.bus.send(m["id"], dbc_lite.encode(m, vals))
    def pump(self, duration):
        end = self.bus.now() + duration
        while self.bus.now() < end:
            r = self.bus.recv(min(0.05, max(0.001, end - self.bus.now())))
            if r is None: continue
            cid, data = r
            m = self.msgs.get(cid)
            if not m or len(data) != m["dlc"]: continue
            sig = dbc_lite.decode(m, data)
            t = self.bus.now()
            self.log.append((t, m["name"], sig))
            if m["name"] == "BMS_Status": self.status = sig
            elif m["name"].startswith("BMS_Cells"): self.cells.update(sig)
    def wait_for(self, cond, timeout):
        """Returns elapsed seconds from now until cond(status) is true, or None."""
        t0 = self.bus.now()
        while self.bus.now() - t0 < timeout:
            self.pump(0.02)
            if self.status is not None and cond(self.status): return self.bus.now() - t0
        return None
    def reset(self, hold=HOLD_BASE):
        self.send("AFE_Control", AFE_FaultMode=0, AFE_ProfileHold=hold)
        self.pump(0.5)
        self.send("BMS_Control", BMS_ClearKey=0xA5)
        self.pump(0.6)
        self.status = None
        self.pump(0.3)
        if self.status is None: raise RuntimeError("no BMS_Status frames: gateway, wiring or bit rate")
        bad = [b for b in FAULT_BITS if self.status[b]]
        if bad: raise RuntimeError(f"faults still set after clear: {bad}")
    def inject(self, mode=0, hold=None):
        self.send("AFE_Control", AFE_FaultMode=mode, AFE_ProfileHold=HOLD_BASE if hold is None else hold)   # stay frozen: a running profile drifts to OV/UV steps

# ----------------------------------------------------------------------------- scenarios
class Result:
    def __init__(self, name, req, passed, detail, latency=None):
        self.name, self.req, self.passed, self.detail, self.latency = name, req, passed, detail, latency

def _detect(t, name, req, mode, bit, hold=None, forbid=()):
    t.reset()
    t.inject(mode, hold)
    lat = t.wait_for(lambda s: s[bit] == 1, DETECT_MAX_S)
    if lat is None: return Result(name, req, False, f"{bit} not seen within {DETECT_MAX_S} s")
    t.pump(0.3)
    for f in forbid:
        if t.status[f]: return Result(name, req, False, f"{f} must not be set", lat)
    return Result(name, req, True, f"{bit} after {lat*1000:.0f} ms (includes serial latency)", lat)

def sc_baseline(t):
    t.reset(); t.log.clear(); t.pump(1.5)
    s = t.status
    if any(s[b] for b in FAULT_BITS): return Result("baseline_no_fault", "A-REQ-01", False, "fault set with healthy AFE")
    return Result("baseline_no_fault", "A-REQ-01", True, "no fault bit with healthy AFE")

def sc_cells(t):
    t.reset(); t.pump(0.5)
    exp = [v // 10 for v in t.profile[HOLD_BASE]]
    got = [int(t.cells[f"Cell{i+1:02d}"]) for i in range(12)]
    bad = [i + 1 for i in range(12) if got[i] != exp[i]]
    return Result("cell_voltages_match_profile", "A-CAN-01", not bad, "all 12 cells equal the simulator table" if not bad else f"cells differ: {bad}")

def sc_period(t):
    t.reset(); t.log.clear(); t.pump(3.0)
    st = [(ts, s["AliveCounter"]) for ts, n, s in t.log if n == "BMS_Status"]
    if len(st) < 20: return Result("status_period_and_alive", "A-CAN-02", False, f"only {len(st)} frames in 3 s")
    jumps = sum(1 for a, b in zip(st, st[1:]) if b[1] != (a[1] + 1) % 16)
    per = [b[0] - a[0] for a, b in zip(st, st[1:])]
    avg = sum(per) / len(per)
    ok = jumps == 0 and abs(avg - CYCLE_S) <= PERIOD_TOL_S
    return Result("status_period_and_alive", "A-CAN-02", ok,
                  f"{len(st)} frames, alive jumps {jumps}, period min/avg/max = {min(per)*1000:.0f}/{avg*1000:.0f}/{max(per)*1000:.0f} ms (serial)")

def sc_ov(t):   return _detect(t, "inject_overvoltage", "A-REQ-01", 6, "Fault_OV")
def sc_uv(t):   return _detect(t, "inject_undervoltage_step9", "A-REQ-01", 0, "Fault_UV", hold=9)
def sc_ot(t):   return _detect(t, "inject_overtemperature", "A-REQ-02", 5, "Fault_OT")
def sc_ow(t):   return _detect(t, "inject_open_wire", "A-REQ-03", 3, "Fault_OpenWire", forbid=("Fault_OV",))
def sc_pec(t):  return _detect(t, "inject_bad_pec", "A-REQ-04", 1, "Fault_CommLoss")
def sc_sil(t):  return _detect(t, "inject_silence", "A-REQ-04", 4, "Fault_CommLoss")

def sc_bal(t):
    t.reset(); t.pump(0.5)
    mv = [v // 10 for v in t.profile[HOLD_BASE]]; mn = min(mv)
    exp = sum(1 << i for i, v in enumerate(mv) if v > 3800 and v > mn + 50)
    s = t.status
    got = sum(int(s[f"Bal_C{i+1}"]) << i for i in range(12))
    return Result("balancing_mask", "A-REQ-05", got == exp, f"mask 0x{got:03X}, expected 0x{exp:03X}")

def sc_latch(t):
    t.reset(); t.inject(6)
    if t.wait_for(lambda s: s["Fault_OV"] == 1, DETECT_MAX_S) is None:
        return Result("fault_latched_until_clear", "A-CAN-03", False, "OV not raised")
    t.inject(0); t.pump(0.8)
    if not t.status["Fault_OV"]: return Result("fault_latched_until_clear", "A-CAN-03", False, "flag dropped without a clear command")
    t.send("BMS_Control", BMS_ClearKey=0xA5); t.pump(0.6)
    if any(t.status[b] for b in FAULT_BITS): return Result("fault_latched_until_clear", "A-CAN-03", False, "flags remain after clear")
    return Result("fault_latched_until_clear", "A-CAN-03", True, "latched, cleared by 0x7F1 key 0xA5")

def sc_stuck(t):
    """Documents a GAP: there is no stuck-cell fault bit. The test records what IS observable."""
    t.reset(hold=3); t.inject(2, 3); t.pump(0.5)
    a = int(t.cells["Cell04"]); c1a = int(t.cells["Cell01"])
    t.inject(2, 6); t.pump(0.6)
    b = int(t.cells["Cell04"]); c1b = int(t.cells["Cell01"])
    flagged = any(t.status[x] for x in FAULT_BITS)
    ok = (a == b == 3600) and (c1a != c1b)
    return Result("stuck_cell_observable_no_flag", "A-GAP-STUCK", ok,
                  f"Cell04 {a}->{b} mV while Cell01 {c1a}->{c1b} mV; fault bit raised: {flagged}. "
                  "No stuck-cell detection in the BMS yet (known gap).")

SCENARIOS = [sc_baseline, sc_cells, sc_period, sc_ov, sc_uv, sc_ot, sc_ow, sc_pec, sc_sil, sc_bal, sc_latch, sc_stuck]

def run_all(t):
    out = []
    for fn in SCENARIOS:
        try: out.append(fn(t))
        except Exception as e: out.append(Result(fn.__name__, "?", False, f"EXCEPTION: {e}"))
    return out

def _commit():
    try: return subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], stderr=subprocess.DEVNULL).decode().strip()
    except Exception: return "no-git"

def write_reports(results, mode, md_path="docs/traceability.md", csv_path="evidence/fault_injection_results.csv"):
    os.makedirs(os.path.dirname(md_path) or ".", exist_ok=True)
    os.makedirs(os.path.dirname(csv_path) or ".", exist_ok=True)
    when = datetime.datetime.now().isoformat(timespec="seconds")
    with open(csv_path, "w", newline="") as f:
        w = csv.writer(f); w.writerow(["scenario", "requirement", "passed", "latency_s", "detail", "mode", "when", "commit"])
        for r in results:
            w.writerow([r.name, r.req, int(r.passed), "" if r.latency is None else f"{r.latency:.3f}", r.detail, mode, when, _commit()])
    with open(md_path, "w") as f:
        f.write(f"# Traceability: requirement - test - result\n\nRun: {when}, commit {_commit()}, target: **{mode}**\n\n")
        if mode.startswith("FAKE"):
            f.write("> SIMULATED HARNESS RUN. This checks the test code only. It is not a result on your boards.\n\n")
        f.write("| Requirement | Text | Test(s) | Result |\n|---|---|---|---|\n")
        ids = list(REQUIREMENTS) + sorted({r.req for r in results if r.req not in REQUIREMENTS})
        for rid in ids:
            rs = [r for r in results if r.req == rid]
            txt = REQUIREMENTS.get(rid, "(gap documented by a test)")
            if not rs: f.write(f"| {rid} | {txt} | - | **NOT COVERED** |\n")
            else: f.write(f"| {rid} | {txt} | {', '.join(r.name for r in rs)} | {'PASS' if all(r.passed for r in rs) else '**FAIL**'} |\n")
        f.write("\n## Details\n\n| Test | Pass | Detail |\n|---|---|---|\n")
        for r in results: f.write(f"| {r.name} | {'yes' if r.passed else 'NO'} | {r.detail} |\n")

if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description="A9 fault injection: python3 tests/fi_core.py --fake | --port COM5")
    ap.add_argument("--port"); ap.add_argument("--fake", action="store_true"); ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out-dir", default=".")
    a = ap.parse_args()
    prof = load_profile()
    if a.port: bus, mode = RealBus(a.port, a.baud), f"HARDWARE {a.port}"
    elif a.fake: bus, mode = FakeBus(prof), "FAKE harness (no hardware)"
    else: sys.exit("give --port COMx or --fake")
    tg = Target(bus, profile=prof)
    res = run_all(tg)
    write_reports(res, mode, os.path.join(a.out_dir, "docs/traceability.md"), os.path.join(a.out_dir, "evidence/fault_injection_results.csv"))
    for r in res: print(("PASS " if r.passed else "FAIL ") + f"{r.name:34s} {r.req:12s} {r.detail}")
    bus.close()
    sys.exit(0 if all(r.passed for r in res) else 1)
