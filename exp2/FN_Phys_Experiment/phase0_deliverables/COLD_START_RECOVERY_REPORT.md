# Phase 0 Independent Cold-Start Verification Report (exp2)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- POSIX CoW 6-Test Fault-Injection Suite: **6/6_PASS**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=000f36337f79...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=bb6374abb27d... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1371 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `S00_memory_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=7073df2d8a78...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=bfe4ce052ffa... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1429 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=2 epoch=5 pages=9 payload_sha=2955879c95f3...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=14 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=384613cd72b1... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=9700 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=2 live_ast_specs=2 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=2 prov_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=1 L2_organs=0 pages=3->9` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=3 epoch=16 pages=17 payload_sha=d170ee3a54b0...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=42 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=55549414c504... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=27441 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=7 live_ast_specs=6 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=6 prov_records=7` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=7 L2_organs=2 pages=9->17` |

