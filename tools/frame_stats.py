#!/usr/bin/env python3
"""Summarise FRAME_LOG CSVs for requirement QA-1 (frame-time performance).

Usage:  python tools/frame_stats.py perf/run1.csv perf/run2.csv perf/run3.csv
        [--skip SECONDS]   drop the start of each run (loading + 4.5 s intro), default 5
        [--budget MS]      frame budget for the target, default 16.7 (60 FPS)
        [--target-ci MS]   estimate how many runs give a 95% CI half-width <= MS on p95
        [--spikes N]       list the N slowest frames with their per-pass breakdown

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


def load(path, skip_s):
    with open(path, newline="") as f:
        return [r for r in csv.DictReader(f) if float(r["time_s"]) >= skip_s]


def runs_needed(sd, half_width):
    """Smallest n with t(n-1) * sd / sqrt(n) <= half_width (iterating, as t depends on n)."""
    for n in range(2, 1000):
        if t95(n - 1) * sd / math.sqrt(n) <= half_width:
            return n
    return None


def summarise(path, skip_s, budget):
    rows = load(path, skip_s)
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
    ap.add_argument("--target-ci", type=float, default=None)
    ap.add_argument("--spikes", type=int, default=0)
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
    if a.target_ci and len(runs) >= 2:
        for key in ("mean", "p95"):
            sd = st.stdev([r[key] for r in runs])
            n = runs_needed(sd, a.target_ci)
            print(f"runs needed for 95% CI +/- {a.target_ci} ms on {key} (sd between runs "
                  f"{sd:.2f} ms): {n}  (have {len(runs)})")

    if a.spikes:
        sections = None
        worstf = []
        for path in a.csv:
            for r in load(path, a.skip):
                sections = sections or [k for k in r if k.endswith("_ms") and k != "frame_ms"]
                worstf.append((float(r["frame_ms"]), path, r))
        worstf.sort(key=lambda x: -x[0])
        print(f"\n{a.spikes} slowest frames (ms):")
        print(f"{'run':16} {'frame':>7} {'t_s':>7} {'total':>7}  " + " ".join(f"{c[:-3]:>9}" for c in sections)
              + f" {'unaccounted':>11}")
        for ms, path, r in worstf[: a.spikes]:
            parts = [float(r[c]) for c in sections]
            print(f"{path[-16:]:16} {r['frame']:>7} {float(r['time_s']):7.1f} {ms:7.2f}  "
                  + " ".join(f"{v:9.3f}" for v in parts) + f" {ms - sum(parts):11.2f}")

    worst = max(r["p95"] for r in runs)
    ok = all(r["mean"] <= a.budget and r["p95"] <= a.budget for r in runs)
    print(f"\nQA-1 target (mean and p95 <= {a.budget} ms in every run): "
          f"{'MET' if ok else 'NOT MET'}  (worst p95 {worst:.2f} ms)")


if __name__ == "__main__":
    main()
