#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
: "${ZEPHYR_SDK_INSTALL_DIR:?Set the Zephyr SDK 1.0.1 directory containing the RISC-V toolchain}"
: "${BENCH_PEER_IP:?Set the host IPv4 address on the test network}"
[[ "$(cat "$ZEPHYR_SDK_INSTALL_DIR/sdk_version")" == 1.0.1 ]]
gcc="$ZEPHYR_SDK_INSTALL_DIR/gnu/riscv64-zephyr-elf/bin/riscv64-zephyr-elf-gcc"
[[ "$("$gcc" -dumpfullversion)" == 14.3.0 ]]
export ZEPHYR_BASE="$root/deps/zephyr" ZEPHYR_TOOLCHAIN_VARIANT=zephyr
export ROS2_ZEPHYR_ROS_DISTRO=kilted
lib="$root/deps/ros2_zephyr"
cyclone="$root/deps/ros/platform/src/eclipse/cyclonedds"
python "$root/scripts/configure_local.py"
cmake -S "$cyclone" -B "$root/build/idlc" -G Ninja \
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$root/build/idlc-install"
cmake --build "$root/build/idlc" --parallel "${BENCH_JOBS:-2}"
cmake --install "$root/build/idlc"
cmake -S "$root/firmware/a4" -B "$root/build/A4-release" -G Ninja \
  -DBOARD=esp32c6_devkitc/esp32c6/hpcore \
  -DZEPHYR_MODULES="$root/deps/picolibc;$root/deps/hal_espressif;$root/deps/mbedtls;$root/deps/tf-psa-crypto" \
  -DBENCH_CREDENTIALS_DIR="$root/.local" -DBENCH_PEER_IP="$BENCH_PEER_IP" \
  -DROS2_ZEPHYR_DIR="$lib" -DROS2_ZEPHYR_DEPS_ROOT="$root/deps/ros" \
  -DROS2_ZEPHYR_HOST_IDLC="$root/build/idlc-install/bin/idlc" \
  -DROS2_ZEPHYR_CYCLONEDDS_SOURCE="$cyclone"
cmake --build "$root/build/A4-release" --parallel "${BENCH_JOBS:-2}"
mkdir -p "$root/results"
python "$lib/tools/admit_esp32c6.py" "$root/build/A4-release" "$root/results/A4-release-admission.json" \
  --objdump "${gcc%-gcc}-objdump"
