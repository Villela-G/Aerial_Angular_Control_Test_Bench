#!/usr/bin/env python3
"""
@file bench_log.py
@author Guilherme Villela (villela.guilherme@usp.br)
@brief Save the bench telemetry (USART2 over the ST-LINK VCP) to disk: one run = one .raw, one .csv, one .json.

Reads the text lines the firmware streams (ADR-0009). PID run: C (encoder
calibration, ADR-0011: nominal scale, measured stop angle), H (run header), one line per 10 ms tick
"<mode>,tick,angle,error,P,I,D,u". Acquisition run: HA (driven motor), one line
per tick "AA,tick,step,action,adc,hall_r,hall_l". Both end with
"stop,<dropped>". Each line is stamped with the host time, the data lines are
decoded into a CSV, the headers and the calibration go to a JSON beside it,
and tick gaps are counted live and checked against the firmware's own drop
counter. For an acquisition run the report lists, per step, the mean ADC and
the RPM of the driven motor on the plateau (Hall counts over a window, divided
by the counts per revolution). --plot draws a run, --compare overlays several
PID runs, --from-file re-parses a raw capture without a board.

Usage:
  bench_log.py --port /dev/ttyACM0 [--baud 115200] [--out data] [--plot]
  bench_log.py --from-file capture.raw [--out data] [--plot]
  bench_log.py --compare data/a.csv data/b.csv [data/c.csv ...]
  [--cpr 28] [--rpm-window 10]   counts per revolution, RPM window in ticks

Only pyserial is required for the live capture; matplotlib only for --plot and
--compare.
@version 0.2
@date 2026-10-01

@copyright Copyright (c) 2026
"""
import argparse
import csv
import json
import sys
import time
from datetime import datetime
from pathlib import Path

TICK_MS = 10
H_FIELDS = ("tag", "kp_x1000", "ki_x1000", "kd_x1000", "ts_ms", "dpc_x10000", "base", "max", "setpoint_x10")
DATA_COLUMNS = ("host_ms", "mode", "tick", "angle_deg", "error_deg", "p", "i", "d", "u")
ACQ_COLUMNS = ("host_ms", "tick", "step", "action_permil", "adc_raw", "hall_r", "hall_l")
CPR_DEFAULT = 28          # A2212 12N14P: 7 pole pairs x 4 quadrature edges (MOTOR_HALL_CPR)
RPM_WINDOW_DEFAULT = 10   # ticks, 100 ms: one count is about 21 RPM
ACQ_STEP_TICKS = 210      # 2 s on the action + 100 ms pause (ACQ_STEP_TICKS in main.c)
PLATEAU_TICKS = (100, 200)  # ticks of each step averaged in the report: the second half of the 2 s


