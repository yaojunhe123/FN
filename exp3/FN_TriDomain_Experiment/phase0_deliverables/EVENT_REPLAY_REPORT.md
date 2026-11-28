# Event-Level Disk-Only Replay Report (exp3)

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_birth_10000` | `OrganBirth` | PASS | PASS | PASS | `53ba004fff2038d4...` |
| 1 | `ev01_cert_10000` | `CertAttached` | PASS | PASS | PASS | `1d9c3a3252540171...` |
| 2 | `ev02_birth_10001` | `OrganBirth` | PASS | PASS | PASS | `a2a3430d11a5f8ea...` |
| 3 | `ev03_cert_10001` | `CertAttached` | PASS | PASS | PASS | `9f732f40f100caa5...` |
| 4 | `ev04_birth_poly_schema` | `OrganBirth` | PASS | PASS | PASS | `38d4a7bbe875d72f...` |
| 5 | `ev05_birth_compose_10005` | `OrganBirth` | PASS | PASS | PASS | `ebe09fe25ef2b63b...` |
| 6 | `ev06_cert_compose_10005` | `CertAttached` | PASS | PASS | PASS | `7211f8407f19d841...` |
| 7 | `ev07_cross_merge` | `CrossDomainMerged` | PASS | PASS | PASS | `9287b5e88c902c53...` |
| 8 | `ev08_algebra_r1` | `AlgebraRegistered` | PASS | PASS | PASS | `4b02a47888c82fbb...` |
| 9 | `ev09_birth_instantiated_10003` | `OrganBirth` | PASS | PASS | PASS | `bbf963e8caae73a8...` |
| 10 | `ev10_cert_10003` | `CertAttached` | PASS | PASS | PASS | `57cfc2e0454e5de5...` |
| 11 | `ev11_route_10003` | `RouteUpdated` | PASS | PASS | PASS | `00841da7d68aea0a...` |
| 12 | `ev12_transfer_bind` | `TransferBound` | PASS | PASS | PASS | `d607ff4e09030bba...` |
| 13 | `ev13_birth_full` | `OrganBirth` | PASS | PASS | PASS | `0ad558632977360d...` |
| 14 | `ev14_cert_full` | `CertAttached` | PASS | PASS | PASS | `45d31785cb33f043...` |
| 15 | `ev15_birth_pisort` | `OrganBirth` | PASS | PASS | PASS | `0c84890b55697477...` |
| 16 | `ev16_cert_pisort` | `CertAttached` | PASS | PASS | PASS | `da23eba7bdb2c3a6...` |
| 17 | `ev17_birth_qstep` | `OrganBirth` | PASS | PASS | PASS | `3f8de9d683080c74...` |
| 18 | `ev18_cert_qstep` | `CertAttached` | PASS | PASS | PASS | `ca4d2d572b08516a...` |
| 19 | `ev19_birth_obs` | `OrganBirth` | PASS | PASS | PASS | `e7f7a591e13b4ddf...` |
| 20 | `ev20_cert_obs` | `CertAttached` | PASS | PASS | PASS | `ce2bf8e6df79e5fd...` |
| 21 | `ev21_reg_quotient` | `QuotientRegistered` | PASS | PASS | PASS | `6c18859390724d74...` |
| 22 | `ev22_learner_evolved` | `LearnerEvolved` | PASS | PASS | PASS | `112491356e029c65...` |
