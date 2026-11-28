# Phase 0 Independent Cold-Process Disk-Only Event Replay Report

- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)
- Replayed events from clean `S00_initial`: **11 / 11 events**
- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **PASS**
- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `9b8df4079b694b02...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `c58821c7e4f5da53...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `fd91ad5969bd7ba5...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `8be5ac547f90c53c...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `becb2e41453540b7...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `f3aa57ffb6e9ea09...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `da7cea39a1240696...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `ccf363948b5d326a...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `acbd94854e573cec...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `671aa65856171a53...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `075e552b8cbbee93...` |
