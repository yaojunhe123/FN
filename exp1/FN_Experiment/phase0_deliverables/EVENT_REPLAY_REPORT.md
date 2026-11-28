# Phase 0 Independent Cold-Process Disk-Only Event Replay Report

- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)
- Replayed events from clean `S00_initial`: **11 / 11 events**
- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **PASS**
- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `407444c712bf5b79...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `a1e91287cf307207...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `cbea0f827561c201...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `fafffb847916413d...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `7ed0dc9456b7ae66...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `cccd80e0b3d88aa5...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `0d309e38fe7f2364...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `f8059044208eb12f...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `b2dad46651f51b4a...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `9ac68c42304b2016...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `e444db32eee28334...` |
