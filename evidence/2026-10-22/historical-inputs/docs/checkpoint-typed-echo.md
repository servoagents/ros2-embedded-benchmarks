# Typed ESP32-C6 checkpoint — 2026-10-22

B (official micro-ROS) and C (nano-ROS) each passed 100 typed Ping64 exchanges,
then one 1,000-attempt pilot on the same physical ESP32-C6 unit. Every reply was
valid and timely; neither pilot recorded corruption, duplicates, late replies,
unexpected replies or publish errors. A's unchanged-feature Cyclone profile
reached startup but exhausted its middleware heap during host discovery. D,
Xtensa, native DDSRT and diagnostic-buffer experiments remain deferred.

The [original checkpoint](checkpoint.md) is unchanged. The
[qualification design](qualification-design.md) explains the source review,
stack coverage, explicit profile adjustments and ROM image investigation.
[Raw observations and machine-readable evidence](../reports/2026-10-22/checkpoint.json)
are included under `reports/2026-10-22/`; local images, full boot/build logs and
archives remain in ignored `results/` because firmware embeds Wi-Fi credentials.

## One short pilot per qualified profile

| Tested profile | Valid / attempted | RTT p50 | RTT p95 | RTT p99 | Maximum RTT | Actual sends/s |
|---|---:|---:|---:|---:|---:|---:|
| B: official micro-ROS, XRCE/UDP, official Agent | 1000 / 1000 | 7.80 ms | 13.30 ms | 24.78 ms | 61.81 ms | 93.02 |
| C: nano-ROS C API, Zenoh/TCP, official Kilted router | 1000 / 1000 | 52.00 ms | 57.46 ms | 66.87 ms | 144.29 ms | 19.21 |

These are application RTTs from one host monotonic clock. They include the host
RMW, Agent/router where applicable, both wireless legs and MCU processing.
They are not one-way latency, a repeated campaign, or estimates of an inherent
library cost. C uses Rust `nros-relwithdebinfo` (opt-level 2, debug 1, LTO off,
16 codegen units); Zephyr C/C++ uses the size profile. B uses the official
module's size-oriented build. Optimization and internal resource choices differ.

Both pilots used generated Ping64 (uint32 sequence + 60 payload bytes), one
application publisher/subscriber pair, best-effort/volatile/keep-last depth 1,
one pending request, nominal 10 ms period and 500 ms deadline. Discovery is
followed by the same two-second settling interval. Pilots have no warmup and
exactly 1,000 attempts; missed opportunities do not create catch-up bursts.
C's longer RTT therefore reduces its actual send rate. Raw timeouts would be
censored, not counted as 500 ms RTT samples. Quantiles use nearest rank.

Pilot order was C then B, each after a fresh boot. Builds were idle. Only the
candidate's required host service ran. Both used the same AP, channel 7
(2442 MHz), laptop Wi-Fi → AP → MCU Wi-Fi, with power saving disabled. The
freeze check matched BSSID, frequency and laptop power state before and after
each run. MCU startup RSSI was -36 dBm for C and -30 dBm for B. RF interference
was not controlled. Earlier channel-8 and laptop-power-saving-ON observations
are not pooled with these pilots.

## Image and resource evidence

| Profile | Programmed bytes | Physical RAM committed | Additional common app reserve | Linked TLS template | Smallest observed free stack during qualification |
|---|---:|---:|---:|---:|---:|
| A, failed discovery | 1,158,032 | 433,184 | 16,384 | 4,112 | Not qualified |
| B, qualified | 760,864 | 277,968 | 16,384 | 16 | 744 |
| C, qualified | 946,864 | 429,328 | 16,384 | 8 | 696 |

RAM includes actual fixed heap backing, stack backing, reserved pools and SRAM
region holes. Dynamic use inside those heaps is not added again. A's full TLS
copies remain inside its explicitly increased thread stacks; B is not forced to
reserve A's stacks. All profiles use the same 256-byte finite-path qualification
margin policy and explicit preflash execution budgets. The stricter earlier
full-campaign margin proposal has not been established; full campaigns remain
disabled. Watermarks are observations, not maximum-stack proofs.

Frozen firmware SHA256:

- B: `29418ceb338c9314f9b280cce545b7468391928c50294f1062ab1112e114adcb`
- C: `e9647dd0505cc86a626386f2ba1031bf5a952b0b419bc3223aefb664a78ea0ab`
- A failure: `9fdbe67e9100eac9146eaae4aeb3cf6dfac296cd7d5d8e4de11fd7c66384950e`

