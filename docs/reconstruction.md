# A4 reconstruction

Use Linux x86-64, Git, Python 3.14 with venv, CMake 3.20 or newer, Ninja, a C/C++
compiler, make, rsync, dtc and Docker. The release check records the exact host
tool versions in `docs/release-check.md`. Python packages are pinned in
`config/python-requirements.lock`. The ROS host image is pinned by its registry
digest in `config/reconstruction.lock.json`.

Install Zephyr SDK 1.0.1 with its `riscv64-zephyr-elf` toolchain (GCC 14.3.0).
`config/toolchains.lock.json` records the toolchain archive URL and checksum.
The complete SDK must include its CMake integration and host tools; the compiler
archive alone is insufficient. The SDK is an explicitly supplied build tool.

```sh
python3 -m venv .venv
. .venv/bin/activate
pip install -r config/python-requirements.lock
python scripts/prepare.py
# Optional SDK installation through the pinned west tool:
pip install -r config/sdk-requirements.lock
west init -l deps/zephyr
(cd deps && west sdk install --version 1.0.1 --install-dir "$OLDPWD/.local/sdk" \
  --gnu-toolchains riscv64-zephyr-elf)
export ZEPHYR_SDK_INSTALL_DIR="$PWD/.local/sdk"
mkdir -p .local
cp config/network.example.json .local/network.json
chmod 600 .local/network.json
# Edit .local/network.json; never put credentials in command-line arguments.
export BENCH_PEER_IP=HOST_IPV4
bash scripts/build_a4.sh
bash scripts/build_host.sh
```

`prepare.py` checks exact Git revisions, patch hashes, the complete reconstructed
library tree and Espressif blob checksums. The locked base plus `patches/ros2-zephyr-release.patch` reconstruct the
[release commit](https://github.com/servoagents/ros2_zephyr/commit/fd1b2079fdccab956454a8fd46728ce002d6f8fd)
exactly. The patch remains a portable dependency snapshot; the maintained
implementation is in ros2_zephyr. Source URLs remain canonical.

For an offline source cache, pass `--source-cache cache.json`: keys match the
manifest's repository names and values name local Git repositories. Clones copy
Git objects without shared alternates; dirty source files and old build products
are not copied. `--blobs-cache HAL_SOURCE` copies only checksum-verified vendor
blobs. Neither cache is required when upstream downloads are available.

Build results go to `build/A4-release` and `results/A4-release-admission.json`.
Record the new image hash, effective configuration, source state and tool versions
before hardware use. Different credentials, source formatting and version strings
can change the image. Original A4 hashes and observations remain unchanged.

Only A4 has an active reconstruction path in this release. The older A/B/C
workspaces, complete patches and locks are retained as historical inputs; they
are not advertised as newly validated portable builds. No hardware campaign runs
automatically during setup.
