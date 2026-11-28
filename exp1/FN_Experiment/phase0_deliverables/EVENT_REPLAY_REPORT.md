# Event-Level Disk-Only Hash-Chain Replay Report (exp1)

- Events Replayed from `S00_initial/genome.fngenome` + `event_stream.jsonl`: `13`
- Final State Match: `PASS` | Mid-History (seq 5 == fixture_pre): `PASS`

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_organ_birth_slow` | `OrganBirth` | PASS | PASS | PASS | `d6d6bb2a575c1165...` |
| 1 | `ev01_ossify_0` | `OrganOssified` | PASS | PASS | PASS | `e51ea268779aa188...` |
| 2 | `ev02_cert_0` | `CertAttached` | PASS | PASS | PASS | `07bb29272bee8876...` |
| 3 | `ev03_route_0` | `RouteUpdated` | PASS | PASS | PASS | `b40561f5d10704b6...` |
| 4 | `ev04_rng_search_pre` | `RngSearchAdvanced` | PASS | PASS | PASS | `f78e3b9e12f8c80d...` |
| 5 | `ev05_organ_birth_fast` | `OrganBirth` | PASS | PASS | PASS | `ef0cbbd087f5d2b0...` |
| 6 | `ev06_cert_1` | `CertAttached` | PASS | PASS | PASS | `c2d1cf54adccc05c...` |
| 7 | `ev07_algebra_0` | `AlgebraRegistered` | PASS | PASS | PASS | `0c470b90f0cfb49c...` |
| 8 | `ev08_law_learned` | `LawLearned` | PASS | PASS | PASS | `1f9dd0022f169860...` |
| 9 | `ev09_counterexample_resolved` | `CounterexampleAdded` | PASS | PASS | PASS | `4ec55535d061404d...` |
| 10 | `ev10_supersede_0_and_reroute` | `OrganSuperseded` | PASS | PASS | PASS | `4bd2af017442342f...` |
| 11 | `ev11_route_to_1` | `RouteUpdated` | PASS | PASS | PASS | `1a2dd249205b4f15...` |
| 12 | `ev12_learner_evolved` | `LearnerEvolved` | PASS | PASS | PASS | `9dd4a0527d43bc89...` |
