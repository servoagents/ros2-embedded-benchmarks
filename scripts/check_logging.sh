#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
for capacity in 2048 512 64; do
 b="build/log-test-$capacity"
 cmake -S tests/log-profile -B "$b" -G Ninja -DDDSRT_LOG_BUFFER_SIZE="$capacity" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
 cmake --build "$b" --target bench_log_profile cunit_ddsrt -j2
 ASAN_OPTIONS=detect_leaks=0 "$b/bench_log_profile"
 (cd "$b/cyclone"; ASAN_OPTIONS=detect_leaks=0 ctest -R '^dds_log_' -E 'fatal_aborts' --no-tests=error --output-on-failure)
done
