#!/usr/bin/env python3
"""Summarize one run; censored requests never enter RTT percentiles."""
import argparse, csv, json, math
from collections import Counter
from pathlib import Path


def percentile(values, p):
    if not values:
        return None
    # Nearest-rank empirical quantile; explicitly no interpolation of timeouts.
    return sorted(values)[max(0, math.ceil(p * len(values)) - 1)]


def summarize(directory):
    d = Path(directory)
    meta = json.loads((d / "run.json").read_text())
    with (d / "attempts.csv").open() as f:
        rows = list(csv.DictReader(f))
    with (d / "events.csv").open() as f:
        events = list(csv.DictReader(f))
    phases = {}
    for phase in ("warmup", "measure"):
        selected = [r for r in rows if r["phase"] == phase]
        seqs = {r["seq"] for r in selected}
        rtts = [int(r["rtt_ns"]) for r in selected if r["status"] == "received"]
        states = Counter(r["status"] for r in selected)
        errors = Counter(e["kind"] for e in events if e["seq"] in seqs)
        sent = [int(r["sent_ns"]) for r in selected]
        rate = (
            (len(sent) - 1) * 1e9 / (sent[-1] - sent[0])
            if len(sent) > 1 and sent[-1] > sent[0]
            else None
        )
        phases[phase] = {
            "attempted": len(selected),
            "received": states["received"],
            "timeouts": states["timeout"],
            "publish_errors": states["publish_error"],
            "interrupted": states["interrupted"],
            "events": dict(errors),
            "actual_send_hz": rate,
            "rtt_ns": {
                name: percentile(rtts, p)
                for name, p in [("p50", 0.5), ("p95", 0.95), ("p99", 0.99), ("max", 1)]
            },
        }
    return {
        "run": meta,
        "quantile_method": "nearest_rank",
        "phases": phases,
        "unexpected_events": sum(e["kind"] == "unexpected" for e in events),
        "interpretation": "Host application RTT, including middleware, host services and network; no one-way estimate.",
    }


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("run")
    a = p.parse_args()
    result = summarize(a.run)
    (Path(a.run) / "summary.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
