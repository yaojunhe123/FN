# Event-Level Disk-Only Replay Report (exp3)

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_birth_10000` | `OrganBirth` | PASS | PASS | PASS | `5bc5feb9325d8986...` |
| 1 | `ev01_cert_10000` | `CertAttached` | PASS | PASS | PASS | `e133a1612c32f1fc...` |
| 2 | `ev02_birth_10001` | `OrganBirth` | PASS | PASS | PASS | `9c1d576808262e45...` |
| 3 | `ev03_cert_10001` | `CertAttached` | PASS | PASS | PASS | `2fe026cc1c110c6f...` |
| 4 | `ev04_birth_poly_schema` | `OrganBirth` | PASS | PASS | PASS | `f8d1bc59a6dd778f...` |
| 5 | `ev05_cert_poly` | `CertAttached` | PASS | PASS | PASS | `031a5c0a98c332ac...` |
| 6 | `ev06_birth_compose_10005` | `OrganBirth` | PASS | PASS | PASS | `cd7a86547b0356a0...` |
| 7 | `ev07_cert_compose_10005` | `CertAttached` | PASS | PASS | PASS | `81689c3ece7bf372...` |
| 8 | `ev08_cross_merge` | `CrossDomainMerged` | PASS | PASS | PASS | `fe2ab62f0d2337d9...` |
| 9 | `ev09_algebra_r1` | `AlgebraRegistered` | PASS | PASS | PASS | `5c8221bd667aae18...` |
| 10 | `ev10_birth_instantiated_10003` | `OrganBirth` | PASS | PASS | PASS | `730969255d704491...` |
| 11 | `ev11_cert_10003` | `CertAttached` | PASS | PASS | PASS | `ca4b346eec9ce075...` |
| 12 | `ev12_route_10003` | `RouteUpdated` | PASS | PASS | PASS | `6e7f8793ad636fd7...` |
| 13 | `ev13_transfer_bind` | `TransferBound` | PASS | PASS | PASS | `413bef20e7a01633...` |
| 14 | `ev14_birth_full` | `OrganBirth` | PASS | PASS | PASS | `40d0535fd49c83cd...` |
| 15 | `ev15_cert_full` | `CertAttached` | PASS | PASS | PASS | `65017871a9cf8943...` |
| 16 | `ev16_birth_pisort` | `OrganBirth` | PASS | PASS | PASS | `95765fc397bd0a4c...` |
| 17 | `ev17_cert_pisort` | `CertAttached` | PASS | PASS | PASS | `2ed1be6dcc2ae86d...` |
| 18 | `ev18_birth_qstep` | `OrganBirth` | PASS | PASS | PASS | `d1adbdc00c9b7d91...` |
| 19 | `ev19_cert_qstep` | `CertAttached` | PASS | PASS | PASS | `56db96395a1666c3...` |
| 20 | `ev20_birth_obs` | `OrganBirth` | PASS | PASS | PASS | `df32c8545a0d6410...` |
| 21 | `ev21_cert_obs` | `CertAttached` | PASS | PASS | PASS | `7c3de3c286e631d7...` |
| 22 | `ev22_reg_quotient` | `QuotientRegistered` | PASS | PASS | PASS | `e4e5b23610c768b8...` |
| 23 | `ev23_learner_evolved` | `LearnerEvolved` | PASS | PASS | PASS | `236b146e5bff645c...` |
