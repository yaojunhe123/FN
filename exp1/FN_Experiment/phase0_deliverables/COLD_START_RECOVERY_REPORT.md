# Phase 0 Independent Cold-Start Recovery & 10-Gate Verification Report

Executed in an **independent cold OS process** with live Bare Lean 4.36.0 AST verification and 5 CoW fault-injection tests.

- **CoW 5-Test Fault-Injection Suite**: **5/5 PASS** (see `COW_FAULT_INJECTION_REPORT.md`)

## Snapshot: `S00_initial` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 non_placeholder=OK` |
| 2 | Full-State CoW & Lossless Binary Recovery | PASS | `cow_tx=1 strict_equals=PASS organs=0 learner_organs=0` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM + LearnerOrgans) | PASS | `differential_checks=0 bit128_and_learner_exec=PASS` |
| 4 | Real Deterministic Search Replay & Disk Event Binding | PASS | `splitmix64_determinism=PASS top_score=4` |
| 5 | SHA-256 Integrity (Snapshot + No Unlisted Files + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless decode(encode(S))==S + Prefix-Free + 4-Field Sensitivity | PASS | `archive_bits=1013 strict_eq=PASS sensitivity_4x=PASS` |
| 7 | Live Bare Lean 4.36.0 AST Verification (+ Negative Tamper Rejection) | PASS | `0 organs / 0 certs (S00 pristine)` |
| 8 | Provenance, Lineage, & Event DAG Referential Integrity | PASS | `0 learned artifacts` |
| 9 | Cleanroom Constitution & Zero Held-Out Answer Leakage | PASS | `S00=0_all_sections constitution_cleanroom=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `N/A (S00 baseline)` |

## Snapshot: `fixture_pre` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 non_placeholder=OK` |
| 2 | Full-State CoW & Lossless Binary Recovery | PASS | `cow_tx=4 strict_equals=PASS organs=1 learner_organs=0` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM + LearnerOrgans) | PASS | `differential_checks=8 bit128_and_learner_exec=PASS` |
| 4 | Real Deterministic Search Replay & Disk Event Binding | PASS | `splitmix64_determinism=PASS top_score=4` |
| 5 | SHA-256 Integrity (Snapshot + No Unlisted Files + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless decode(encode(S))==S + Prefix-Free + 4-Field Sensitivity | PASS | `archive_bits=6053 strict_eq=PASS sensitivity_4x=PASS` |
| 7 | Live Bare Lean 4.36.0 AST Verification (+ Negative Tamper Rejection) | PASS | `live_lean_verified_organs=1 negative_tamper_rejected=PASS` |
| 8 | Provenance, Lineage, & Event DAG Referential Integrity | PASS | `events_linked=1 provenance=PASS` |
| 9 | Cleanroom Constitution & Zero Held-Out Answer Leakage | PASS | `constitution_cleanroom=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `physical_prefix_pages_immutable=1 L2_WriteOnce=PASS` |

## Snapshot: `fixture_post` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 non_placeholder=OK` |
| 2 | Full-State CoW & Lossless Binary Recovery | PASS | `cow_tx=14 strict_equals=PASS organs=2 learner_organs=2` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM + LearnerOrgans) | PASS | `differential_checks=17 bit128_and_learner_exec=PASS` |
| 4 | Real Deterministic Search Replay & Disk Event Binding | PASS | `splitmix64_determinism=PASS top_score=14` |
| 5 | SHA-256 Integrity (Snapshot + No Unlisted Files + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless decode(encode(S))==S + Prefix-Free + 4-Field Sensitivity | PASS | `archive_bits=26058 strict_eq=PASS sensitivity_4x=PASS` |
| 7 | Live Bare Lean 4.36.0 AST Verification (+ Negative Tamper Rejection) | PASS | `live_lean_verified_organs=2 negative_tamper_rejected=PASS` |
| 8 | Provenance, Lineage, & Event DAG Referential Integrity | PASS | `events_linked=4 provenance=PASS` |
| 9 | Cleanroom Constitution & Zero Held-Out Answer Leakage | PASS | `constitution_cleanroom=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `physical_prefix_pages_immutable=14 L2_WriteOnce=PASS` |

