#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cyclone="$PWD/deps/ros/platform/src/eclipse/cyclonedds"
cmake -S tests/lifecycle -B build/freelist -G Ninja -DBENCH_FREELIST_ONLY=ON
cmake --build build/freelist --parallel "${BENCH_JOBS:-2}"
build/freelist/freelist_regression
ASAN_OPTIONS=detect_leaks=1 build/freelist/freelist_regression_sanitized
# Red control uses a separate source copy. Never reverse a patch in a measured tree.
python3 - <<'PY'
from pathlib import Path
import shutil, subprocess
root=Path.cwd(); source=root/'deps/ros/platform/src/eclipse/cyclonedds'; dest=root/'build/freelist-baseline-source'
if dest.exists(): shutil.rmtree(dest)
shutil.copytree(source,dest,ignore=shutil.ignore_patterns('.git'))
subprocess.run(['git','apply','--reverse',str(root/'deps/ros2_zephyr/patches/cyclonedds-partial-magazines.patch')],cwd=dest,check=True)
PY
cmake -S tests/lifecycle -B build/freelist-baseline -G Ninja -DBENCH_FREELIST_ONLY=ON -DCYCLONE="$PWD/build/freelist-baseline-source"
cmake --build build/freelist-baseline --target freelist_regression --parallel "${BENCH_JOBS:-2}"
set +e
build/freelist-baseline/freelist_regression > build/freelist-baseline-result.txt 2>&1
status=$?
set -e
[[ "$status" == 1 ]]
rg -q 'reusable object stranded in another partial magazine' build/freelist-baseline-result.txt
echo 'PASS: deterministic red control and repaired conservation/concurrency tests'
