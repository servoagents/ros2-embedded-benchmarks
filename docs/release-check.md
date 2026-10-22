# Release check — 2026-10-22

A fresh clone rebuilt A4 with a new Python environment, 32 pinned Git sources,
verified patches/blobs, the declared SDK and externally supplied credentials.
Only Git objects and checksum-verified vendor blobs came from explicit caches;
no previous build products were reused. The host container used its locked
registry digest. The working tree was clean at validation.

The new image passes the deployment contract and TLS-aware admission. It commits
433,488 bytes of RAM; adding the 16,384-byte application reserve leaves
128 bytes under the 450,000-byte contract. TLS is 2,576 bytes. Heap backing,
stack reservations and linked regions are recorded in the resource reports.
Runtime stack/heap margins were not measured for this new image.

New image SHA-256: `f34d30b893c7e893084b8fb392120d16d1a6ab99bcf998115004bf0cf2bad34a`.
This image was not flashed or hardware-qualified. It does not replace either
original A4 image or inherit its measurements.

Validation passed:

- 25 library tests, two summary tests and the C++ accounting test.
- Reconstructed ROS host and ESP32-C6 builds from the fresh clone.
- Three host peer cycles, 300/300 echoes and shutdown; this is a smoke test.
- Deterministic unrepaired freelist failure, repaired conservation/concurrency,
  and ASan/UBSan checks.
- Logging boundary, partial-record, concurrency, reentrancy and fatal-path checks
  at 64, 512 and 2,048 bytes; 27 upstream logging tests passed.
- 960 public evidence files verified; all 562 earlier and 608 A4 original frozen
  file hashes still match. Original source/overlay manifests also match.
- Active C/C++ formatted with clang-format 18.1.8; shell syntax checks passed.
  ShellCheck was unavailable.

[Build records](../reports/release-check-2026-10-22/manifest.json) include exact
source/tool references, configuration, static resource reports and validation
logs. Personal build paths are replaced with placeholders; binaries and
credentials are excluded. The original radio-state gate is not satisfied by the
laptop's current power settings; no new radio campaign was run.

The local pilot tag packages source and evidence. Nothing was pushed; Cyclone
upstream work and the website remain deferred.
