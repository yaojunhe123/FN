# Phase 0 Independent Cold-Process Disk-Only Event Replay Report

- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)
- Replayed events from clean `S00_initial`: **11 / 11 events**
- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **PASS**
- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `1baa75c249d1b519...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `e0ad6fe02958b038...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `411c3ca88c5b69be...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `723bd9fc419a9ecf...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `01d9730b6253507c...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `3da579db2c28c7cf...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `d2e4f5faf81d0293...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `b0e015eaf25f592e...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `59261f067a18ec06...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `f13a50cabe768515...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `5b114372aeef1418...` |
