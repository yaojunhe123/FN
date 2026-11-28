# Phase 0 Event-Chain Incremental Replay Report

- Replayed from clean `S00_initial`: **11 / 11 events**
- All pre/post SHA-256 chain links & Kraft prefix-free roundtrips verified: **PASS**

| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Kraft Prefix-Free | Post State SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `FIX_E00` | `OrganCommitted` | PASS | PASS | PASS | `65926f55a3b03f76...` |
| 1 | `FIX_E01` | `ProofAccepted` | PASS | PASS | PASS | `86f503df9e63b7dc...` |
| 2 | `FIX_E02` | `HypothesisCreated` | PASS | PASS | PASS | `f1f7323e2f66d2e1...` |
| 3 | `FIX_E03` | `CounterexampleFound` | PASS | PASS | PASS | `5d7123d61a997210...` |
| 4 | `FIX_E04` | `StructureRejected` | PASS | PASS | PASS | `c3a837f53227953a...` |
| 5 | `FIX_E05` | `QuotientCreated` | PASS | PASS | PASS | `6003d5d60a3425c2...` |
| 6 | `FIX_E06` | `ClosureDiscovered` | PASS | PASS | PASS | `3ed2080633c7214c...` |
| 7 | `FIX_E07` | `OperatorSynthesized` | PASS | PASS | PASS | `3b477244cf9e7cd2...` |
| 8 | `FIX_E08` | `ProofAccepted` | PASS | PASS | PASS | `92a8dbc0c25cc080...` |
| 9 | `FIX_E09` | `StructureSuperseded` | PASS | PASS | PASS | `0ca1363913b18559...` |
| 10 | `FIX_E10` | `LearningPolicyChanged` | PASS | PASS | PASS | `b6625085445685be...` |
