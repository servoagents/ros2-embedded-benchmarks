#!/usr/bin/env python3
"""Reconstruct pinned sources; an optional explicit cache supplies Git objects only."""
import argparse
import hashlib
import json
import shutil
import subprocess
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def apply(directory, patch):
    if subprocess.run(
        ["git", "-C", str(directory), "apply", "--reverse", "--check", str(patch)],
        capture_output=True,
    ).returncode:
        subprocess.run(
            ["git", "-C", str(directory), "apply", "--check", str(patch)], check=True
        )
        subprocess.run(["git", "-C", str(directory), "apply", str(patch)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--source-cache",
        type=Path,
        help="JSON mapping lock keys to local Git repositories",
    )
    parser.add_argument(
        "--blobs-cache",
        type=Path,
        help="Existing hal_espressif source; blobs are checksum-verified",
    )
    args = parser.parse_args()
    lock = json.loads((ROOT / "config/reconstruction.lock.json").read_text())
    cache = json.loads(args.source_cache.read_text()) if args.source_cache else {}
    for name, digest in lock["patches"].items():
        if hashlib.sha256((ROOT / name).read_bytes()).hexdigest() != digest:
            raise SystemExit("Patch hash mismatch: " + name)
    for name, item in lock["repositories"].items():
        path = ROOT / item["path"]
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            source = cache.get(name, item["url"])
            subprocess.run(
                [
                    "git",
                    "clone",
                    "--quiet",
                    "--no-checkout",
                    "--no-hardlinks",
                    source,
                    str(path),
                ],
                check=True,
            )
            subprocess.run(
                ["git", "-C", str(path), "remote", "set-url", "origin", item["url"]],
                check=True,
            )
            # Some forks rewrite their branches, so a pinned commit can stop being
            # reachable from any branch while remaining fetchable by hash.
            known = subprocess.run(
                ["git", "-C", str(path), "cat-file", "-e", item["revision"] + "^{commit}"],
                capture_output=True,
            )
            if known.returncode:
                subprocess.run(
                    ["git", "-C", str(path), "fetch", "--quiet", "origin", item["revision"]],
                    check=True,
                )
            subprocess.run(
                [
                    "git",
                    "-C",
                    str(path),
                    "checkout",
                    "--quiet",
                    "--detach",
                    item["revision"],
                ],
                check=True,
            )
        if run("git", "-C", str(path), "rev-parse", "HEAD") != item["revision"]:
            raise SystemExit("Revision mismatch: " + name)
    library = ROOT / "deps/ros2_zephyr"
    apply(library, ROOT / "patches/ros2-zephyr-release.patch")
    # An index/tree comparison validates the unpublished snapshot, including new files.
    subprocess.run(["git", "-C", str(library), "add", "-A"], check=True)
    if (
        run("git", "-C", str(library), "write-tree")
        != lock["ros2_zephyr_release"]["tree"]
    ):
        raise SystemExit("ros2_zephyr release tree mismatch")
    cyclone = ROOT / "deps/ros/platform/src/eclipse/cyclonedds"
    subprocess.run(
        ["bash", str(library / "scripts/apply_cyclonedds_patches.sh"), str(cyclone)],
        check=True,
    )
    apply(cyclone, ROOT / "patches/cyclone-owner-diagnostics.patch")
    subprocess.run(
        [
            "bash",
            str(library / "scripts/apply_zephyr_c6_tls_patch.sh"),
            str(ROOT / "deps/zephyr"),
        ],
        check=True,
    )
    rmw = ROOT / "deps/ros/target/src/servoagents/rmw_cyclonedds_c"
    apply(rmw, library / "patches/rmw-cyclonedds-c-fixed-waitset.patch")
    import yaml

    hal = ROOT / "deps/hal_espressif"
    for blob in yaml.safe_load((hal / "zephyr/module.yml").read_text())["blobs"]:
        if "/esp32c6/" not in blob["path"]:
            continue
        relative = Path("zephyr/blobs") / blob["path"]
        destination = hal / relative
        if not destination.exists():
            destination.parent.mkdir(parents=True, exist_ok=True)
            if args.blobs_cache:
                shutil.copyfile(args.blobs_cache / relative, destination)
            else:
                urllib.request.urlretrieve(blob["url"], destination)
        if hashlib.sha256(destination.read_bytes()).hexdigest() != blob["sha256"]:
            raise SystemExit("Blob hash mismatch: " + blob["path"])
    for name, item in lock["repositories"].items():
        path = ROOT / item["path"]
        diff = subprocess.check_output(
            ["git", "-C", str(path), "diff", "HEAD", "--binary"]
        )
        if hashlib.sha256(diff).hexdigest() != item["effective_diff_sha256"]:
            raise SystemExit("Unexpected source changes: " + name)
        untracked = subprocess.check_output(
            ["git", "-C", str(path), "ls-files", "--others", "--exclude-standard"]
        )
        if untracked:
            raise SystemExit("Unexpected untracked source files: " + name)
    print("Pinned sources, release tree, patches and C6 blobs verified.")


if __name__ == "__main__":
    main()
