# Phase 0 Independent Cold-Process Disk-Only Event Replay Report

- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)
- Replayed events from clean `S00_initial`: **11 / 11 events**
- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **PASS**
- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `430e3aa1ee8addf9...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `806e8948198f1d59...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `0e6a7c907d36bdee...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `f9a087e7675c411f...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `c1c5063387f53d7c...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `f0eb10ed4a3838e6...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `cc7cd314af2afd55...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `60f7956e64ba5848...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `9c17b1f36fa4b79d...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `5dd3c2441f2d0d4e...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `722afa9d7a7868ff...` |
