"""Record the test interface and require the campaign's host power policy."""

import os
import re
import subprocess


def radio():
    interface = os.environ["BENCH_WIFI_INTERFACE"]
    power = subprocess.check_output(
        ["iw", "dev", interface, "get", "power_save"], text=True
    ).strip()
    if power != "Power save: off":
        raise SystemExit("Laptop Wi-Fi power saving must be off")
    link = subprocess.check_output(["iw", "dev", interface, "link"], text=True)
    bssid = re.search(r"Connected to (\S+)", link)
    freq = re.search(r"freq: ([\d.]+)", link)
    if not bssid or not freq:
        raise SystemExit("No test Wi-Fi connection")
    return {
        "interface": interface,
        "bssid": bssid[1],
        "frequency_mhz": float(freq[1]),
        "power_save": power,
    }
