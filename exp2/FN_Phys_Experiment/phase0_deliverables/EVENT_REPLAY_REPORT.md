# Event-Level Disk-Only Replay Report (exp2)

| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |
| :---: | :--- | :--- | :---: | :---: | :---: | :--- |
| 0 | `ev00_birth_slow` | `OrganBirth` | PASS | PASS | PASS | `aac66b096ca9d031...` |
| 1 | `ev01_cert_0` | `CertAttached` | PASS | PASS | PASS | `5631f44629b5b809...` |
| 2 | `ev02_birth_mod7` | `OrganBirth` | PASS | PASS | PASS | `e4ff19169a69f6e2...` |
| 3 | `ev03_cert_1` | `CertAttached` | PASS | PASS | PASS | `24f397b020e198b1...` |
| 4 | `ev04_route_0` | `RouteUpdated` | PASS | PASS | PASS | `a18befef66fa26ca...` |
| 5 | `ev05_birth_fast` | `OrganBirth` | PASS | PASS | PASS | `fd3fdfc7f24a6b55...` |
| 6 | `ev06_cert_2` | `CertAttached` | PASS | PASS | PASS | `43d740aabb5ef26a...` |
| 7 | `ev07_birth_rot345` | `OrganBirth` | PASS | PASS | PASS | `e172b1772c1199fc...` |
| 8 | `ev08_cert_3_rot345` | `CertAttached` | PASS | PASS | PASS | `40ae1937e71e1ae1...` |
| 9 | `ev09_birth_mod11` | `OrganBirth` | PASS | PASS | PASS | `5aa094a6cc501475...` |
| 10 | `ev10_cert_4` | `CertAttached` | PASS | PASS | PASS | `7bd5c4f2acbb91ee...` |
| 11 | `ev11_birth_mod13` | `OrganBirth` | PASS | PASS | PASS | `2fcbe75a0f4a27ad...` |
| 12 | `ev12_cert_5` | `CertAttached` | PASS | PASS | PASS | `5b6f12f86f14d64e...` |
| 13 | `ev13_algebra_rot` | `AlgebraRegistered` | PASS | PASS | PASS | `c5d747091ed73bcf...` |
| 14 | `ev13b_learner_4role` | `LearnerEvolved` | PASS | PASS | PASS | `db02af0f238ecde7...` |
| 15 | `ev14_supersede_0` | `OrganSuperseded` | PASS | PASS | PASS | `d8aafb58dbe3e77e...` |
| 16 | `ev15_reroute_to_2` | `RouteUpdated` | PASS | PASS | PASS | `0249270b2a574e7c...` |
