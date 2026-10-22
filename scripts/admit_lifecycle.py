"""Delegate resource admission to the locked ros2_zephyr dependency."""

import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "deps/ros2_zephyr/tools"))
from admit_esp32c6 import admit as library_admit


def admit(build):
    sdk = Path(os.environ["ZEPHYR_SDK_INSTALL_DIR"])
    objdump = sdk / "gnu/riscv64-zephyr-elf/bin/riscv64-zephyr-elf-objdump"
    return library_admit(build, objdump)
