# A recovery: allocation investigation (2026-10-22)

A0 remains the frozen failed profile. Work is isolated on `benchmark/a-recovery-20261022`, with separate pinned local dependency clones and build directories. B0/C0 and their earlier pilot freeze are unchanged. This is an ongoing recovery record, not qualification.

## R1: actual allocator and discovery

The original 8,224-byte request resolves to `ddsi_rbuf_alloc_new`, pinned Cyclone `src/core/ddsi/src/ddsi_radmin.c:432`: `sizeof(struct ddsi_rbuf)` (32) plus the configured 8,192-byte receive buffer. The call chain is `ddsi_rmsg_new -> ddsi_rbuf_new -> ddsi_rbuf_alloc_new`, on the receive thread. The replacement is allocated before releasing the previous buffer; outstanding message references can retain the old buffer. This is a malloc, not a realloc.

DDSRT's allocation hook calls `middleware_allocate`, then `ros2_zephyr_allocate`. Its 8-byte allocation header makes the original libc request 8,232 bytes. Both ROS and middleware accounting domains use the same common-libc arena (94,208 backing bytes); they are not separate heaps. The request reaches Zephyr's `sys_heap_aligned_alloc` with 16-byte alignment under `z_malloc_heap_mutex`. Failure injection is disabled. The separate kernel heap holds vendor Wi-Fi and dynamic thread allocations and cannot lend its free space to libc.

The fixed diagnostic snapshots traverse the pinned heap layout under the caller's existing heap lock; formatting occurs after unlocking. No tracer allocation is introduced. The diagnostic image uses 433,136 committed bytes versus A0's 433,184 (layout/log-routing changes make the net delta -48, not an assumed tracing surcharge). Stack reservations are identical. Domain counters are sampled after the heap snapshot and are not an atomic cross-domain census. The original trace's ordinary snapshots used alignment 8; its failure snapshot uses the actual allocation alignment 16. Later recovery snapshots use 16 for libc.

| A0-trace phase | Libc allocated | Total free | Largest physical free block | Allocated blocks |
|---|---:|---:|---:|---:|
| After Wi-Fi | 0 | 94,108 | 94,108 | 0 |
| ROS ready, before host | 63,512 | 28,216 | 27,156 | 362 |
| Discovery failure | 88,868 | 1,976 | 396 | 497 |

The managed extent is 94,200 bytes, excluding the final sentinel from the 94,208-byte backing. Allocator metadata and chunk headers also consume capacity. At failure the largest 16-byte-aligned free payload was 392 bytes, insufficient for the observed 392-byte middleware request plus its 8-byte wrapper (400). This later first failure occurred on `dq.builtins`, rather than the original receive-buffer call. It proves simultaneous near-exhaustion and fragmentation, not that the original 8,224-byte failure had this exact snapshot.

At that snapshot ROS payload was 1,012 bytes in 24 wrapper blocks and middleware payload 80,404 in 467 blocks. Those 491 wrappers add 3,928 bytes. Six allocated libc blocks are outside these wrappers; the remaining 3,524 allocated bytes mix their storage and rounding/alignment overhead. No exact attribution of those six blocks is claimed. Other linked libc callers include libc/POSIX runtime and stdio; middleware payload counters alone cannot determine arena capacity. `SYS_HEAP_ALLOC_LOOPS=3` bounds searching, but the observed largest block cannot fit the request regardless of search effort.

Kernel heap at ROS startup: allocated 28,672, free 36,576, peak 30,908 bytes. This is not evidence that its idle free bytes can safely be transferred during traffic or recovery.

Because instrumentation changed the first failing request, the unchanged A0 binary was re-admitted, reflashed and repeated (`A0-recheck-*`). Its SHA-256 still equals `9fdbe67e9100eac9146eaae4aeb3cf6dfac296cd7d5d8e4de11fd7c66384950e`. It again panicked during discovery, this time on a 392-byte request with middleware live/high-water 80,540. First-failure order varies even without tracing. Neither run completed the typed exchange.

