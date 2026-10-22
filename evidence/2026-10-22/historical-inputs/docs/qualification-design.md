# Qualification additions, 2026-10-22

The earlier checkpoint is retained unchanged. This stage uses the tested ESP32-C6
QFN40 revision 0.2, 8 MB flash, 40 MHz crystal and 160 MHz CPU. The commercial
board name and physical markings have not been supplied. The proven DevKitC HP
core target is an explicit assumption, not a marketing identification gate.

Both laptop and MCU use the same AP, with two wireless legs. Laptop address is
192.168.0.248; MCU DHCP previously assigned 192.168.0.99. NetworkManager's test
connection has `802-11-wireless.powersave=2`; reactivation and `iw ... get
power_save` verified OFF. Previous power-saving-ON samples remain separate.

## Resource admission

`scripts/admit.py` combines the physical-RAM inventory, actual programmed image
size, linked TLS sizes/alignment, static stack symbol sizes, vendor allocation
paths, reserved pools and linked thread/workqueue creation callers. Unknown
coverage rejects admission. An admitted image is eligible only for controlled
qualification; observed watermarks are required before a pilot. The flash script
recomputes admission for the actual image immediately before flashing.

The equation is backing >= TLS (including alignment) + architecture/stack
initialization overhead + execution budget + margin. The common margin policy
is 256 bytes. Execution budgets differ by thread role. On this target arch_esf
is 80 bytes; allowance also includes up to 15 bytes of SP alignment and a
4-byte sentinel. These conservative allocations are not measured worst-case
call-depth proofs. ISR backing has no TLS copy. Stack watermark filling and
sentinel detection stay enabled in qualified images. Reports are emitted only
before readiness or on serial commands after the host timing window.

The vendor Wi-Fi size provider's linked disassembly has four possible results:
3072, 3584, 6144 or 6656 bytes. `pp_create_task` passes its result as the third
argument to the OS adapter; the adapter forwards it unchanged to
`k_thread_stack_alloc` and `k_thread_create`. The allocation comes from the
already counted system heap. ESP timer has separate static backing. Generic
thread creation is unchanged. No Bluetooth task is linked. Network TX has no
worker backing in the selected zero-TX-traffic-class profile; sends execute in
the caller. RX, TCP, management, logger, idle, main and system workqueue are
covered separately. Runtime thread enumeration checks the actual population.

A's old image is rejected. Its explicit `stacks.conf` reserves its 4112-byte
TLS template plus padding, overhead, per-role execution and margin. Only A
wraps the vendor Wi-Fi *size provider*, retaining the vendor execution budget
and adding explicit TLS/overhead/margin. Its five Cyclone worker slots remain
statically reserved even when fewer workers run. POSIX thread-control objects
are separate from that backing. `pthread_attr_init` can briefly allocate a
1024-byte default stack from the system heap before Cyclone replaces it with
its explicit static stack; this temporary allocation never runs a thread and
must not be treated as an executable 1024-byte stack. No generic creation API
silently inflates allocations.

## B: single ROS execution thread

The effective rcutils cache contains `RCUTILS_NO_THREAD_SUPPORT=ON` and
`RCUTILS_AVOID_DYNAMIC_ALLOCATION=ON`, as selected by the pinned official module.
`rcutils/macros.h` defines `RCUTILS_THREAD_LOCAL` to nothing. The five
`gtls_rcutils_*` source definitions in `src/error_handling.c` cease to be TLS.
Four remain visible as ordinary BSS symbols in the linked image; the unused
thread-initialization flag is eliminated. Diagnostic state is not eliminated. The linked TLS template remains
small because those diagnostic objects are global, not because diagnostics were
shrunk.

Application initialization, executor dispatch, echo publish, Agent ping and
cleanup all execute on main. The official UDP transport does synchronous
socket/connect/send/poll/recv calls on that caller; it creates no worker.
XRCE multithreading is disabled in the effective generated config. The linked
image contains no ROS-originating thread creation path. Network/Wi-Fi/timer
workers use Zephyr/vendor logging and kernel facilities, not rcutils. Their
callbacks deliver packets to sockets; the main thread subsequently enters
RMW/rcl/rcutils. This justification is specific to this application and exact
build; adding a concurrent ROS caller invalidates it.

The Agent is built from the original pinned Kilted checkout, with upstream's
v3.0.1 XRCE Agent and spdlog 1.9.2 superbuild choices. An attempted system logger
build failed due to fmt API incompatibility; its log is retained. No Agent
source compatibility patch was applied. Build script uses upstream defaults.

## ROM digest warning

`scripts/image_audit.py` parses the exact binary header and ROM-visible segment
lengths, verifies the XOR checksum, computes SHA256 through its aligned checksum
footer and records the next 32 bytes. On the saved UDP image, digest offset is
75072; computed SHA is exactly the ROM's `cb79e50a...7b2d20`. The next bytes are
exactly its reported `00000000b0da0000...` expected value: a hidden padding
segment header, not an appended hash. Byte 23 (`hash_appended`) is zero.

Pinned Zephyr passes `--ram-only-header` to esptool 5.4.0. Its `cmds.py` explicitly
sets append_digest false; `bin_image.py` writes RAM segments/checksum first and
then hidden padding/flash segments. `esptool image-info` validates the checksum.
Thus the tested C6 ROM still emits a digest comparison warning for this
intentional simpleboot layout despite the zero flag. This is an experimentally
verified format/ROM interaction, not evidence of a failed write. Flash-byte
verification remains enabled. Neither digest checking nor boot messages have
been suppressed. This explanation does not claim full-image ROM SHA protection.

## Fairness

