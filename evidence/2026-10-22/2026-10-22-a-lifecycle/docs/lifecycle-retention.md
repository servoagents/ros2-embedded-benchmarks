# Cyclone lifecycle retention: ownership and repair

The A4 investigation starts from the final counter-lock-corrected A3 profile
(image `158bf6bbd169228f33a8e68af3b26fe52f728e306b29968b5a809939f1bb062a`).
It leaves the original source manifest, A recovery overlay, and B0/C0 freezes intact.
No heap increase, receive-buffer pool, graph/history limit, context reset between
peers, native-thread conversion, or Zenbedded work is part of this repair.

## Independent stack correction

Only main's backing stack increases from 11,136 to 11,648 bytes. Logging remains
512 bytes; TLS remains 2,576 bytes; the five Cyclone stack slots remain 11,136
bytes each. Libc remains 119,808 bytes and the kernel heap remains 65,536 bytes.

| Stack-only image | Linked RAM | With 16,384-byte reserve | Error-path main unused |
| --- | ---: | ---: | ---: |
| A4-stack-trace | 433,424 | 449,808 | 600 |
| A4-stack | 433,488 | 449,872 | 600 |

A4 explicitly budgets 8,704 bytes of main execution stack, plus TLS, alignment,
sentinel allowance and the 256-byte policy margin. `admit_lifecycle.py` verifies
that complete budget; it does not treat the added 512 bytes as unspecified slack.

Both pass the 450,000-byte static contract and the measured 256-byte margin
policy. Both completed the canonical 100-echo probe and context shutdown. The
88-byte error-path watermark was therefore not merely tracing overhead.
Watermarks cover exercised paths and do not establish a worst-case stack bound.

## Exact target ownership ledger

The unmodified cache behavior in `A4-owner-trace` gives these matched snapshots.
Each follows `LIFECYCLE_STATE proxies=0 gc_drained=1`; the latter waits for
Cyclone's actual GC request count to drain. The normal peer and context are
unchanged. No built-in readers are added for observation.

| After successful peer run | Libc allocated | Heap blocks | Cached xmsgs | Cached serdata | Cached WHC nodes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 76,480 | 396 | 16 | 3 | 1 |
| 2 | 79,288 | 414 | 25 | 3 | 1 |
| 3 | 82,020 | 431 | 34 | 3 | 1 |

The run-1 to run-2 difference accounts for the entire previously unexplained
2,808-byte / 18-block increment:

| Retained group | Payload / blocks per cycle | Owner | Creation | Release/reuse event | Why retained |
| --- | ---: | --- | --- | --- | --- |
| `struct ddsi_xmsg` | 9 × 120 = 1,080 bytes / 9 | `gv->xmsgpool->freelist.inner[0]` | Discovery/control transmit, `ddsi_xmsg_allocnew` | `ddsi_xmsg_free` returns object to cache; next allocation should reuse it | Allocating thread searches a different partial magazine |
| `ddsi_xmsg_data` and inline payload | 9 × 168 = 1,512 bytes / 9 | Each cached xmsg's `data` | Same allocation site | Reused with xmsg; actually freed by `ddsi_xmsg_realfree` | Parent xmsg stays cached |
| Allocator charge beyond DDS payload | 216 bytes / same 18 blocks | ROS allocator header and heap rounding | Those allocations | Same lifetime | 12 additional charged bytes per block |
| **Total** | **2,592 payload + 216 = 2,808 bytes / 18** | | | | |

Run 3 still adds nine cached xmsg pairs, while the remaining non-cache state
shows a net decrease of 64 payload bytes (76 charged bytes, one block), giving
a total increase of 2,732 bytes / 17. This probe does not assign that decrease
to an individual object.
That variation is kept in the raw record; it is not folded into the recurring
xmsg group. The associated serialized-data objects have zero reference count
and do not grow in these target snapshots. No unexplained net slope is accepted
in the repaired qualification run.

The cache owns *free* transmit objects, not live remote endpoint references.
`ddsi_xmsg_free` already releases serialized payload and address-set references.
`ddsi_xmsg_reinit` resets their message state when reused. The printed source GUID
is the local participant's stale message header, not an outstanding remote owner.
Host logs record remote GUIDs and allocation IDs/generations independently.

## Why this happens

The selected implementation is `DDSI_FREELIST_DOUBLE`: four thread-assigned
magazines, each holding 256 objects, plus a shared list of full magazines.
The old `ddsi_freelist_pop` checks only the calling thread's magazine and the
shared full-magazine list. A different thread can return many objects into a
partial magazine while the allocating thread repeatedly misses and allocates.
The C6 exhausts its small heap before the stranded magazine fills sufficiently
to become visible through the shared list.

This is bounded retention rather than a missing final free. The existing
`max=2048` setting is not a strict global 2,048-object limit: partial magazines
are additional storage. For this exact implementation and max, the shared list
can hold 1,792 objects and four partial magazines another 1,024, or 2,816 cached
xmsgs. That bound is inappropriate as a practical embedded working set. The fix
does not change this maximum or drop any protocol data; it makes already free
objects reusable earlier.

