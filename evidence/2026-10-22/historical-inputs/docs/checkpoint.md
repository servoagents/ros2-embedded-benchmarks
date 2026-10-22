# Checkpoint — 2026-10-22

Status: platform qualification and first cross-builds implemented. **No ROS
performance campaign has run.** Firmware candidates are not yet admitted for
comparative measurement.

## Evidence actually obtained

The connected serial device identified as ESP32-C6 QFN40 revision 0.2 with
8 MB flash. `esp32c6_devkitc/esp32c6/hpcore` successfully boots on it. The exact
commercial board model remains unconfirmed; do not infer it solely from the chip.

| Check | Result | Local evidence |
|---|---|---|
| Native compiler TLS, unpatched Zephyr | FAIL: 16-byte variable misaligned; values isolated | `results/tls-unpatched-serial.log` |
| Native compiler TLS, patched Zephyr | PASS: native + pthread, two reuse rounds each, 2,000 handoffs/round | `results/tls-patched-serial.log` |
| Condvar regression | PASS: 8/8 tests, no skips | `results/condvar-serial.log` |
| Wi-Fi association | PASS: board `192.168.0.99`, channel 8, RSSI -30 dBm, MCU power save disabled | `results/udp-serial.log` |
| Initial PC route | FAIL: 3 UDP timeouts via university gateway; retained | `results/udp-initial-route.csv` |
| PC moved to test Wi-Fi | PASS: 100/100 UDP payload matches, no timeouts | `results/udp-wifi-qualification.csv` |
| C++ ROS peer, host-only fixture | PASS: 100/100 typed exchanges, zero corrupt/duplicate/late events | `results/host-only-smoke64/` |
| Measurement accounting | PASS: timeout boundary, corruption, duplicates, late replies, sequence leases, warmup separation | `tests/` |

The laptop's test address was `192.168.0.248`; laptop Wi-Fi power saving was ON.
This was a **two-wireless-leg qualification topology**, not the preferred
Ethernet-host comparison topology. No UDP or host-only RTT is a ROS-on-C6 result.

Serial boot logs also contain a ROM SHA-256 comparison warning under the current
Zephyr simple-boot image format. esptool's programmed-byte verification passed,
and the probes executed, but the ROM warning has not been independently resolved.
Retain it in the checkpoint rather than removing it from logs.

## Compatibility matrix

| Candidate | Target compile | Link | Static TLS/stack gate | Boot / typed echo |
|---|---|---|---|---|
| A: ros2_zephyr / Cyclone | Yes, including generated Ping64 support | Yes | **FAIL**: 4,112-byte TLS template exceeds several system stacks | Not flashed |
| B: official micro-ROS / XRCE | Yes, with declared small integration patches | Yes | No static TLS exhaustion found (16-byte template); full margins still unqualified | Not flashed; Agent not yet built/run |
| C: nano-ros / Zenoh | Rust core compiles as RV32IMAC; C module feasibility app builds | Yes, default feasibility profile only | No static TLS exhaustion found in probe (8-byte template); full echo not present | Not flashed; no typed C6 exchange yet |
| D: ros2_zephyr / Zenoh | Existing sources identified | Not attempted in this campaign | Pending | Deferred until C/D revisions and router can be matched |

C's app is a configure/build feasibility probe. It does not create a ROS node,
exercise an active C API session or generate the benchmark message yet, and
link-time garbage collection removes unused code. Its image size must never be
presented as nano-ros's benchmark footprint. `nros-minsizerel` additionally fails
upstream opaque-type sizing assertions after a zero executor-size probe result;
see `results/nano-minsizerel-failure.log`. The default `nros-relwithdebinfo`
feasibility build works; the profile difference remains an explicit open gate.

A's existing resource verifier reports PASS, but it does not establish the TLS
stack budget. The additional `scripts/check_tls_stacks.py` detects negative
usable-stack upper bounds for idle, logger, network, timer and workqueue stacks.
For example, 1,024-byte idle and 1,200-byte network TX stacks cannot hold a
4,112-byte TLS image. **Do not flash A's current binary.** Correct the complete
stack profile, including vendor and dynamically created threads, and repeat
platform/resource qualification before a typed echo. Do not shrink TLS buffers
or suppress this test merely to obtain a performance result.

