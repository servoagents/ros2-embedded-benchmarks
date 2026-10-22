#!/usr/bin/env python3
"""Run the unchanged canonical host for an explicitly identified A4 image."""
import argparse, datetime, fcntl, hashlib, json, os, subprocess
from pathlib import Path
from radio import radio

ROOT = Path(__file__).resolve().parents[1]
IMAGE = json.loads((ROOT / "config/reconstruction.lock.json").read_text())["host_image"]


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("profile", choices=["A4-release"])
    p.add_argument("output")
    p.add_argument("--pilot", action="store_true")
    p.add_argument("--container-name")
    a = p.parse_args()
    os.chdir(ROOT)
    out = Path(a.output)
    if not out.resolve().is_relative_to(ROOT / "results"):
        raise SystemExit("Output must be under results/")
    firmware = ROOT / "build" / a.profile / "zephyr/zephyr.bin"
    if out.exists():
        raise SystemExit("Use a new output path")
    before = radio()
    if a.pilot:
        raise SystemExit(
            "New release images require a reviewed qualification and freeze before a pilot"
        )
    lease = ROOT / ".local/sequences.json"
    with lease.open("a+") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        f.seek(0)
        text = f.read()
        first = json.loads(text)["next"] if text else 1
        after = first + (1000 if a.pilot else 100)
        if after >= 2**32:
            raise SystemExit("Sequence space exhausted")
        f.seek(0)
        f.truncate()
        json.dump({"next": after}, f)
        f.flush()
        os.fsync(f.fileno())
    provenance = {
        "profile": a.profile,
        "candidate": "A",
        "recorded_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "firmware_sha256": digest(firmware),
        "firmware_build": str(firmware.parent.parent.relative_to(ROOT)),
        "host_executable_sha256": digest(
            ROOT / "build/install64/bench_peer/lib/bench_peer/bench_peer"
        ),
        "host_container_id": IMAGE,
        "campaign_sha256": digest(ROOT / "config/campaign.json"),
        "source_lock_sha256": digest(ROOT / "config/reconstruction.lock.json"),
        "sequence_base": first,
        "radio_before": before,
        "interpretation": "Later single-run profile observation; uncontrolled RF, not a repeated controlled comparison with B0/C0.",
    }
    args = [
        "docker",
        "run",
        "--rm",
        "--network",
        "host",
        "--user",
        f"{os.getuid()}:{os.getgid()}",
        "-e",
        "HOME=/tmp",
        "-e",
        "RMW_IMPLEMENTATION=rmw_cyclonedds_cpp",
        "-e",
        "ROS_DOMAIN_ID=73",
        "-e",
        f"BENCH_SEQ_BASE={first}",
        "-e",
        "CYCLONEDDS_URI=file:///bench/.local/host-cyclone-A.xml",
        "-v",
        f"{ROOT}/build/install64:/bench/build/install64:ro",
        "-v",
        f"{ROOT}/results:/bench/results",
        "-v",
        f"{ROOT}/.local/host-cyclone-A.xml:/bench/.local/host-cyclone-A.xml:ro",
        "-w",
        "/bench",
        "--entrypoint",
        "bash",
    ]
    if a.container_name:
        args += ["--name", a.container_name]
    args += [
        IMAGE,
        "-lc",
        'source /opt/ros/kilted/setup.bash; source build/install64/local_setup.bash; exec build/install64/bench_peer/lib/bench_peer/bench_peer "$@"',
        "bench-peer",
        a.output,
        "--pilot" if a.pilot else "--smoke",
    ]
    rc = subprocess.call(args)
    out.mkdir(exist_ok=True)
    provenance.update(
        host_exit_code=rc,
        radio_after=radio(),
        host_link_after=subprocess.check_output(
            ["iw", "dev", os.environ["BENCH_WIFI_INTERFACE"], "link"], text=True
        ),
    )
    (out / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n")
    if (out / "run.json").exists():
        subprocess.run(
            ["python3", "scripts/summarize.py", str(out)],
            check=True,
            stdout=(out / "summary.stdout.json").open("w"),
        )
    raise SystemExit(rc)


if __name__ == "__main__":
    main()