Passive RTPS capture (`A0-discovery.pcap`, 66 frames; decoded text retained) found exactly two participant GUIDs: MCU `011045aa:5cd2870d:223eb2da`, host `011031e3:c721f5d2:92652c27`. The host advertised six application/infrastructure endpoints: writer/reader for `ros_discovery_info`, a type-description response writer and request reader, Ping64 writer and Pong64 reader. Its endpoint IDs were 00000403, 00000504, 00000603, 00000704, 00000803, 00000904. Built-in participant, publication, subscription and participant-message writer/readers were advertised; the host additionally advertised type-lookup request/reply pairs. The MCU failed before a complete endpoint inventory was captured. There was no unrelated ROS daemon; Agent/router were stopped. The ordinary host's type-description service is retained consistently with B/C.

## R2 decision

Skip A1-config: no justified configuration-only transfer was found. The eight static system thread stacks and five Cyclone reserved slots count TLS exactly once; the ISR has none. The vendor dynamic stack is already inside the kernel heap and is not added to physical RAM again. Vendor minimum reservations and recovery demand prevent interpreting idle kernel free space as disposable backing. Execution budgets and common reserve remain intact.

## R3 intervention

Reuse only the existing log-capacity option and truncation-termination fix from the local Cyclone experiment, adapted to the locked source context. Default remains 2,048; A2 explicitly selects 512. rcutils, POSIX synchronization/threads, worker count, discovery and receive capacities are unchanged. First measure TLS with unchanged stacks, then reclaim only that measured difference and transfer actual linked savings to libc. A larger libc target is a tested hypothesis, not a guarantee of sufficient discovery capacity.

The unchanged-stack A2-layout ELF measures TLS 2,576 bytes and physical RAM 433,184 bytes: reducing `.tbss` does **not** free additional physical backing in this linker layout. Eight system thread stacks plus five reserved Cyclone slots recover 13 × 1,536 = 19,968 bytes. The first A2 target is therefore 114,176 bytes (111.5 KiB) of libc, not 112 KiB. Dynamic Wi-Fi stack reduction improves free space inside the unchanged kernel heap and earns no second linked credit. All other execution budgets and 256-byte margins are preserved.

Host logging validation: nine nonfatal tests at each of 2,048/512/64, plus the added ASan/UBSan boundary, long truncation, partial-line, four-thread, nested-sink bounded-termination and subprocess SIGABRT tests. The pinned upstream `fatal_aborts` test aborts under this host test runner; its signal/longjmp-based machinery is excluded from the nonfatal selector and replaced by the controlled child-process fatal checks, not by a change in production abort policy. Independent nested-message retention is not promised by this logger. Logs: `A2-logging-tests-qualified.log`; the earlier runner-selection failures are retained.

## A2 hardware outcome (qualification incomplete)

Initial discovery and the first two departure/return cycles each completed 100/100 canonical exchanges. The third return also produced a completed 100-attempt host record, but the MCU then reported an allocation failure. The diagnostic runner stopped immediately and initially truncated that failure line; the first incomplete failure log is retained, and a separate repeat drains the complete error output. A successful host record is not sufficient to pass this lifecycle gate.

After initial departure, cycle 1 and cycle 2, libc allocated bytes were 73,284, 75,864 and 78,672, with 15 seconds of quiescence each. This is not a bounded retained set. A separate 75-second diagnostic idle probe exceeds both the 10-second lease and the 60-second discovered-locator prune default; it is intended to distinguish delayed cleanup from persistent retention, not to silently relax the common qualification procedure. The 30-second DSGracePeriod applies to cloud discovery service endpoints and is not an explanation for this direct-peer setup.

The trace-free A2 image is built and statically admitted, but remains **unqualified and unpiloted**. The conditional native-sync audit is recorded separately. B/C files and all 72 original source pins were reverified unchanged.

For subsequent trace images, `aligned` is computed from the pinned allocator's actual worst-case padding request (`align - chunk_header_bytes`), before splitting. It is an upper bound on allocatable request size from the largest block, subject to the allocator's bounded search, rather than the original tracer's purely geometric aligned span.

The 75-second A2 repeat failed on a 392-byte built-in endpoint sample during proxy-writer deletion: allocated 107344, free 2652, largest physical block148, allocator-aligned request capacity136, requested400 including wrapper. The retained growth persisted beyond the longer timer window. Final tracing reads domain/realloc counters together under their metrics lock; earlier counter reads were not synchronized, so domain block estimates from those images are secondary evidence. The heap snapshots themselves used the correct arena locks throughout.