class RunParser:
    """Decode the firmware lines of one run and keep what the files need."""

    def __init__(self):
        self.meta = {"header": None, "calibration": None, "acq_header": None, "stop_dropped": None,
                     "lines": 0, "data_lines": 0, "bad_lines": 0, "gaps": []}
        self.rows = []
        self.acq_rows = []
        self._last_tick = None

    def _check_tick(self, tick):
        if self._last_tick is not None and tick != self._last_tick + 1:
            self.meta["gaps"].append({"after_tick": self._last_tick, "next_tick": tick,
                                      "missing": tick - self._last_tick - 1})
        self._last_tick = tick

    def feed(self, line, host_ms):
        line = line.strip()
        if not line:
            return
        self.meta["lines"] += 1
        parts = line.split(",")
        key = parts[0]
        try:
            if key == "C" and len(parts) in (4, 5):
                # 5 fields since ADR-0011 (stop angle x100); 4 in captures fitted under ADR-0006
                c_neg, c_pos, dpc = (int(p) for p in parts[1:4])
                cal = {"c_neg": c_neg, "c_pos": c_pos, "dpc_x10000": dpc, "deg_per_count": dpc / 10000.0}
                if len(parts) == 5:
                    cal["stop_x100"] = int(parts[4])
                    cal["stop_deg"] = cal["stop_x100"] / 100.0
                self.meta["calibration"] = cal
            elif key == "H" and len(parts) == 10:
                hdr = {"tag": parts[1]}
                for name, value in zip(H_FIELDS[1:], parts[2:]):
                    hdr[name] = int(value)
                hdr["kp"] = hdr["kp_x1000"] / 1000.0
                hdr["ki"] = hdr["ki_x1000"] / 1000.0
                hdr["kd"] = hdr["kd_x1000"] / 1000.0
                hdr["ts_s"] = hdr["ts_ms"] / 1000.0
                hdr["setpoint_deg"] = hdr["setpoint_x10"] / 10.0
                self.meta["header"] = hdr
            elif key == "HA" and len(parts) == 2 and parts[1] in ("R", "L"):
                self.meta["acq_header"] = {"motor": parts[1]}
            elif key == "stop" and len(parts) == 2:
                self.meta["stop_dropped"] = int(parts[1])
            elif key == "AA" and len(parts) == 7:
                tick, step, action, adc, hall_r, hall_l = (int(x) for x in parts[1:])
                self._check_tick(tick)
                self.acq_rows.append((host_ms, tick, step, action, adc, hall_r, hall_l))
                self.meta["data_lines"] += 1
            elif len(key) == 1 and len(parts) == 8:
                tick = int(parts[1])
                self._check_tick(tick)
                angle, error = int(parts[2]) / 10.0, int(parts[3]) / 10.0
                p, i, d, u = (int(x) for x in parts[4:])
                self.rows.append((host_ms, key, tick, angle, error, p, i, d, u))
                self.meta["data_lines"] += 1
            else:
                self.meta["bad_lines"] += 1
        except ValueError:
            self.meta["bad_lines"] += 1

    @property
    def missing(self):
        return sum(g["missing"] for g in self.meta["gaps"])

    @property
    def tag(self):
        if self.acq_rows or self.meta["acq_header"]:
            return "A" + (self.meta["acq_header"]["motor"] if self.meta["acq_header"] else "")
        if self.meta["header"]:
            return self.meta["header"]["tag"]
        return self.rows[0][1] if self.rows else "X"


