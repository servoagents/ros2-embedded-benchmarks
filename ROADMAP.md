# Project status

The repository currently publishes one reproducible ESP32-C6 A4 build path
and archived A/B/C pilot evidence. The existing pilots used different
qualification coverage and do not establish a middleware ranking.

## Open issues

- The rebuilt A4 image passed static admission and host checks but has not
  been flashed or qualified on hardware.
- B0 and C0 have not passed the A4 lifecycle procedure.
- The A4 resource contract has only 128 bytes of static RAM headroom after
  its application reserve. That is not a runtime heap margin.
- Historical evidence is kept byte-for-byte for provenance. The maintained
  documentation is under `docs/`; archival records can contain earlier
  working terminology.

## Planned work

1. Qualify a new A4 image on hardware, including runtime stack and heap
   margins, before accepting new measurements.
2. Run A, B and C under the same payload, radio policy, host setup, sample
   count and lifecycle gates.
3. Publish raw attempts, censored timeouts, image hashes and resource
   reports alongside any comparative result.