`results/pilot-freeze.json` freezes both qualified images, ELF/configuration,
installed host/Agent files, source/patch manifest, service settings and radio
identity. Its checksum is included in the public checkpoint. The 72 repository
revisions remain pinned; explicit local patches are checksum-locked separately.

## Candidate-specific outcome

**B:** Effective rcutils CMake cache confirms `RCUTILS_NO_THREAD_SUPPORT=ON` and
`RCUTILS_AVOID_DYNAMIC_ALLOCATION=ON`, as requested by the upstream module.
The thread-local macro becomes empty. The linked ELF contains ordinary BSS
symbols for the error state and flags; diagnostic storage was not eliminated.
Initialization, synchronous UDP transport, executor, publishing, error handling
and cleanup all enter ROS on main. Linked background workers do not enter
rcutils. Startup, traffic, controlled Agent loss and cleanup were exercised,
with complete system/vendor/ISR stack reports outside timing. The official
Agent used its pinned upstream XRCE/spdlog superbuild without source patches.

**A:** Corrected static admission covers main, idle, logger, workqueues,
networking, ESP timer, vendor Wi-Fi, ISR and all five reserved Cyclone thread
slots. Generic Zephyr thread creation is unchanged. The final profile reserves
64 KiB kernel/vendor heap and 92 KiB libc/middleware heap, preserving diagnostics
and POSIX DDSRT. It leaves 432 bytes under the 450,000-byte RAM contract after
the 16 KiB common application reserve. During host discovery, an 8,224-byte
allocation failed at 76,435 live middleware payload bytes and a 77,011-byte
payload high-water mark; allocator overhead/fragmentation is additional.
**A does not fit this C6 resource contract with the tested diagnostic and
threading profile and adequate heap capacity for this workload.** This is not
proof that every possible Cyclone configuration is impossible. Static admission
allowed qualification; it did not override the runtime failure. A has no pilot.

**C:** The active firmware uses generated typed C API serialization,
publisher/subscription and executor through the official Zephyr module. Its
post-Iron type hash matches Kilted's generated Ping64 hash. Supported capacity
knobs reserve two node slots, one callback/pub/sub, 128-byte sample buffers,
three 8 KiB transport workers and a 16 KiB main stack. Opaque ABI assertions
remain enabled and the earlier failed MinSizeRel case is retained.
Two narrow integration patches were required: propagate the configured domain
into the embedded C executor, and forward the selected ROS edition to the
Zenoh backend as the official non-Zephyr image helper already does. The app also
sets its edition before Zephyr module configuration. No raw Zenoh echo substitutes
for typed ROS. Earlier discovery failures and a 0/100 wire-format failure remain
recorded. An extended earlier idle run exposed reconnection task-slot exhaustion;
post-cleanup network-buffer warnings were also retained. These pilots establish
short-run typed functionality, not reconnection or prolonged-shutdown robustness.

## Shared platform and remaining work

The unit identifies as ESP32-C6 QFN40 rev 0.2, 8 MB flash, 40 MHz crystal, running
at 160 MHz. `esp32c6_devkitc/esp32c6/hpcore` boots it; commercial board name and
physical markings remain unverified and are not inferred from the build target.

The ROM SHA warning was reproduced byte-for-byte from each final binary.
Zephyr's esptool `--ram-only-header` layout sets hash-appended byte 23 to zero,
then places hidden padding/flash segments after the RAM checksum. This ROM still
compares the following 32 bytes as a digest; those bytes are a padding header,
not an appended hash. Computed and reported values agree, XOR checksums are
valid, and esptool verified the flashed bytes. No checks were disabled. This
does not claim full-image ROM SHA protection.

Validation passed: measurement tracker tests, Python censoring/accounting tests,
seven resource-verifier regression tests, script syntax checks, all 72 source
pins/patch hashes, combined admission and hardware gates for B/C, and the
credential scan of public files. Pilot raw observations are exported separately
from private binary archives. Nothing was published or committed.

The full five-by-10,000 campaign and Ping256 remain unrun. Before that stage,
resolve the stricter campaign margin policy, radio controls and repeated-run
protocol; treat any smaller Cyclone diagnostic profile as a separate experiment.
The board retains B's frozen image. Both task-specific host services are stopped
and the serial port is released.
