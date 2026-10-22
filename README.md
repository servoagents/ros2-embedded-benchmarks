# ROS 2 embedded benchmarks

Reproducible embedded ROS 2 experiments, with source locks, resource budgets and
raw observations. The first experiment is a typed Ping64 echo on an ESP32-C6.
This repository contains pilot evidence, not a middleware performance ranking.

The Linux host sends one request at a time. The MCU returns the same typed
message. Host application RTT includes both wireless legs, middleware and
scheduling. Required Agents and routers are part of each candidate's topology.
Timeouts remain censored observations; they never enter RTT percentiles.

| Profile | Integration | Retained evidence |
| --- | --- | --- |
| A0/A2/A3 | ros2_zephyr / Cyclone investigations | Failed resource or lifecycle gates |
| A4 | ros2_zephyr, native synchronization, POSIX threads, compiler TLS | Lifecycle qualification and one 1,000-attempt pilot |
| B0 | micro-ROS / Agent | Earlier 1,000-attempt pilot; A4 lifecycle test not run |
| C0 | nano-ROS / router | Earlier 1,000-attempt pilot; recovery limitations retained |

A4 returned 1,000/1,000 pilot echoes. Its 433,488 bytes of committed RAM plus a
16,384-byte application reserve leave 128 bytes under the 450,000-byte contract.
That is contract headroom, not runtime free heap. The original trace-disabled
image passed 20 peer returns, three boots and abrupt-loss recovery. An earlier
10-return trial failed the cache-stability gate despite successful communication.
All of these records, including warnings and failed trials, remain in `evidence/`.

## Reconstruct A4

See [reconstruction](docs/reconstruction.md) for prerequisites and commands.
Active firmware uses the pinned ros2_zephyr release profile. Resource admission
is implemented in that dependency; this repository invokes it. Benchmark-only
ownership diagnostics are a separate patch.

The formatted release is a new build, distinct from the frozen A4 firmware.
Credentials, build outputs and firmware images stay outside Git. Building or
passing static admission does not qualify a new image for a pilot.

## Inspect the evidence

```sh
bash scripts/check.sh
python3 scripts/verify_evidence.py
```

[Evidence provenance](docs/evidence.md) identifies original images, source
relationships, sanitization and limitations. [Lifecycle reproduction](docs/lifecycle.md)
explains the deterministic host regression and hardware procedure. Historical
source records under `evidence/` are archival text, not maintained copies of
library tools.

No upstream PR or public repository has been created by this release. The local
`pilot-2026-10-22` tag identifies the packaged evidence. Later controlled campaigns
must run candidates anew under one policy; do not pool these separate pilots.
