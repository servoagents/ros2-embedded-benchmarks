#!/usr/bin/env python3
"""Summarize allocation generations and non-allocating target owner snapshots."""
import argparse, collections, json, re
from pathlib import Path


def target(path):
    text = Path(path).read_text(errors="replace")
    snapshots = []
    for chunk in text.split("LIFECYCLE_STATE ")[1:]:
        # A peer-present probe is kept but never compared with an absent probe.
        chunk = chunk.split("BENCH_STACK_BEGIN")[0]
        heap = re.search(
            r"BENCH_HEAP phase=quiescent arena=libc .*?allocated=(\d+).*?largest=(\d+).*?blocks=(\d+)",
            chunk,
        )
        objects = re.findall(
            r"LIFECYCLE_OBJECT owner=(\w+) object=(\S+) bytes=(\d+)(?: child=(\S+) child_bytes=(\d+))?",
            chunk,
        )
        counts = collections.Counter(row[0] for row in objects)
        row = {
            "state": chunk.splitlines()[0],
            "cached_objects": dict(counts),
            "cache_payload": sum(int(x[2]) + int(x[4] or 0) for x in objects),
        }
        if heap:
            row.update(
                heap_allocated=int(heap[1]),
                largest_free=int(heap[2]),
                heap_blocks=int(heap[3]),
            )
        snapshots.append(row)
    return snapshots


def host(path):
    root = Path(path)
    text = (root / "console.log").read_text()
    summary = []
    for cycle, size, count in re.findall(
        r"SNAPSHOT cycle=(\d+) bytes=(\d+) blocks=(\d+)", text
    ):
        generation = collections.defaultdict(lambda: {"blocks": 0, "bytes": 0})
        for line in (root / f"live-{int(cycle):03d}.tsv").read_text().splitlines():
            fields = line.split("\t")
            group = generation[fields[1]]
            group["blocks"] += 1
            group["bytes"] += int(fields[2])
        summary.append(
            {
                "cycle": int(cycle),
                "bytes": int(size),
                "blocks": int(count),
                "generations": generation,
            }
        )
    return summary


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("kind", choices=["target", "host"])
    p.add_argument("input")
    p.add_argument("output")
    args = p.parse_args()
    result = (target if args.kind == "target" else host)(args.input)
    Path(args.output).write_text(json.dumps(result, indent=2) + "\n")
