# Event-Level Disk-Only Replay Report (exp3)

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_birth_10000` | `OrganBirth` | PASS | PASS | PASS | `f5523fd7486f5523...` |
| 1 | `ev01_cert_10000` | `CertAttached` | PASS | PASS | PASS | `01d6483893df7421...` |
| 2 | `ev02_birth_10001` | `OrganBirth` | PASS | PASS | PASS | `a9d0b523c84ffe2b...` |
| 3 | `ev03_cert_10001` | `CertAttached` | PASS | PASS | PASS | `f02107cd2f24cfc4...` |
| 4 | `ev04_birth_poly_schema` | `OrganBirth` | PASS | PASS | PASS | `8dd8ced233a6c2cc...` |
| 5 | `ev05_birth_compose_10005` | `OrganBirth` | PASS | PASS | PASS | `1d617f137845752d...` |
| 6 | `ev06_cert_compose_10005` | `CertAttached` | PASS | PASS | PASS | `fbb748c759fc25be...` |
| 7 | `ev07_cross_merge` | `CrossDomainMerged` | PASS | PASS | PASS | `8f3380588b5d6d23...` |
| 8 | `ev08_algebra_r1` | `AlgebraRegistered` | PASS | PASS | PASS | `b12556e031a868ce...` |
| 9 | `ev09_birth_instantiated_10003` | `OrganBirth` | PASS | PASS | PASS | `85ad1b5c3b15f0f9...` |
| 10 | `ev10_cert_10003` | `CertAttached` | PASS | PASS | PASS | `d84689536a37d092...` |
| 11 | `ev11_route_10003` | `RouteUpdated` | PASS | PASS | PASS | `6aa71d9a406d7468...` |
| 12 | `ev12_transfer_bind` | `TransferBound` | PASS | PASS | PASS | `1a4277a178bbf991...` |
| 13 | `ev13_birth_full` | `OrganBirth` | PASS | PASS | PASS | `6ef90f91b5441aeb...` |
| 14 | `ev14_cert_full` | `CertAttached` | PASS | PASS | PASS | `7c7655bb5e90f7da...` |
| 15 | `ev15_birth_pisort` | `OrganBirth` | PASS | PASS | PASS | `8b5307377b8d56d2...` |
| 16 | `ev16_cert_pisort` | `CertAttached` | PASS | PASS | PASS | `9777eeef6467013b...` |
| 17 | `ev17_birth_qstep` | `OrganBirth` | PASS | PASS | PASS | `55e11f42a3f7ab27...` |
| 18 | `ev18_cert_qstep` | `CertAttached` | PASS | PASS | PASS | `6643fbf9a4739c8b...` |
| 19 | `ev19_birth_obs` | `OrganBirth` | PASS | PASS | PASS | `6d41c80fe2b54aa9...` |
| 20 | `ev20_cert_obs` | `CertAttached` | PASS | PASS | PASS | `1b8aa9d502ced5f8...` |
| 21 | `ev21_reg_quotient` | `QuotientRegistered` | PASS | PASS | PASS | `006785657736cbfc...` |
| 22 | `ev22_learner_evolved` | `LearnerEvolved` | PASS | PASS | PASS | `1e6d538385a97249...` |
