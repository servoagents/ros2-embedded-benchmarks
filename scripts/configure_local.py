#!/usr/bin/env python3
"""Render credentials privately; never place real values in public config."""
import json, os
from pathlib import Path

root = Path(__file__).resolve().parents[1]
data = json.loads((root / ".local/network.json").read_text())
for key in ("ssid", "password"):
    if "\x00" in data[key] or "\n" in data[key] or "\r" in data[key]:
        raise SystemExit("Invalid control character in network configuration")


def literal(value):
    # UTF-8 bytes as fixed-width octal C escapes; no encoding or escaping ambiguity.
    return '"' + "".join("\\%03o" % b for b in value.encode()) + '"'


fd = os.open(
    root / ".local/wifi_credentials.h", os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600
)
with os.fdopen(fd, "w") as stream:
    stream.write(
        "#pragma once\n#define BENCH_WIFI_SSID " + literal(data["ssid"]) + "\n"
    )
    stream.write("#define BENCH_WIFI_PSK " + literal(data["password"]) + "\n")
print("Local credentials header generated (values redacted).")
