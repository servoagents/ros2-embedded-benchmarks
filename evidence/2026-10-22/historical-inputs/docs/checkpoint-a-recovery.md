# ESP32-C6 A recovery checkpoint — 2026-10-22

**A now completes real typed Ping64 exchanges, but neither bounded recovery profile passes repeated peer lifecycle qualification. No A pilot was run.** B0/C0 images, observations and the original 562-file pilot freeze remain unchanged.

Work is local on `benchmark/a-recovery-20261022`, with isolated pinned Cyclone/ros2_zephyr checkouts and explicit recovery patches. No commits, pushes or publication. Firmware and ELF archives remain ignored because they contain local Wi-Fi credentials.

## Results

| Profile | Libc heap | TLS | Physical RAM + 16 KiB reserve | Outcome |
|---|---:|---:|---:|---|
| A0 frozen | 92 KiB | 4,112 B | 449,568 B | Reproduced discovery failure |
| A2-layout | 92 KiB | 2,576 B | 449,568 B | Layout measurement only, unchanged stacks |
| A2-log512 trace | 111.5 KiB | 2,576 B | 449,520 B | Initial 100/100 and return exchanges; allocation failure on third return/departure |
| A2-log512 trace OFF | 111.5 KiB | 2,576 B | 449,568 B | Built/admitted; lifecycle gate prevents qualification/pilot |
| A3 native-sync trace | 117 KiB | 2,576 B | 449,296 B | Initial 100/100 and return exchanges; allocation failure on third return/departure |

All are below the 450,000-byte comparison contract. A3 retains POSIX threads and the same five Cyclone worker slots. A2/A3 retain rcutils TLS/diagnostics, normal RTPS discovery, receive capacities, canonical generated type, topics, QoS, one pending request, 10 ms nominal period, 500 ms deadline, two-second settle and no warmup. The fixed generated graph profile is unchanged from A0. The ordinary host still advertises its ROS infrastructure endpoints.

This is not a latency comparison. Successful 100-attempt records embedded in failed lifecycle trials do not qualify the image. The long campaign, Ping256, A's 1,000-attempt pilot, and further optimization remain gated. Zenbedded E and C1 latency investigation are deferred as requested.

## What was established

- The original 8,224-byte request is an 8,192-byte Cyclone receive buffer plus 32-byte header, allocated before releasing the prior buffer. ROS and middleware accounting share the same libc heap; payload counters omit wrapper headers, allocator metadata and other consumers.
- A0 tracing and an unchanged-binary repeat also failed on a smaller built-in endpoint sample allocation. First-failure order varies; the original failure and its hash remain intact.
- R2 found no justified configuration-only transfer. ISR TLS was not double-counted; vendor stacks were already counted inside the kernel heap. Idle vendor free space was not repurposed.
- R3 reduced only the declared Cyclone diagnostic capacity, default still 2,048 and experiment 512. The measured 1,536-byte TLS reduction recovered 19,968 linked bytes across thirteen static stack instances. `.tbss` supplied no extra linked credit. Execution budgets and all margins stayed unchanged.
- Logging tests passed at 2,048/512/64 bytes: nine nonfatal regressions per size, plus sanitizer-checked boundaries/truncation/partial lines/concurrent logging/nested bounded termination and real subprocess fatal termination. Production abort policy is unchanged.
- R4 reused the existing native-sync implementation only after A2 failed. Linked caller and source audits justified reducing unused POSIX mutex/condition pools to their upstream defaults of five. The eleven native synchronization regressions passed on this C6, including contended timeout mutex ownership, once, reader/writer behavior and cleanup/reinitialization.

## Remaining failure

The 15-second lifecycle interval exceeds the pinned 10-second participant lease. A separate A2 probe with **75 seconds** of idle time also showed growth and failed; extending the wait did not resolve it.

| Trial | Quiescent allocated bytes after initial / return 1 / return 2 | Failure snapshot |
|---|---|---|
| A2, 15 seconds | 73,284 / 75,864 / 78,672 | First failure log truncated by runner; raw host records retained |
| A2, 75 seconds | 72,668 / 75,476 / 78,284 | Allocated 107,344; free 2,652; largest block 148; aligned request capacity 136 |
| A3, 15 seconds | 78,580 / 81,160 / 83,968 | Allocated 113,440; free 2,104; largest block 132; aligned request capacity 120 |

