#!/usr/bin/env python3
"""Audit staged files and all reachable Git blobs before publication."""
import argparse
import json
import re
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--secrets-json", type=Path, action="append", default=[])
args = parser.parse_args()
secrets = []
for path in args.secrets_json:
    values = json.loads(path.read_text())
    for value in values.values():
        if isinstance(value, str) and value:
            secrets.extend(
                [value.encode(), "".join("\\%03o" % b for b in value.encode()).encode()]
            )


def git(*argv):
    return subprocess.check_output(["git", *argv])


objects = {}
for record in git("ls-files", "--stage", "-z").split(b"\0"):
    if not record:
        continue
    meta, name = record.split(b"\t", 1)
    objects[meta.split()[1].decode()] = name.decode()
if (
    subprocess.run(
        ["git", "rev-parse", "--verify", "HEAD"], capture_output=True
    ).returncode
    == 0
):
    for line in git("rev-list", "--objects", "--all").decode().splitlines():
        fields = line.split(" ", 1)
        if len(fields) == 2:
            objects[fields[0]] = fields[1]
mac_pattern = re.compile(
    rb"(?<![0-9A-Fa-f])(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}(?![0-9A-Fa-f])"
)
count = 0
for oid, name in objects.items():
    if git("cat-file", "-t", oid).strip() != b"blob":
        continue
    data = git("cat-file", "blob", oid)
    count += 1
    if b"\0" in data or data.startswith((b"\x7fELF", b"\x1f\x8b")):
        raise SystemExit("Binary in publishable history: " + name)
    if mac_pattern.search(data):
        raise SystemExit("Device MAC in publishable history: " + name)
    if any(secret in data for secret in secrets):
        raise SystemExit("Private credential in publishable history: " + name)
    if name.startswith((".local/", "deps/", "build/", "results/")):
        raise SystemExit("Private/build path in publishable history: " + name)
print(
    f"Audited {count} staged/reachable text blobs; no supplied credentials or build artifacts"
)
