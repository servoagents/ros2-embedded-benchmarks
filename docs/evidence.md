# Evidence and source provenance

`evidence/2026-10-22/manifest.json` records the hash of every original record and
its public copy. Wi-Fi credentials, SSIDs and the access-point MAC are redacted; personal absolute
paths use placeholders. Host observation archives are expanded into text files.
Excluded archives/binaries are listed by hash. Sanitization does not remove
warnings or unsuccessful trials. Nested historical manifests still describe
their original private inputs; use `scripts/verify_evidence.py` for public copies.

The archive retains A0/A2/A3 failures, B0/C0 pilots and both A4 lifecycle attempts.
Original source inputs are text evidence under `historical-inputs/`, with their
original formatting. They are not executable copies of the maintained tools.
The original private workspace and credential-bearing firmware remain unchanged.

| Original A4 artifact | SHA-256 |
| --- | --- |
| Trace enabled | `7e322a18e89961b4d23e3411882216b202cdae08679479e2996cc392895f2347` |
| Trace disabled | `b6ec9c8ce0e655601336dd3a5f10e9fcab284573f5f15cc733f11f9eaa19d67f` |

The trace-disabled image's 1,000-attempt pilot had no warm-up removal, one
outstanding request and 10 ms scheduling opportunities. Median RTT was
9.136167 ms, p95 15.071607 ms, p99 26.820291 ms and maximum 136.844990 ms.
Actual send rate was 89.8566 Hz, with 39 missed opportunities. These are one
profile's observations over two Wi-Fi legs, not repeated comparative results.

The 10-return trace-disabled trial communicated successfully but failed the
cache-stability gate. The same image's extended 20-return trial completed
2,400/2,400 echoes across returns, boots and recovery; the final eight cache
snapshots held 12 transmit objects. Its minimum observed unused stack was
552 bytes. Main's exercised error path retained 600 bytes.

The host baseline retained 2,808 charged bytes per peer cycle: nine 120-byte
transmit objects, nine 168-byte backing allocations and allocator overhead.
The fixed 100-cycle run's final 50 snapshots held 97,849 bytes in 350 blocks.
A separate 24-byte POSIX cleanup allocation remained after shutdown. This
supports a finite cache-reuse diagnosis, not proven unbounded leakage.

Source-to-image mapping is layered:

1. `historical-inputs/config/sources.lock.json` records initial source revisions
   and patch hashes; `a-recovery.lock.json` records A2/A3 additions.
2. `historical-inputs/config/lifecycle.lock.json` records the complete A4
   ros2_zephyr, Cyclone and C RMW overlays and firmware/runner inputs.
3. `historical-inputs/results/A4-pilot-freeze.json` binds the original source,
   effective configuration, image and host inputs to the A4 pilot.
4. `config/reconstruction.lock.json` describes this release: published native
   synchronization pin, separate logging/cache patches, formatted library
   integration and benchmark diagnostics. Its new image is a separate artifact.

A4's smaller TLS template comes from the 512-byte diagnostic buffer. Main's
additional backing and explicit 8,704-byte execution budget are separate from
the freelist repair. The fixed libc arena remains 119,808 bytes and kernel heap
65,536 bytes. Static backing and runtime high-water observations are distinct.

Vendor Wi-Fi send warnings and prior boot digest, filesystem and thread warnings
remain in the logs. B0/C0 have not passed A4's full lifecycle procedure. A changed
payload, tuning setting or middleware version creates a new profile and requires
new admission and relevant qualification gates. Upstream contribution and website
publication are deferred.
