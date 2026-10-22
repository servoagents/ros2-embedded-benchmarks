#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
image="$(python3 -c 'import json; print(json.load(open("config/reconstruction.lock.json"))["host_image"])')"
docker run --rm --network host --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -v "$PWD:/bench" -w /bench --entrypoint bash "$image" -lc '
  set -e
  source /opt/ros/kilted/setup.bash
  colcon --log-base build/host-log build --base-paths interfaces host \
    --build-base build/host --install-base build/install64 \
    --cmake-args -DBENCH_BYTES=64 -DCMAKE_BUILD_TYPE=Release -DBENCH_BUILD_TEST_FIXTURE=ON
  source build/install64/local_setup.bash
  cmake -S tests/lifecycle -B build/lifecycle-host -DCMAKE_BUILD_TYPE=Debug
  cmake --build build/lifecycle-host -j2'
