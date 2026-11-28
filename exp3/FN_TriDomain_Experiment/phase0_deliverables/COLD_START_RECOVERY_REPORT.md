# Phase 0 Independent Cold-Start Verification Report (exp3)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- POSIX CoW 6-Test Fault-Injection Suite: **6/6_PASS**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=1 epoch=0 pages=3 payload_sha=4e31079199af...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid + 128b BitAnd verified` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=f1ef6c9fdc0b... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=1371 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `S00_0_organs_0_certs` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `0_organs_0_provenance` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `snapshot_A_phys`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=2 epoch=2 pages=7 payload_sha=cbb0d7eda8d3...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=7 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=e133a1612c32... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=6584 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=1 live_ast_specs=1 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=1 prov_records=1` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=1 L2_organs=0 pages=3->7` |

## `snapshot_B_math`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=3 epoch=4 pages=11 payload_sha=645eca21b6d9...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=14 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=2fe026cc1c11... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=11653 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=2 live_ast_specs=2 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=2 prov_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=5 L2_organs=1 pages=7->11` |

## `snapshot_C_cf`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=4 epoch=10 pages=16 payload_sha=4201c5c29e77...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=21 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=5c8221bd667a... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=25211 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=5 live_ast_specs=4 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=4 prov_records=4` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=9 L2_organs=2 pages=11->16` |

## `snapshot_D_unified`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=5 epoch=24 pages=26 payload_sha=5fb373d42ee7...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=57 learners=1 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=236b146e5bff... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=57224 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=11 live_ast_specs=9 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=9 prov_records=9` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=14 L2_organs=4 pages=16->26` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=4 epoch=10 pages=16 payload_sha=4201c5c29e77...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=21 learners=0 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=5c8221bd667a... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=25211 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=5 live_ast_specs=4 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=4 prov_records=4` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=9 L2_organs=2 pages=11->16` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity | `PASS` | `tx=5 epoch=24 pages=26 payload_sha=5fb373d42ee7...` |
| 3 | Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so) | `PASS` | `full_abi_diff_cases=57 learners=1 bit128=PASS` |
| 4 | Standalone Disk Replay & SplitMix64 Learner Search Determinism | `PASS` | `disk_replay=236b146e5bff... splitmix64_det=PASS` |
| 5 | Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution) | `PASS` | `exact_set_verified=50` |
| 6 | Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner | `PASS` | `active_bits=57224 canary=37bit sens_4x=PASS` |
| 7 | Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification | `PASS` | `thms=11 live_ast_specs=9 tamper_rejected=PASS` |
| 8 | Provenance, Lineage & Acyclic DAG Integrity | `PASS` | `dag_acyclic_nodes=9 prov_records=9` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability (.fngenome) | `PASS` | `prefix_pages_immutable=14 L2_organs=4 pages=16->26` |

