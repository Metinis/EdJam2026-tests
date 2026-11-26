#!/usr/bin/env python3
"""Summarise FRAME_LOG CSVs for requirement QA-1 (frame-time performance).

Usage:  python tools/frame_stats.py perf/run1.csv perf/run2.csv perf/run3.csv
        [--skip SECONDS]   drop the start of each run (loading + 4.5 s intro), default 5
        [--budget MS]      frame budget for the target, default 16.7 (60 FPS)

Per run: frames, mean, median, p95, p99, max frame time, and % of frames over budget.
Across runs: mean of the per-run means and p95s with a 95% confidence interval
(Student t, since only a handful of runs are taken).
"""
import argparse
import csv
import math
import statistics as st

# two-sided 95% Student t critical values by degrees of freedom
T95 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306,
       9: 2.262, 10: 2.228, 15: 2.131, 20: 2.086, 30: 2.042}


def t95(df):
    return T95.get(df) or T95[max(k for k in T95 if k <= df)]


def pct(sorted_vals, p):
    i = max(0, math.ceil(p / 100.0 * len(sorted_vals)) - 1)
    return sorted_vals[i]


def summarise(path, skip_s, budget):
    with open(path, newline="") as f:
        rows = [r for r in csv.DictReader(f) if float(r["time_s"]) >= skip_s]
    ms = sorted(float(r["frame_ms"]) for r in rows)
    if not ms:
        raise SystemExit(f"{path}: no frames after --skip {skip_s}s")
    dur = float(rows[-1]["time_s"]) - float(rows[0]["time_s"])
    return {
        "run": path, "frames": len(ms), "secs": dur, "mean": st.mean(ms),
        "median": st.median(ms), "p95": pct(ms, 95), "p99": pct(ms, 99), "max": ms[-1],
        "over": 100.0 * sum(m > budget for m in ms) / len(ms),
        "vsync": rows[-1].get("vsync", "?"),
    }


def ci(values):
    m = st.mean(values)
    if len(values) < 2:
        return m, float("nan")
    return m, t95(len(values) - 1) * st.stdev(values) / math.sqrt(len(values))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", nargs="+")
    ap.add_argument("--skip", type=float, default=5.0)
    ap.add_argument("--budget", type=float, default=16.7)
    a = ap.parse_args()

    runs = [summarise(p, a.skip, a.budget) for p in a.csv]
    hdr = f"{'run':24} {'frames':>7} {'secs':>6} {'mean':>7} {'median':>7} {'p95':>7} {'p99':>7} {'max':>7} {'>budget':>8} vsync"
    print(hdr)
    print("-" * len(hdr))
    for r in runs:
        print(f"{r['run'][-24:]:24} {r['frames']:7d} {r['secs']:6.1f} {r['mean']:7.2f} {r['median']:7.2f} "
              f"{r['p95']:7.2f} {r['p99']:7.2f} {r['max']:7.2f} {r['over']:7.2f}% {r['vsync']:>5}")

    for key in ("mean", "p95"):
        m, h = ci([r[key] for r in runs])
        print(f"\n{key} frame time over {len(runs)} runs: {m:.2f} ms  (95% CI +/- {h:.2f} ms)")
    worst = max(r["p95"] for r in runs)
    ok = all(r["mean"] <= a.budget and r["p95"] <= a.budget for r in runs)
    print(f"\nQA-1 target (mean and p95 <= {a.budget} ms in every run): "
          f"{'MET' if ok else 'NOT MET'}  (worst p95 {worst:.2f} ms)")


if __name__ == "__main__":
    main()
