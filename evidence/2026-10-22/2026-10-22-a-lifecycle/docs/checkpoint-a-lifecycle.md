# ESP32-C6 lifecycle repair checkpoint — 2026-10-22

A4 fixes the cause of the repeated-peer retained-memory increment. Both diagnostic
and trace-disabled images pass the exercised lifecycle and stack gates. The
frozen trace-disabled pilot also completed 1,000/1,000 echoes. Previous A3,
B0 and C0 images, manifests and reports remain frozen.

## What changed

Cyclone's double freelist could strand free objects in a different thread's
partial magazine. The C6 accumulated nine transmit-message objects and nine
backing allocations per peer: exactly 2,808 charged bytes / 18 blocks. On a cache
miss, the repair now reuses objects from other partial magazines before asking
the heap for new memory. No live-message lifetime or discovery semantics change.

Main's backing stack also increases by 512 bytes, with an explicit 8,704-byte
execution budget. Libc remains 119,808 bytes and the kernel heap 65,536 bytes.
The trace-disabled image commits 433,488 bytes; with the 16,384-byte application
reserve it uses 449,872 of the 450,000-byte contract. No receive-buffer pool was
needed for the exercised workload.

The production change is [the small freelist patch](../patches/lifecycle/reuse-partial-magazines.patch).
The complete ownership ledger, cache bounds and reproduction details are in
[the retention report](lifecycle-retention.md). The [upstream draft](../reports/lifecycle-upstream/draft.md)
is local and has not been submitted.

## Validation

| Check | Result |
| --- | --- |
| Regression against original cache lookup | Fails: reusable object stranded in another partial magazine |
| Fixed regression | Pass; 800,000 concurrent operations and full/partial magazine conservation |
| ASan and UBSan | Pass |
| Same-version host, original behavior | 100 cycles, 10,000 echoes; eventually 234,657 tracked bytes |
| Same-version host, fixed behavior | 100 cycles, 10,000 echoes; last 50 cycles exactly 97,849 bytes / 350 blocks |
| C6 tracing enabled | 10 peer returns, 3 fresh boots, abrupt-loss cleanup/recovery, 1,400/1,400 echoes |
| C6 tracing disabled | 20 peer returns, 3 fresh boots, abrupt-loss cleanup/recovery, 2,400/2,400 echoes |
| Smallest observed stack margin | 568 bytes with heap tracing; 552 bytes without |
| Main error-path margin | 600 bytes in both modes |
| Trace-enabled steady peer-absent libc allocation | 74,296 bytes; all tracked libc allocations freed on context shutdown |
| Trace-disabled free-object caches | Stable at 12 transmit objects plus 3 serialized-data objects and 1 WHC node in the final first-boot snapshots |

Every matched peer-absent snapshot verifies proxy absence and drains the actual
GC queue. The abrupt-loss injection kills a peer only after a discovered proxy
has been observed, then waits for removal and GC before attempting recovery.

The first trace-disabled ten-return run completed communication and shutdown,
but its cache grew from 7 to 12 objects too late to meet the five-stable-snapshot
check. It was not qualified or frozen. The same firmware then passed the extended
twenty-return campaign. Both records remain available; no success-only selection
or image change is hidden.

The image retains dormant UART stack/owner diagnostic commands for exercising
these gates; heap allocation tracing is disabled. No owner snapshots or UART
commands are requested during the pilot's measurement interval.

## Frozen 1,000-attempt pilot

All 1,000 echoes returned, with no application timeouts, publish errors or
unexpected samples. Host application RTT (nearest-rank quantiles): median
9.136 ms, p95 15.072 ms, p99 26.820 ms, maximum 136.845 ms. Actual send rate was
89.857 Hz; 39 scheduling opportunities were missed under the unchanged
one-outstanding-request protocol. No warm-up samples were removed.

The UART log includes vendor Wi-Fi send-error messages despite the successful
application-level run. Existing boot digest, filesystem and POSIX-thread warnings
are also preserved in the raw logs. This repair does not claim a warning-free
platform; those diagnostics were not hidden or treated as a benchmark failure
when all measured application and resource checks passed.

## Identities and reproducibility

- Trace image: `7e322a18e89961b4d23e3411882216b202cdae08679479e2996cc392895f2347`.
- Trace-disabled image: `b6ec9c8ce0e655601336dd3a5f10e9fcab284573f5f15cc733f11f9eaa19d67f`.
- Source overlay: `config/lifecycle.lock.json`, separate from previous manifests.
- Pilot freeze: `results/A4-pilot-freeze.json`; source, image, host, protocol and
  radio checks run before and after the pilot.
- Typed peer and protocol remain canonical Ping64, best effort, volatile,
  depth one, one outstanding request, 10 ms opportunities, 500 ms timeout,
  two-second discovery settling, zero warm-up samples, two Wi-Fi legs.

```sh
python3 scripts/verify_sources.py
python3 scripts/verify_a_recovery.py
python3 scripts/verify_lifecycle_sources.py
python3 scripts/freeze_lifecycle_pilot.py --verify
```

The benchmark remains the future repository boundary, with private credentials,
dependencies and raw build trees ignored. Complete isolated source patches are
provided for reconstruction. The lab-specific environment setup still needs
packaging before extraction to a standalone public repository.

## Comparison policy

B0/C0's existing short-run pilots are preserved. They have not thereby passed
A4's repeated-lifecycle requirements, and C0 retains its previously documented
recovery limitations. The later A4 pilot is not a simultaneous, repeated,
controlled-RF comparison against those runs. Do not rank deployment readiness or
claim a general performance winner from these observations. The finite stack
and lifecycle exercises are not a proof of worst-case resource safety.