Normalize typed workload, endpoint count, QoS, timeout, host measurement code,
physical unit, radio topology and margin policy. Do not normalize internal
thread counts, heaps or raw stack bytes across different architectures. A's
extra TLS reservation is not imposed on B. Native DDSRT, Xtensa, diagnostic
buffer experiments and candidate D remain paused. C uses the working
`nros-relwithdebinfo` profile; the failed MinSizeRel evidence remains intact.
Nano-ROS names its supported post-Iron hash convention `jazzy`; compatibility
with the Kilted peer must be demonstrated rather than inferred from the label.
Mixed Rust/C optimization qualifies functionality only, not a size-normalized
performance comparison. Full 5x10000 campaigns remain gated; once two candidates
qualify, each gets one separately archived 1000-attempt pilot.


## Hardware-driven profile adjustments

B's logger is 1536 bytes; its measured minimum unused space was 744 bytes across
startup, traffic, Agent loss and cleanup. A's logger execution allocation was
raised to 1024 bytes after the original 384-byte estimate proved insufficient;
its total backing is 5504 bytes including TLS, overhead and margin. A's libc
heap is now 94208 bytes with a separate 65536-byte kernel/vendor heap.
The earlier 16384-byte arena exhausted during Cyclone XML configuration;
61440 failed creating entities, and 77824 failed during host discovery at
65952 live payload bytes (allocator overhead/fragmentation is additional).
These changes rebalance existing heap backing without shrinking diagnostics. The 16 KiB application reserve is retained for every candidate.
The corrected C6 resource verifier agrees with the independent physical-memory
inventory and its existing seven regression tests pass.

C's original active build exceeded SRAM by 256464 bytes. Its official capacity
settings now describe one callback, two node slots (application and internal
executor support node), one publisher and subscriber, 128-byte
serialized-sample buffers (Ping64 needs 68), depth one and a 4096-byte graph
cache. The default large-payload pool is zero because no large message is used.
The Rust optimization profile and opaque-size assertions are unchanged. Hardware
startup then exposed the third background TX-flush task: reserve three 8192-byte
worker slots and a separate 16384-byte main stack. No generic thread-creation
size has been modified. Reserved pools are charged even when unused.

Zephyr's ESP simpleboot enters `z_cstart` directly and bypasses the RISC-V reset
routine's ISR watermark fill. `diagnostics.c` adds an application PRE_KERNEL_1
hook to initialize that watermark before driver initialization. It avoids any
live stack frame with a 256-byte exclusion if SP is inside the ISR buffer. The
loader uses a separate DRAM_STACK_START stack, which is outside these runtime
measurements. No zero-filled ISR result is reported as an observed margin.

Keep one `serial_session.py` connection open throughout a boot/run/diagnostic
sequence. Reopening CP210x can glitch its reset lines even when initial DTR/RTS
values are requested; earlier truncated/failed sessions are retained. Commands
are sent only after the host process completes. `s` reports stacks, `x` checks
Agent loss and cleans up B, `e` exercises A's rcutils diagnostic error path, `q`
performs normal cleanup, and `exit` closes the serial session.

A retained final-B startup run returned 98/100: the first two sends timed out,
with no corruption/duplicates/late replies; an unchanged repeat returned 100/100.
The final common host setup includes a fixed 2-second post-match settling phase
before timing, recorded in run.json and applied to A, B and C. This separates
initial discovery qualification from the eventual pilots; it does not erase the
startup losses or imply loss-free operation in general.

## C: embedded C executor domain correction

The pinned `packages/api/nros-c/src/executor.rs` copied `support.domain_id`
into the Rust executor inside `#[cfg(target_os = "linux")]`. Its embedded
executor therefore retained domain 0 while the legacy publisher used domain 73.
The support context and generated type hash were correct. The explicit patch
`nano-ros-c-executor-domain.patch` moves only that domain assignment outside
the Linux block. The backend selector/environment handling stays Linux-only.
The exact source revision, optimization and opaque ABI assertions are unchanged.
The host uses explicit Zenoh client mode connected to the pinned router.

Both A and C can log Zephyr's `tid ... is in use!` after `pthread_attr_destroy`:
the pinned POSIX implementation attempts `k_thread_stack_free` on the supplied
static stack and receives EBUSY while its thread is active. The running stack
is not freed. This warning is retained; it is distinct from fatal stack errors.
C's earlier extended idle session also exhausted task slots during reconnection;
no reconnect robustness claim is made from a short successful exchange run.

The first domain-correct C image matched both endpoints but returned 0/100.
Its actual Cargo command still selected `ros-humble`: the application set
`NROS_ROS_EDITION` after Zephyr module configuration. Moving the setting before
`find_package(Zephyr)` fixed the API side. Inspection of the generated image
Cargo.toml then showed that the Zephyr wrapper also omitted the backend edition
feature. `nano-ros-zephyr-backend-edition.patch` applies the same descriptor-driven
forwarding already used by `cmake/NanoRosImageCrate.cmake` in its script entry.
The final manifest explicitly selects `ros-jazzy` for `nros-rmw-zenoh`, as well
as for the C API. Neither patch changes serialization or opaque object sizes.

A's final 92 KiB libc / 64 KiB kernel heap profile reached startup with all five
Cyclone threads, then failed during host discovery: an 8224-byte middleware
allocation failed with 76435 live bytes and a 77011-byte payload high-water mark.
Its 433184 committed physical bytes plus 16384 application reserve leave only
432 bytes under the 450000-byte contract. This tested unchanged-feature profile
does not fit the contract with adequate heap capacity for the host discovery
workload. Static admission was permission to qualify, not runtime qualification.
This is not a claim that every possible Cyclone configuration is impossible.
The failed images and logs remain local, and A is excluded from the pilot.
