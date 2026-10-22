#!/usr/bin/env python3
"""Verify full A4 lifecycle exercises for one exact image; never modify old gates."""
import argparse, hashlib, json, re
from pathlib import Path
from admit_lifecycle import admit
from summarize import summarize
from analyze_lifecycle import target

ROOT = Path(__file__).resolve().parents[1]


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def qualify(profile, directory):
    out = ROOT / directory
    events = json.loads((out / "events.json").read_text())
    assert events[-1]["event"] == "exercises_complete", "Incomplete exercises"
    assert {x.get("boot") for x in events if x["event"] == "cleanup_pass"} == {1, 2, 3}
    returns = {
        x["run"]
        for x in events
        if x["event"] == "peer_100_pass" and x["run"].startswith("cycle")
    }
    cycles = len(returns)
    assert cycles >= 10 and returns == {f"cycle{n:02d}" for n in range(1, cycles + 1)}
    expected = {"boot1-initial", "boot2", "boot3", "after-loss"} | returns
    assert {x.get("run") for x in events if x["event"] == "peer_100_pass"} == expected
    assert any(x["event"] == "peer_sigkill" for x in events)
    assert any(
        x["event"] == "quiescent_snapshot"
        and x["phase"] == "abrupt-loss"
        and x["gc_drained"]
        for x in events
    )
    for name in expected:
        summary = summarize(out / name)
        m = summary["phases"]["measure"]
        assert summary["run"]["complete"] and m["attempted"] == m["received"] == 100
        assert not m["events"] and not summary["unexpected_events"]
        provenance = json.loads((out / name / "provenance.json").read_text())
        assert provenance["firmware_sha256"] == digest(
            ROOT / "build" / profile / "zephyr/zephyr.bin"
        )
    text = (out / "serial.log").read_text(errors="replace")
    assert not any(
        x in text
        for x in (
            "BENCH_ROS2Z_FAIL",
            "ROS2_ZEPHYR_ALLOC_FAILURE",
            "BENCH_ALLOCATION_FAIL",
            "Halting system",
        )
    )
    common = {
        "rx_q[0]",
        "net_mgmt",
        "tcp_work",
        "wifi",
        "sysworkq",
        "esp_timer",
        "logging",
        "idle",
        "main",
        "ISR0",
    }
    phases = []
    minimum = 10**9
    for phase, body in re.findall(
        r"BENCH_STACK_BEGIN phase=(\S+).*?\n(.*?)BENCH_STACK_END phase=\1", text, re.S
    ):
        rows = re.findall(
            r"BENCH_STACK name=(\S+) size=(\d+) delta=(\d+) unused=(\d+) rc=(-?\d+)",
            body,
        )
        assert common <= {x[0] for x in rows}, phase
        assert len(rows) == (
            10 if phase in ("shutdown", "before-discovery") else 15
        ), phase
        assert all(int(x[4]) == 0 and int(x[3]) >= 256 for x in rows), phase
        minimum = min(minimum, min(int(x[3]) for x in rows))
        phases.append(phase)
    assert phases.count("shutdown") == 3 and phases.count("error-path") == 2
    assert text.count("BENCH_ROS2Z_STOPPED") == 3
    snapshots = target(out / "serial.log")
    absent = [s for s in snapshots if s["state"] == "proxies=0 gc_drained=1"]
    # This is the cause-specific regression: the fixed pool must reuse cached
    # objects across the repeated peer cycles. Allow burst high-water variation,
    # but not a per-peer rise. Raw ownership snapshots remain part of the result.
    first_boot = absent[: cycles + 1]
    assert len(first_boot) == cycles + 1
    xmsgs = [s["cached_objects"].get("xmsg", 0) for s in first_boot]
    assert len(set(xmsgs[-5:])) == 1, f"Transmit cache has not stabilized: {xmsgs}"
    cache_payloads = [s["cache_payload"] for s in first_boot]
    assert (
        len(set(cache_payloads[-5:])) == 1
    ), f"Free-object cache payload has not stabilized: {cache_payloads}"
    heaps = [s["heap_allocated"] for s in first_boot if "heap_allocated" in s]
    if heaps:
        assert len(set(heaps[-5:])) == 1, f"Retained heap has not stabilized: {heaps}"
        shutdown = re.findall(
            r"BENCH_HEAP phase=shutdown arena=libc .*?allocated=(\d+).*? blocks=(\d+)",
            text,
        )
        assert shutdown == [("0", "0")] * 3, shutdown
    admission = admit(ROOT / "build" / profile)
    assert admission["status"] == "ADMITTED_FOR_QUALIFICATION", admission["failures"]
    return {
        "status": "QUALIFIED_EXERCISED_LIFECYCLE",
        "profile": profile,
        "directory": directory,
        "image_sha256": digest(ROOT / "build" / profile / "zephyr/zephyr.bin"),
        "admission": admission,
        "fresh_boots": 3,
        "peer_returns_first_boot": cycles,
        "successful_echoes": 100 * (cycles + 4),
        "abrupt_loss_proxy_removal_and_gc": True,
        "minimum_observed_unused_bytes": minimum,
        "first_boot_xmsg_cache_counts": xmsgs,
        "first_boot_peer_absent_heap_bytes": heaps,
        "ownership_snapshots": snapshots,
        "scope": "Finite exercised-path qualification; not proof of worst-case resource bounds or comparative deployment readiness.",
    }


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("profile")
    p.add_argument("directory")
    p.add_argument("output")
    a = p.parse_args()
    result = qualify(a.profile, a.directory)
    (ROOT / a.output).write_text(json.dumps(result, indent=2) + "\n")
    print(result["status"], result["minimum_observed_unused_bytes"])
