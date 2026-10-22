#!/usr/bin/env python3
"""Lifecycle exercises with verified proxy absence and GC completion.
An exercise pass still requires review of allocation ownership and stack margins.
"""
import json, os, subprocess, time, re
from pathlib import Path
import serial
from esp_pylib.serial_reset import hard_reset
from summarize import summarize

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
PROFILE = os.environ.get("BENCH_A_PROFILE", "A4-release")
OUT = Path(os.environ.get("BENCH_A_PROBE_OUTPUT", "results/A4-release-lifecycle"))
OUT.mkdir(exist_ok=False)
s = serial.Serial(baudrate=115200, timeout=0.1, exclusive=True)
s.dtr = False
s.rts = False
s.port = os.environ["BENCH_SERIAL_PORT"]
s.open()
log = (OUT / "serial.log").open("xb")
text = ""
events = []


def event(kind, **kwargs):
    d = {"utc": time.time(), "event": kind, **kwargs}
    events.append(d)
    (OUT / "events.json").write_text(json.dumps(events, indent=2) + "\n")
    print(d, flush=True)


def pump(seconds):
    global text
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        data = s.read(s.in_waiting or 1)
        if data:
            log.write(data)
            log.flush()
            part = data.decode(errors="replace")
            text += part
            if any(
                marker in text[-5000:]
                for marker in [
                    "BENCH_ROS2Z_FAIL",
                    "ROS2_ZEPHYR_ALLOC_FAILURE",
                    "BENCH_ALLOCATION_FAIL",
                    "Halting system",
                ]
            ):
                end = time.monotonic() + 3
                while time.monotonic() < end:
                    extra = s.read(s.in_waiting or 1)
                    log.write(extra)
                    log.flush()
                    text += extra.decode(errors="replace")
                raise RuntimeError("Firmware failure; see serial log")


def wait(marker, start, timeout=120):
    until = time.monotonic() + timeout
    while marker not in text[start:]:
        if time.monotonic() > until:
            raise RuntimeError("Timeout waiting for " + marker)
        pump(0.2)


def command(c, marker):
    start = len(text)
    s.write(c.encode())
    s.flush()
    wait(marker, start, 15)


def boot(n):
    event("fresh_hardware_reset", boot=n)
    start = len(text)
    hard_reset(s)
    wait("BENCH_ROS2Z_READY", start)
    event("ready", boot=n)


def peer(name):
    event("peer_start", run=name)
    out = OUT / name
    with (OUT / (name + ".host.log")).open("w") as f:
        p = subprocess.Popen(
            ["python3", "scripts/lifecycle_peer.py", PROFILE, str(out)],
            stdout=f,
            stderr=subprocess.STDOUT,
        )
        until = time.monotonic() + 100
        while p.poll() is None:
            if time.monotonic() > until:
                p.terminate()
                raise RuntimeError("Host timeout")
            pump(0.2)
        if p.returncode:
            raise RuntimeError("Host failed " + name)
    d = summarize(out)
    m = d["phases"]["measure"]
    if (
        not d["run"]["complete"]
        or m["attempted"] != 100
        or m["received"] != 100
        or m["events"]
        or d["unexpected_events"]
    ):
        raise RuntimeError("Correctness failed " + name)
    event("peer_100_pass", run=name)
    command("s", "BENCH_STACK_END phase=post-traffic")


def quiescent(name):
    event("quiescence_begin", phase=name)
    deadline = time.monotonic() + 45
    while True:
        start = len(text)
        command("h", "LIFECYCLE_CACHE owner=whc shared=")
        pump(0.3)
        if "LIFECYCLE_STATE proxies=0 gc_drained=1" in text[start:]:
            break
        if time.monotonic() > deadline:
            raise RuntimeError("Peer removal / GC did not complete")
        pump(0.5)
    event("quiescent_snapshot", phase=name, proxies=0, gc_drained=True)


try:
    boot(1)
    peer("boot1-initial")
    quiescent("initial")
    for n in range(1, int(os.environ.get("BENCH_A_CYCLES", "10")) + 1):
        peer(f"cycle{n:02d}")
        quiescent(f"cycle{n:02d}")
    command("e", "BENCH_STACK_END phase=error-path")
    command("q", "BENCH_ROS2Z_STOPPED")
    event("cleanup_pass", boot=1)
    if os.environ.get("BENCH_A_SINGLE_BOOT"):
        raise SystemExit(0)
    boot(2)
    peer("boot2")
    quiescent("boot2")
    command("q", "BENCH_ROS2Z_STOPPED")
    event("cleanup_pass", boot=2)
    boot(3)
    peer("boot3")
    quiescent("boot3")
    # Start the same normal host, then SIGKILL while its fixed settling interval
    # is active. A successful run on the same boot precedes this abrupt departure.
    name = "bench-a4-loss"
    event("controlled_peer_loss_begin")
    with (OUT / "abrupt.host.log").open("w") as f:
        p = subprocess.Popen(
            [
                "python3",
                "scripts/lifecycle_peer.py",
                PROFILE,
                str(OUT / "abrupt"),
                "--container-name",
                name,
            ],
            stdout=f,
            stderr=subprocess.STDOUT,
        )
        # Verify that a proxy exists before injecting loss. No elapsed-time inference.
        deadline = time.monotonic() + 30
        while True:
            start = len(text)
            command("h", "LIFECYCLE_CACHE owner=whc shared=")
            pump(0.1)
            if re.search(
                r"LIFECYCLE_STATE proxies=[1-9][0-9]* gc_drained=0", text[start:]
            ):
                break
            if time.monotonic() > deadline:
                raise RuntimeError("No discovered peer to kill")
        killed = subprocess.run(
            ["docker", "kill", "--signal", "KILL", name], capture_output=True, text=True
        )
        if killed.returncode:
            raise RuntimeError(
                "Could not inject controlled peer loss: " + killed.stderr
            )
        while p.poll() is None:
            pump(0.2)
        event("peer_sigkill", host_returncode=p.returncode)
    quiescent("abrupt-loss")
    peer("after-loss")
    quiescent("after-loss")
    command("e", "BENCH_STACK_END phase=error-path")
    command("q", "BENCH_ROS2Z_STOPPED")
    event("cleanup_pass", boot=3)
    event(
        "exercises_complete",
        note="Requires separate stack/heap retention review; no pilot admission implied",
    )
finally:
    s.close()
    log.close()