## Source audit and host reproduction

Pinned Cyclone: `2f0d07d241f62f7121749b46721049e4dea5c58b`, with the preserved A3
logging/native-sync overlay. Pinned C RMW: `039e85860dc6032d51bd25dc552e5bdbbb0e686a`
and the existing fixed-wait-set patch. The host's C RMW source was checked against
the effective target staged source. This is the C RMW, not the desktop C++ RMW.

This profile creates a participant, a graph guard condition, and the two
application endpoints. It does not create built-in or ROS graph readers. Its
`dds_take` uses caller-owned sample storage, so there is no outstanding borrowed
sample to return. Reader-history caps and loan-return changes are inapplicable.
The local entity/key-map and proxy GC reference paths were inspected before the
allocation-generation evidence identified the freelists.

`tests/lifecycle/main.c` uses the same C RMW, canonical generated Ping64 type,
QoS, and normal ROS peer. The logical MCU context stays alive for all 100 cycles.
The host substitutes loopback/domain 74 or 75 for Wi-Fi/domain 73, uses POSIX
synchronization, 64-bit pointers, and Debug instrumentation. Effective Cyclone
feature headers match the target. These runs establish ownership and lifecycle
behavior; their sizes and latency are not MCU benchmark results.

The host-only allocator records monotonic allocation IDs, creation cycle, size,
address, and call stack. It does not equate an address reused by malloc with an
old allocation. Target snapshots contain no allocation database and allocate no
trace storage. Cached object addresses from host ownership snapshots were
matched back to allocation generations: the old transmit allocations are owned
by the reported freelists. Depending on thread-to-magazine assignment, host
serialized-data caches show the same retention mechanism as well.

| 100-cycle host run | First absent snapshot | Last absent snapshot | Last 50 cycles |
| --- | ---: | ---: | --- |
| Original reuse behavior | 117,109 bytes | 234,657 bytes / 1,111 blocks | 234,329–234,657 bytes |
| Partial-magazine reuse fix | 96,065 bytes | 97,849 bytes / 350 blocks | Exactly 97,849 bytes / 350 blocks |

Each run completes 10,000 canonical echoes and checks proxy absence plus GC
completion each cycle. After context shutdown, both have only the same 24-byte,
generation-zero POSIX thread-cleanup registration, released at thread teardown;
its stack is `ddsrt_thread_cleanup_push -> lazy_create_thread_state`. It is not a
peer-cycle allocation. The target returns all tracked libc allocations at context
shutdown.

## Repair and regression

`patches/lifecycle/reuse-partial-magazines.patch` changes the empty-cache path
only. After releasing the local and shared locks, it inspects other magazines,
holding one mutex at a time, and borrows one free object if available. Local and
full-magazine fast paths are unchanged. There is no new storage, no eviction of
live objects, no double locking, and no change to receive-buffer reference counts.
The cold path can take up to three additional locks; desktop throughput under
heavy contention remains a consideration for upstream review.

`tests/lifecycle/freelist_regression.c` deterministically assigns producer and
consumer to different magazines. It fails against the original implementation.
The repair passes that check, 800,000 concurrent push/pop operations with object
conservation, and a 600-object full/partial-magazine test. AddressSanitizer and
UndefinedBehaviorSanitizer pass. The 100-cycle host regression and target
qualification exercise the complete discovered-peer lifecycle.

The standalone upstream draft is local only. Diagnostic owner-report functions
are separate from the proposed production patch. No report or patch has been
sent or published.

## Evidence and commands

Raw artifacts remain under ignored `results/` and `build/`; the publishable
report export is credential-free. An early owner-run attempt launched before
Wi-Fi readiness reports `available=false`; it is preserved and excluded from
successful-run counts. The three `A4-owner-cycle*-ready`/cycle2/cycle3 runs are
investigation data, not performance pilots.

```sh
bash scripts/build_lifecycle_host.sh
python3 scripts/run_lifecycle_host.py results/new-host-100 --cycles 100
build/lifecycle-host/freelist_regression
ASAN_OPTIONS=detect_leaks=1 build/lifecycle-host/freelist_regression_sanitized
source scripts/env.sh
bash scripts/build_a_lifecycle.sh A4-fixed-trace
python scripts/admit_lifecycle.py build/A4-fixed-trace results/new-admission.json
# Flash only after successful admission; use a fresh result directory.
west flash -d build/A4-fixed-trace --skip-rebuild
BENCH_A_PROFILE=A4-fixed-trace BENCH_A_PROBE_OUTPUT=results/new-lifecycle \
  python scripts/exercise_a_lifecycle.py
python scripts/qualify_lifecycle_result.py A4-fixed-trace results/new-lifecycle \
  results/new-qualification.json
```
