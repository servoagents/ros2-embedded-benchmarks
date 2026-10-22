# Frozen measurement contract

The source plan supplied on 2026-10-22 is implemented as `benchmark-c6-v1`.
The machine-readable protocol is `config/campaign.json`. No performance
campaign starts until platform, typed interoperability and resource gates close.

## What is held constant

Same physical C6, firmware board target, Zephyr commit plus declared platform
patches, HAL/Wi-Fi blobs, SDK/GCC, clock, power, placement and access point.
Same canonical message, topics, application entity counts and requested QoS:
Best Effort / Volatile / Keep Last 1. Same callback-immediate echo and host C++
executable. Shared network buffers and Wi-Fi power saving disabled. One message
type per size-specific image. No per-message UART logging, TLS transport,
DDS Security, sensors, timer-driven replies or application work.

The first hardware control used **both laptop and MCU over Wi-Fi**, after the
laptop was moved to the test AP. This is a qualification topology, with two
wireless legs. Prefer Ethernet from the laptop to the same AP for the comparison;
otherwise retain two legs consistently and label every result accordingly.
Laptop Wi-Fi power saving was observed ON during qualification. Record it,
AP channel, RSSI and host service versions at
run time. Do not carry a channel/RSSI observation forward as a permanent fact.

A/B/C are complete-system comparisons: A uses direct RTPS/UDP, B the official
micro-ROS XRCE/UDP transport and Agent, C nano-ros/Zenoh TCP and router.
TCP retransmission differs from UDP even with identical requested ROS QoS.
C/D will only be described as transport-matched after Zenoh-Pico revision,
router, TCP_NODELAY and applicable buffers are aligned or differences recorded.
The present nano-ros Zenoh fork differs from ros2_zephyr's pinned Zenoh-Pico;
D is deferred, not silently treated as matched.

Use each stack's supported code generation, executor and transport. No manual
bytes under a Zenoh key count as a typed ROS echo. Preserve A's deployment
compiler, prepared executor and existing wait-set reuse; DDSRT synchronization
stays POSIX. The nano target patch selects the C6's RV32IMAC/ILP32 ABI. A separate recorded correctness patch propagates the configured domain into its C executor on embedded targets.
Do not undertake a new backend or platform port as part of this checkpoint.

## Timing and failure accounting

Qualification: 100 attempted requests. Later campaign: 200 warmup attempts,
10,000 measured attempts, five independent firmware restarts per candidate/size.
At most one pending request, nominal 10 ms period, 500 ms response deadline.
`t0` is directly before `publish`; `t1` is the first response callback operation.
Both come from `std::chrono::steady_clock` in the same PC process.

Late, duplicate, unexpected and corrupt replies have explicit event records.
A timeout is right-censored and never enters an RTT percentile as 500 ms.
Do not replace missing replies with extra successful trials. The host records
missed nominal opportunities and actual send rate. There is no catch-up burst.
Corrupt content does not release the pending request. A persistent host counter
reserves a new sequence range per run. Count availability failures separately.

Percentiles use empirical nearest rank over valid timely replies, per run.
Always report counts/losses with percentiles. RTT includes host scheduling,
serialization, the Agent/router where used, radio and MCU execution. Never halve
it and call it measured one-way delay. Do not pool five runs and pretend their
individual packets are independent replicates. Rotate candidate order by block.

## Resources and admission

`resources.py` understands the C6 HP SRAM and LP SRAM regions from the actual
linker map. Flash mappings and scratch IDT space are not added to physical RAM.
Report programmed `.bin` bytes separately from ELF file size and loadable
sections. Count linked region spans, including holes, `.noinit`, stacks, pools,
network buffers and heap backing. Do not add heap/pool high-water use a second
time. Record a dynamically committed heap tail separately when configured.
The ESP loader's printed "libc heap size" is not by itself proof of a separate
allocation when a fixed Zephyr malloc arena is selected.

The TLS probe defaults to an all-remaining-RAM libc arena; its committed total
is therefore not comparable to a candidate footprint. Shared network firmware
uses explicit heap reservations. TLS copies occupy thread stack reservations;
the template is not multiplied and added again. Every full firmware still needs
its own TLS/usable-stack admission and observed minimum stack margins under
normal and failure paths. Passing the small TLS probe does not close that gate.

For this functional checkpoint and its short pilots, every exercised runtime
stack must retain at least 256 bytes, in addition to explicit preflash TLS,
architecture and execution budgets. This is a finite-path qualification rule,
not proof against every call path. The earlier proposed full-campaign rule
(25% usable space and at least 512 bytes) has not been demonstrated; the full
campaign remains disabled. Changing a qualified image invalidates its gate.
Watermark support remains linked in pilot images, with printing strictly outside
the timing window; there is no unqualified second "latency" firmware.

Keep raw evidence locally: source/toolchain/host manifest, effective config,
ELF/map/image/checksums, startup and completion logs, raw observations and summary.
No current control or host-only fixture result is a candidate performance row.
