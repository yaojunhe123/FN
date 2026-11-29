# Phase 0 Independent Cold-Start Verification Report (exp2)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- POSIX CoW 7-Test Fault-Injection Suite: **7/7_PASS**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=a40b72ff1037...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=b2cad2d172b4... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=51` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1371 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `S00_memory_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=933dde4e30ca...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=34c6dd0efd17... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=51` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1429 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=2 epoch=5 pages=9 payload_sha=bc5d16a1a221...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=14 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=95a4a1dae90b... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=53` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=13317 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=2 live_ast_specs=2 routes_checked=1 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=2 prov_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=1 L2_organs=0 pages=3->9` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `52/52 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=3 epoch=17 pages=18 payload_sha=12e4d9aa0ef3...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=45 learners=4 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=bf85a173e7ad... splitmix64_det=PASS topo_causal=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=57` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=43011 canary=37bit sens_6x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=7 live_ast_specs=6 routes_checked=1 5way_tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=6 prov_records=7` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=7 L2_organs=2 pages=9->18` |

