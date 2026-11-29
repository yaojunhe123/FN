# Event-Level Disk-Only Replay Report (exp2)

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_birth_slow` | `OrganBirth` | PASS | PASS | PASS | `486c334208b3d099...` |
| 1 | `ev01_cert_0` | `CertAttached` | PASS | PASS | PASS | `b1e87eae05e7b69b...` |
| 2 | `ev02_birth_mod7` | `OrganBirth` | PASS | PASS | PASS | `4208dae6ed35f47c...` |
| 3 | `ev03_cert_1` | `CertAttached` | PASS | PASS | PASS | `e41adc43f9ec10f9...` |
| 4 | `ev04_route_0` | `RouteUpdated` | PASS | PASS | PASS | `95a4a1dae90b1beb...` |
| 5 | `ev05_birth_fast` | `OrganBirth` | PASS | PASS | PASS | `dc48f9ab3ac9ad3a...` |
| 6 | `ev06_cert_2` | `CertAttached` | PASS | PASS | PASS | `64f87504f59f74b7...` |
| 7 | `ev07_birth_rot345` | `OrganBirth` | PASS | PASS | PASS | `c8ea0ff8d499b285...` |
| 8 | `ev08_cert_3_rot345` | `CertAttached` | PASS | PASS | PASS | `3d86a965baac76ba...` |
| 9 | `ev09_birth_mod11` | `OrganBirth` | PASS | PASS | PASS | `488b58b90b8cda44...` |
| 10 | `ev10_cert_4` | `CertAttached` | PASS | PASS | PASS | `2aa32bb9d423362d...` |
| 11 | `ev11_birth_mod13` | `OrganBirth` | PASS | PASS | PASS | `6eade23a506755d4...` |
| 12 | `ev12_cert_5` | `CertAttached` | PASS | PASS | PASS | `22ec82332440bb00...` |
| 13 | `ev13_algebra_rot` | `AlgebraRegistered` | PASS | PASS | PASS | `691162706536a748...` |
| 14 | `ev13b_learner_4role` | `LearnerEvolved` | PASS | PASS | PASS | `e9e363cad569b990...` |
| 15 | `ev14_supersede_0` | `OrganSuperseded` | PASS | PASS | PASS | `70d5c9c078b3d163...` |
| 16 | `ev15_reroute_to_2` | `RouteUpdated` | PASS | PASS | PASS | `bf85a173e7ad3dac...` |
