#!/usr/bin/env python3
"""Minimal pinned dependency reconstruction for host CI; no SDK or ROS required."""
import hashlib
import json
import subprocess
from pathlib import Path
from prepare import apply

root = Path(__file__).resolve().parents[1]
lock = json.loads((root / "config/reconstruction.lock.json").read_text())
for name in ("ros2_zephyr", "platform/eclipse/cyclonedds"):
    item = lock["repositories"][name]
    path = root / item["path"]
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            ["git", "clone", "--no-checkout", item["url"], str(path)], check=True
        )
        subprocess.run(
            ["git", "-C", str(path), "checkout", "--detach", item["revision"]],
            check=True,
        )
    actual = subprocess.check_output(
        ["git", "-C", str(path), "rev-parse", "HEAD"], text=True
    ).strip()
    if actual != item["revision"]:
        raise SystemExit("Revision mismatch: " + name)
patch = root / "patches/ros2-zephyr-release.patch"
if (
    hashlib.sha256(patch.read_bytes()).hexdigest()
    != lock["patches"][str(patch.relative_to(root))]
):
    raise SystemExit("Patch hash mismatch")
lib = root / "deps/ros2_zephyr"
apply(lib, patch)
subprocess.run(["git", "-C", str(lib), "add", "-A"], check=True)
if (
    subprocess.check_output(["git", "-C", str(lib), "write-tree"], text=True).strip()
    != lock["ros2_zephyr_release"]["tree"]
):
    raise SystemExit("Release tree mismatch")
subprocess.run(
    [
        "bash",
        str(lib / "scripts/apply_cyclonedds_patches.sh"),
        str(root / "deps/ros/platform/src/eclipse/cyclonedds"),
    ],
    check=True,
)
