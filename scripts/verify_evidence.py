#!/usr/bin/env python3
"""Verify public copies against their export manifest, not private original hashes."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "evidence/2026-10-22"
manifest = json.loads((root / "manifest.json").read_text())
for name, record in manifest["files"].items():
    if (
        hashlib.sha256((root / name).read_bytes()).hexdigest()
        != record["public_sha256"]
    ):
        raise SystemExit("Evidence hash mismatch: " + name)
actual = {
    str(p.relative_to(root))
    for p in root.rglob("*")
    if p.is_file() and p != root / "manifest.json"
}
if actual != set(manifest["files"]):
    raise SystemExit("Unexpected or missing evidence files")
print(f"Verified {len(actual)} public evidence files")

for report in sorted(
    (root.parents[1] / "reports").glob("release-check-*/manifest.json")
):
    records = json.loads(report.read_text())["files"]
    for name, expected in records.items():
        if hashlib.sha256((report.parent / name).read_bytes()).hexdigest() != expected:
            raise SystemExit("Release report hash mismatch: " + name)
    print(f"Verified {len(records)} release-check records")
