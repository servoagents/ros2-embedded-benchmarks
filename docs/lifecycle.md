# Lifecycle reproduction

Cyclone's double freelist has a local magazine, shared full magazines and other
threads' partial magazines. The old pop path could miss reusable objects in
those other partial magazines. The repair checks them after a local/shared miss,
holding one magazine lock at a time. It does not evict live objects or raise
heap limits. The cold path uses blocking locks; this is not a latency bound.

```sh
python3 scripts/prepare_freelist.py
bash scripts/check_freelist.sh
```

The test explicitly requires `DDSI_FREELIST_DOUBLE`. It checks a deterministic
cross-thread partial-magazine miss, 800,000 concurrent operations, conservation
of 32 objects and reuse across 600 objects in full/partial magazines. The
unrepaired control must fail with the expected stranded-object diagnostic.
The repaired test also runs with AddressSanitizer and UndefinedBehaviorSanitizer.
These are host regression checks on the integration pin, not an upstream result.

For the full ROS host harness, first run `scripts/build_host.sh`. Inside the
locked host container, source `/opt/ros/kilted/setup.bash` and
`build/install64/local_setup.bash`, then run `build/lifecycle-host/lifecycle_repro OUTPUT_DIRECTORY CYCLES`
from the repository root. Mount only the host executables and output directory;
keep credentials and firmware outside the container.
The archival 100-cycle baseline/fixed observations are in `evidence/`.

For a new C6 lifecycle qualification, build and admit the image, flash it using
Zephyr's ESP32 runner, and copy `config/host-cyclone-A.xml` to
`.local/host-cyclone-A.xml`. Set its Wi-Fi interface and MCU address. Set
`BENCH_WIFI_INTERFACE` and `BENCH_SERIAL_PORT`; host Wi-Fi power saving must be
off. The credentials remain in `.local/network.json`.

```sh
BENCH_A_PROFILE=A4-release BENCH_A_PROBE_OUTPUT=results/A4-release-lifecycle \
  python scripts/exercise_a_lifecycle.py
python scripts/qualify_lifecycle_result.py A4-release \
  results/A4-release-lifecycle results/A4-release-qualification.json
```

The runner exercises peer removal, GC completion, returns, abrupt loss, fresh
boots, shutdown and an API error path. Preserve unsuccessful attempts. Review
stack margins and cache stability together with raw logs. New pilots are blocked
by the runner until a separate reviewed qualification/freeze is added. This
release does not transfer the original image's hardware qualification to a new
build.