The generic resource verifier also reports a linker-tail libc heap and TLS/
flash section accounting that should not be reused as the C6 comparison total.
`resources.py` inventories C6 physical RAM regions and fixed versus dynamic heap
backing separately. Both reports are kept; the older PASS is not treated as
admission.

## Version and patch choices

Exact revisions of 70 repositories are in `config/sources.lock.json`, including
transitive micro-ROS sources and the reused Kilted ros2_zephyr source workspace.
The primary pins are:

- Zephyr: `e91e655557e622f052d091f18f9570b50e4c5a63`, stable branch including condvar fix.
- Zephyr SDK: 1.0.1, GNU RISC-V GCC 14.3.0; archive checksum recorded.
- ros2_zephyr: `77d5370ef6e26eab218ebef0b62d36c30f6fc9a3` plus isolated extra-message build hook.
- Official micro-ROS module: `229ffc0e131ee7942db3bb2e731fb8851583bb25`, Kilted branch.
- nano-ros: `a791b702dd552af7980b321f8da1176c5bd3abe4`; its pinned Zenoh fork/submodules retained.
- nano-ros Rust host CLI: 1.99.0; embedded: nightly-2026-04-11, RV32IMAC/ILP32.
- Official micro-ROS Agent: `4310df373184c94a8468815205fbd7e482793cd2`, cloned, not qualified.
- Kilted rmw_zenoh: `de9bb5c37fc3a03c9782e4febc53a179d308fe99`, cloned, not qualified.

These are deliberately pinned **integration candidates**, not an unsupported
claim that any floating branch is optimal. The platform/HAL combination was
chosen for the actual condvar fix, matching west revisions, and available SDK.
A retains POSIX DDSRT, prepared executor and wait-set reuse. No Xtensa work,
native DDSRT thread work or rcutils diagnostic-memory experiment was resumed.

Declared local changes:

1. `zephyr-riscv-tls-alignment.patch`: round TLS placement down to its required
   alignment and account for padding; hardware red/green evidence above.
2. `nano-ros-c6-target.patch`: select the actual RV32IMAC ABI instead of falling
   back to x86. Unpatched build failed with `-m64` passed to RISC-V GCC.
3. `micro-ros-zephyr44.patch`: early Picolibc feature definition, current POSIX
   include paths, supported no-process option, bounded build parallelism,
   MinSizeRel objective and rebuilding the external project when configuration
   changes. Actual CMake cache settings are checked, not only the requested flags.
4. `micro-ros-rcutils-zephyr44.patch`: reuse the established minimal clock/header/
   console compatibility patch; no diagnostic-buffer optimization.
5. `ros2-zephyr-extra-message-package.patch`: allow the canonical message package
   into the existing colcon build and Cyclone type-generation allowlist. The
   original ros2_zephyr checkout remains unchanged.

## Remaining work before comparison

1. Record the exact board model; investigate the ROM image-digest warning.
2. Fix A's full TLS/stack budget and normalize all platform/entity capacities;
   obtain observed stack margins under normal and failure paths.
3. Run B with its matching official Agent and the same typed host peer.
4. Complete C's generated Ping64 C echo and active C API/Zephyr/Wi-Fi validation;
   resolve or explicitly account for its size-profile failure without a new port.
5. Select compatible host router/RMW versions, then align C/D Zenoh configuration
   where supported. Freeze TCP_NODELAY, executor behavior, buffers and differences.
6. Close each candidate's 100-attempt correctness gate, archive its exact firmware,
   config, map, compiler flags and resource report. Only then consider 5 × 10,000
   runs and the second message size.

The board was left running the **UDP control**, not a candidate firmware.
Credentials remain in ignored `.local/` files with mode 0600. No GitHub repository,
commit, PR, upstream message or publication was created.
