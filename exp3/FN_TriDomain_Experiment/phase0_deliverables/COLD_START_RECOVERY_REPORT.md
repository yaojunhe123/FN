# Phase 0 Independent Cold-Start Verification Report (exp3)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- POSIX CoW 7-Test Fault-Injection Suite: **7/7_PASS**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=ff5792f75198...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=01978c2adfa0... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=51` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1371 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `snapshot_A_phys`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=2 epoch=2 pages=7 payload_sha=d53ed7a9d5e2...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=7 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=01d6483893df... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=52` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=8282 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=1 live_ast_specs=1 routes_checked=0 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=1 prov_records=1` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=1 L2_organs=0 pages=3->7` |

## `snapshot_B_math`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=3 epoch=4 pages=11 payload_sha=cd9ee1f53386...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=14 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=f02107cd2f24... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=53` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=15141 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=2 live_ast_specs=2 routes_checked=0 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=2 prov_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=5 L2_organs=1 pages=7->11` |

## `snapshot_C_cf`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=4 epoch=9 pages=16 payload_sha=7aec2b2fb91f...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=21 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=b12556e031a8... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=54` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=28252 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=4 live_ast_specs=3 routes_checked=0 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=4 prov_records=4` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=9 L2_organs=2 pages=11->16` |

## `snapshot_D_unified`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=5 epoch=23 pages=27 payload_sha=266deb1f820e...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=59 learners=4 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=1e6d538385a9... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=59` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=73066 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=10 live_ast_specs=8 routes_checked=1 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=9 prov_records=9` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=14 L2_organs=4 pages=16->27` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=4 epoch=9 pages=16 payload_sha=7aec2b2fb91f...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=21 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=b12556e031a8... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=54` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=28252 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=4 live_ast_specs=3 routes_checked=0 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=4 prov_records=4` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=9 L2_organs=2 pages=11->16` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=5 epoch=23 pages=27 payload_sha=266deb1f820e...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=59 learners=4 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=1e6d538385a9... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=59` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=73066 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=10 live_ast_specs=8 routes_checked=1 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=9 prov_records=9` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=14 L2_organs=4 pages=16->27` |