The complete A2 failure backtrace resolves to `serdata_builtin_new -> dds__builtin_make_sample_endpoint -> dds__builtin_write_endpoint -> ddsi_delete_proxy_writer -> ddsi_handle_sedp_dead_endpoint`. It requests 392 payload bytes, 400 including the wrapper, aligned to 16. Cleanup itself needs memory. The final failed request is **not** the total deficit needed to finish discovery/recovery.

The repeated roughly 2.8 KiB / 18-block retained increment warrants an allocation-owner/lifetime investigation; it is not yet proven to be a specific cache or leak. A3's larger embedded native synchronization objects also increase runtime arena use, so its static pool savings do not translate directly into equivalent free heap. No receive buffers, endpoint behavior, or discovery state were removed to conceal the failure.

Before the explicit error probe, the failed A2/A3 lifecycle trials had a lowest observed watermark of 568 bytes. A later A3 diagnostic confirmation exposed **88 bytes on main**, first appearing in the `error-path` snapshot and persisting through shutdown: this independently fails the unchanged 256-byte policy. No margin was lowered. These instrumented results do not establish the corresponding trace-free watermark. The required ten cycles, three successful fresh boots, abrupt peer-loss cleanup and trace-free smoke/pilot were not completed because the lifecycle/stack gates failed.

## Evidence and reproduction

- [Allocation investigation](a-recovery-allocation.md)
- [Measured per-stack ledger](a-recovery-stack-ledger.md)
- [Native-sync audit](a-recovery-native-sync.md)
- Parent pins: `config/sources.lock.json`; recovery overlay: `config/a-recovery.lock.json`
- Patches: `patches/a-recovery/`; scripts: `build_a_recovery.sh`, `build_a3_recovery.sh`, `test_a_logging.sh`, `a_recovery_peer.py`, `qualify_a_lifecycle.py`
- Local raw evidence: `results/A0-trace-*`, `results/A0-recheck-*`, `results/A2-lifecycle/`, `results/A2-retention-probe/`, `results/A3-lifecycle/`, `results/A3-sync-regression-*`
- Private exact-image/source archives are listed by the corresponding `results/*-archive.txt` files.

Build scripts select pinned sources and explicit profile IDs. Pre-flash admission is still mandatory. The recovery runner records the actual recovery image hash rather than A0's image. Pilot mode requires a separate qualified recovery freeze; none exists at this checkpoint. Earlier B/C observations are later-run RF references only, not a controlled repeated comparison with these trials.

## Diagnostic counter correction and teardown evidence

Review found that the diagnostic-only realloc counter was read without its metrics lock. The final tracer now samples each domain's counters under the same lock as updates. Heap traversal was already locked; heap and domain snapshots remain separate, explicitly non-atomic observations. Earlier trace images and source snapshots are archived.

The final diagnostic image (`158bf6bbd169228f33a8e68af3b26fe52f728e306b29968b5a809939f1bb062a`) still commits 432,912 bytes, with 2,576-byte TLS. A short confirmation completed initial exchange plus three returns, each 100/100, then the exercised error path and supported whole-context shutdown. Quiescent allocated bytes continued increasing: 77,020 → 79,600 → 82,408 → 85,216. Shutdown released **all libc allocations**: zero allocated blocks, ROS/middleware payloads and wrapper blocks zero, one coalesced free block. This narrows the unresolved issue to retained state during a running context; it does not prove a specific owning cache or rule out a lifecycle defect. The same test exposed the 88-byte main error-path margin above. The final full lifecycle repeat (`results/A3-final-lifecycle/`) failed on **return cycle 4**, before completing the ten-cycle gate. This time it captured the original **8,224-byte receive-buffer request** with lock-consistent diagnostics: libc allocated 106,572 bytes, free 8,872, largest physical free block 6,356, allocator-aligned capacity 6,344; the wrapper requested 8,232 bytes. Total free space exceeded the requested payload, but no eligible contiguous block could fit it. The immediate contiguous shortfall was 1,888 bytes; that is not a measured complete-discovery heap requirement. The MCU ended halted after the failure; serial and host test processes are closed.
