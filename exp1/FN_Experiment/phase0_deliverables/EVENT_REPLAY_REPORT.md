# Phase 0 Independent Cold-Process Disk-Only Event Replay Report

- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)
- Replayed events from clean `S00_initial`: **11 / 11 events**
- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **PASS**
- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `7e4ea1456243c88b...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `df497531f416e2bb...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `d3219ace9156866e...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `0411a218345ec8c7...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `b1a04d88ae52c796...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `03890e2669fddc9a...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `49aa8d51692b2d5f...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `50f8e46dc4c5ea47...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `1c8e954fdd93c526...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `8dacb4d404e15f9f...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `f92213cff8738a8e...` |