def write_outputs(parser, raw_lines, out_dir, stamp):
    out_dir.mkdir(parents=True, exist_ok=True)
    base = out_dir / f"{stamp}_{parser.tag}"
    (base.with_suffix(".raw")).write_text("".join(raw_lines), encoding="utf-8")
    with open(base.with_suffix(".csv"), "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        if parser.acq_rows:
            w.writerow(ACQ_COLUMNS)
            w.writerows(parser.acq_rows)
        else:
            w.writerow(DATA_COLUMNS)
            w.writerows(parser.rows)
    meta = dict(parser.meta)
    meta["missing_from_gaps"] = parser.missing
    meta["consistent_with_stop"] = (meta["stop_dropped"] is None) or (meta["stop_dropped"] == parser.missing)
    meta["files"] = {"raw": base.with_suffix(".raw").name, "csv": base.with_suffix(".csv").name}
    (base.with_suffix(".json")).write_text(json.dumps(meta, indent=2), encoding="utf-8")
    return base


def rpm_from_counts(counts, window_ticks, cpr):
    """RPM at each tick from cumulative Hall counts: counts moved over the last
    window_ticks ticks, per second, per revolution, times 60. None for the first
    window_ticks ticks. The sign follows the counts; callers take abs()."""
    window_s = window_ticks * TICK_MS / 1000.0
    return [None if k < window_ticks else (counts[k] - counts[k - window_ticks]) / window_s / cpr * 60.0
            for k in range(len(counts))]


def step_summary(acq_rows, motor, cpr):
    """Per step: action, mean ADC and RPM of both motors over PLATEAU_TICKS of
    the step (the second half of the 2 s on that action). RPM is the count
    difference across the plateau, so its resolution is about 2 RPM."""
    by_step = {}
    for _, tick, step, action, adc, hall_r, hall_l in acq_rows:
        by_step.setdefault(step, []).append((tick, action, adc, hall_r, hall_l))
    out = []
    lo, hi = PLATEAU_TICKS
    for step in sorted(by_step):
        rows = by_step[step]
        first = (step - 1) * ACQ_STEP_TICKS
        plateau = [r for r in rows if lo <= r[0] - first < hi]
        if len(plateau) < 2:
            continue
        span_s = (plateau[-1][0] - plateau[0][0]) * TICK_MS / 1000.0
        rpm_r, rpm_l = (abs(plateau[-1][i] - plateau[0][i]) / span_s / cpr * 60.0 for i in (3, 4))
        out.append({"step": step, "action": plateau[0][1],
                    "adc_mean": sum(r[2] for r in plateau) / len(plateau),
                    "rpm_driven": rpm_r if motor != "L" else rpm_l,
                    "rpm_idle": rpm_l if motor != "L" else rpm_r})
    return out


def report(parser, base, cpr=CPR_DEFAULT):
    m = parser.meta
    hdr = m["header"]
    print(f"saved {base}.raw / .csv / .json")
    print(f"lines {m['lines']}  data {m['data_lines']}  bad {m['bad_lines']}")
    if parser.acq_rows:
        motor = m["acq_header"]["motor"] if m["acq_header"] else "?"
        last = parser.acq_rows[-1]
        print(f"acquisition, motor {motor}  ticks {len(parser.acq_rows)}  "
              f"hall_r {last[5]}  hall_l {last[6]}  (cpr {cpr})")
        print("step  action  adc_mean  rpm_driven  rpm_idle")
        for s in step_summary(parser.acq_rows, motor, cpr):
            print(f"{s['step']:4d}  {s['action']:6d}  {s['adc_mean']:8.1f}  {s['rpm_driven']:10.0f}  {s['rpm_idle']:8.0f}")
    elif hdr:
        print(f"form {hdr['tag']}  Kp {hdr['kp']}  Ki {hdr['ki']}  Kd {hdr['kd']}  Ts {hdr['ts_s']} s  "
              f"setpoint {hdr['setpoint_deg']} deg  base {hdr['base']}  max {hdr['max']}")
    else:
        print("no H line: the run was engaged before the logger started, or the firmware predates it")
    cal = m["calibration"]
    if cal:
        stops = f"  stops +-{cal['stop_deg']:.2f} deg" if "stop_deg" in cal else ""
        print(f"encoder {cal['deg_per_count']:.4f} deg/count{stops}")
    gaps = m["gaps"]
    print(f"tick gaps {len(gaps)}  missing lines {parser.missing}  firmware dropped {m['stop_dropped']}")
    if m["stop_dropped"] is not None and m["stop_dropped"] != parser.missing:
        print("  mismatch: lines lost on the host side (terminal, USB) or dropped silently")
    for g in gaps[:5]:
        print(f"  gap after tick {g['after_tick']}: {g['missing']} missing")


def capture(port, baud, out_dir, stamp, cpr=CPR_DEFAULT):
    try:
        import serial  # pyserial
    except ImportError:
        sys.exit("pyserial missing: pip install pyserial")
    parser = RunParser()
    raw = []
    t0 = None
    print(f"listening on {port} at {baud}; Ctrl-C or the firmware's stop line ends the run")
    with serial.Serial(port, baud, timeout=0.2) as ser:
        try:
            while True:
                chunk = ser.readline()
                if not chunk:
                    continue
                now = time.monotonic()
                if t0 is None:
                    t0 = now
                line = chunk.decode("ascii", errors="replace")
                raw.append(line)
                parser.feed(line, round((now - t0) * 1000.0, 1))
                if line.startswith("stop,"):
                    break
        except KeyboardInterrupt:
            print("\ninterrupted")
    base = write_outputs(parser, raw, out_dir, stamp)
    report(parser, base, cpr)
    return base


def from_file(path, out_dir, stamp, cpr=CPR_DEFAULT):
    parser = RunParser()
    raw = []
    tick_ms = 0
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines(keepends=True):
        raw.append(line)
        parser.feed(line, tick_ms)
        tick_ms += TICK_MS
    base = write_outputs(parser, raw, out_dir, stamp)
    report(parser, base, cpr)
    return base


def load_csv(path):
    with open(path, newline="", encoding="utf-8") as fh:
        rows = list(csv.DictReader(fh))
    t = [int(r["tick"]) * TICK_MS / 1000.0 for r in rows]
    return {"t": t, "angle": [float(r["angle_deg"]) for r in rows], "error": [float(r["error_deg"]) for r in rows],
            "u": [int(r["u"]) for r in rows], "p": [int(r["p"]) for r in rows],
            "i": [int(r["i"]) for r in rows], "d": [int(r["d"]) for r in rows],
            "mode": rows[0]["mode"] if rows else "?"}


def plot_acquisition(csv_path, cpr, window_ticks):
    """Three panels: action of the driven motor, raw ADC (load cell), RPM of both motors."""
    plt = _matplotlib()
    with open(csv_path, newline="", encoding="utf-8") as fh:
        rows = list(csv.DictReader(fh))
    t = [int(r["tick"]) * TICK_MS / 1000.0 for r in rows]
    fig, ax = plt.subplots(3, 1, sharex=True, figsize=(10, 7))
    ax[0].plot(t, [int(r["action_permil"]) for r in rows])
    ax[0].set_ylabel("action per mil")
    ax[1].plot(t, [int(r["adc_raw"]) for r in rows])
    ax[1].set_ylabel("ADC raw")
    for col, label in (("hall_r", "right"), ("hall_l", "left")):
        rpm = rpm_from_counts([int(r[col]) for r in rows], window_ticks, cpr)
        ax[2].plot(t, [abs(v) if v is not None else float("nan") for v in rpm], label=label)
    ax[2].set_ylabel(f"RPM ({window_ticks * TICK_MS} ms, cpr {cpr})")
    ax[2].set_xlabel("s")
    ax[2].legend()
    fig.suptitle(Path(csv_path).name)
    plt.show()


def plot_run(csv_path, cpr=CPR_DEFAULT, window_ticks=RPM_WINDOW_DEFAULT):
    with open(csv_path, newline="", encoding="utf-8") as fh:
        if "hall_r" in fh.readline():
            return plot_acquisition(csv_path, cpr, window_ticks)
    plt = _matplotlib()
    run = load_csv(csv_path)
    meta_path = Path(csv_path).with_suffix(".json")
    setpoint = None
    if meta_path.exists():
        hdr = json.loads(meta_path.read_text(encoding="utf-8")).get("header")
        if hdr:
            setpoint = hdr["setpoint_deg"]
    fig, ax = plt.subplots(3, 1, sharex=True, figsize=(10, 7))
    ax[0].plot(run["t"], run["angle"], label="angle")
    if setpoint is not None:
        ax[0].axhline(setpoint, ls="--", lw=1, label="setpoint")
    ax[0].set_ylabel("deg")
    ax[0].legend()
    ax[1].plot(run["t"], run["error"])
    ax[1].set_ylabel("error deg")
    ax[2].plot(run["t"], run["u"], label="u")
    for key in ("p", "i", "d"):
        ax[2].plot(run["t"], run[key], lw=0.8, label=key)
    ax[2].set_ylabel("per mil")
    ax[2].set_xlabel("s")
    ax[2].legend(ncol=4)
    fig.suptitle(f"{Path(csv_path).name}  form {run['mode']}")
    plt.show()


def compare_runs(paths):
    plt = _matplotlib()
    fig, ax = plt.subplots(2, 1, sharex=True, figsize=(10, 6))
    for path in paths:
        run = load_csv(path)
        label = f"{Path(path).stem} ({run['mode']})"
        ax[0].plot(run["t"], run["angle"], label=label)
        ax[1].plot(run["t"], run["u"], label=label)
    ax[0].set_ylabel("angle deg")
    ax[1].set_ylabel("u per mil")
    ax[1].set_xlabel("s")
    ax[0].legend()
    plt.show()


def _matplotlib():
    try:
        import matplotlib.pyplot as plt
    except ImportError:
        sys.exit("matplotlib missing: pip install matplotlib")
    return plt


def main(argv=None):
    ap = argparse.ArgumentParser(description="Save and inspect the bench telemetry.")
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--port", help="serial port of the ST-LINK VCP, e.g. /dev/ttyACM0 or COM4")
    src.add_argument("--from-file", help="re-parse a raw capture instead of a live port")
    src.add_argument("--compare", nargs="+", metavar="CSV", help="overlay angle and u of several runs")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out", default="data", help="output directory (default: data/)")
    ap.add_argument("--plot", action="store_true", help="plot the run after saving it")
    ap.add_argument("--cpr", type=int, default=CPR_DEFAULT, help="Hall counts per motor revolution (default 28)")
    ap.add_argument("--rpm-window", type=int, default=RPM_WINDOW_DEFAULT,
                    help="ticks of the RPM window in the plot (default 10 = 100 ms)")
    args = ap.parse_args(argv)
    if args.compare:
        compare_runs(args.compare)
        return 0
    stamp = datetime.now().strftime("%Y-%m-%d_%H%M%S")
    out_dir = Path(args.out)
    if args.from_file:
        base = from_file(args.from_file, out_dir, stamp, args.cpr)
    else:
        base = capture(args.port, args.baud, out_dir, stamp, args.cpr)
    if args.plot:
        plot_run(str(base.with_suffix(".csv")), args.cpr, args.rpm_window)
    return 0


if __name__ == "__main__":
    sys.exit(main())
