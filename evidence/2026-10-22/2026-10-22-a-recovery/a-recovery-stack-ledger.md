# A2 measured stack backing

Old/new TLS upper reservations: 4,119 / 2,583 bytes; other architecture/alignment/sentinel bound 99 bytes; common margin 256 bytes. ISR has no TLS.

| Stack | Old backing | Old TLS upper | Execution | New TLS upper | New backing | Delta |
|---|---:|---:|---:|---:|---:|---:|
| main | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |
| idle | 4992 | 4119 | 512 | 2583 | 3456 | 1536 |
| system workqueue | 7552 | 4119 | 3072 | 2583 | 6016 | 1536 |
| logger | 5504 | 4119 | 1024 | 2583 | 3968 | 1536 |
| network management | 5888 | 4119 | 1408 | 2583 | 4352 | 1536 |
| network RX | 5888 | 4119 | 1408 | 2583 | 4352 | 1536 |
| TCP workqueue | 5888 | 4119 | 1408 | 2583 | 4352 | 1536 |
| ESP timer | 7552 | 4119 | 3072 | 2583 | 6016 | 1536 |
| ISR (no TLS) | 2048 | 0 | 1536 | 0 | 2048 | 0 |
| vendor Wi-Fi minimum (A explicit provider) | 7552 | 4119 | 3072 | 2583 | 6016 | 1536 |
| Cyclone reserved slot 0 | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |
| Cyclone reserved slot 1 | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |
| Cyclone reserved slot 2 | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |
| Cyclone reserved slot 3 | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |
| Cyclone reserved slot 4 | 12672 | 4119 | 8192 | 2583 | 11136 | 1536 |

The vendor row is its audited minimum argument (3072 execution bytes). The actual vendor-selected execution size on this board is 3584, so observed backing changes 8064 -> 6528. Both are dynamic allocations inside the unchanged 65536-byte kernel heap and contribute **zero additional linked savings**.

Eight static system stacks and five reserved Cyclone slots recover 19968 linked bytes. ISR is unchanged. `.tbss` shrink gives no extra linked-span credit in A2-layout. Libc gains all 19968 bytes: 94208 -> 114176. Instrumented physical RAM is 433136; adding the 16384 application reserve gives 449520 / 450000. The trace-free image must be measured separately.
