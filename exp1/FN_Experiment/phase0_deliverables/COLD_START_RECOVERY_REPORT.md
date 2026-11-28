# Phase 0 Independent Cold-Start Recovery & 10-Gate Verification Report

Executed in an **independent cold OS process** with Universal Domain Spec Bare Lean proofs, 7 CoW fault-injection tests, and OS sandbox confinement checks.

- **CoW 7-Test Fault-Injection Suite**: **7/7 PASS** (see `COW_FAULT_INJECTION_REPORT.md`)

## Snapshot: `S00_initial` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 labeled_eng_only=OK` |
| 2 | Full-State CoW & Cross-Layer Binary Recovery | PASS | `cow_tx=1 cross_layer_strict_eq=PASS` |
| 3 | Unified Native vs CheckedInt128 VM (Values, Ticks, & Trap Contracts) | PASS | `differential_checks=0 unified_ticks_and_trap_contract=PASS` |
| 4 | Deterministic Search Replay & 4-Role Topology Execution | PASS | `splitmix64=PASS edges=0 macros=0 pruned=0` |
| 5 | SHA-256 Integrity (Snapshot + Source + Environment + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless 1-to-1 Kraft + Complete Active MDL Sensitivity | PASS | `active_bits=122 archive_bits=1013 lean_eq_cpp=PASS` |
| 7 | Finite Conformance + Universal Domain Spec Lean Proof (+ Strict Reject) | PASS | `0 organs / 0 certs (S00 pristine)` |
| 8 | Provenance, Proof-Gate L5 State, & Event DAG Integrity | PASS | `0 learned artifacts` |
| 9 | Cleanroom Constitution & OS Sandbox Access Isolation | PASS | `cleanroom=PASS os_guard_denied_referee_and_fixtures=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `N/A (S00 baseline)` |

## Snapshot: `fixture_pre` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 labeled_eng_only=OK` |
| 2 | Full-State CoW & Cross-Layer Binary Recovery | PASS | `cow_tx=4 cross_layer_strict_eq=PASS` |
| 3 | Unified Native vs CheckedInt128 VM (Values, Ticks, & Trap Contracts) | PASS | `differential_checks=7 unified_ticks_and_trap_contract=PASS` |
| 4 | Deterministic Search Replay & 4-Role Topology Execution | PASS | `splitmix64=PASS edges=0 macros=0 pruned=0` |
| 5 | SHA-256 Integrity (Snapshot + Source + Environment + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless 1-to-1 Kraft + Complete Active MDL Sensitivity | PASS | `active_bits=361 archive_bits=6231 active_mdl_billed=PASS` |
| 7 | Finite Conformance + Universal Domain Spec Lean Proof (+ Strict Reject) | PASS | `finite_conf=PASS universal_domain_spec=PASS strict_logical_neg_reject=PASS` |
| 8 | Provenance, Proof-Gate L5 State, & Event DAG Integrity | PASS | `events_linked=1 proof_gate=PASS` |
| 9 | Cleanroom Constitution & OS Sandbox Access Isolation | PASS | `cleanroom=PASS os_guard_denied_referee_and_fixtures=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `physical_prefix_pages_immutable=1 L2_WriteOnce=PASS` |

## Snapshot: `fixture_post` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness & Non-Placeholder Forensic Files | PASS | `files=42 labeled_eng_only=OK` |
| 2 | Full-State CoW & Cross-Layer Binary Recovery | PASS | `cow_tx=14 cross_layer_strict_eq=PASS` |
| 3 | Unified Native vs CheckedInt128 VM (Values, Ticks, & Trap Contracts) | PASS | `differential_checks=18 unified_ticks_and_trap_contract=PASS` |
| 4 | Deterministic Search Replay & 4-Role Topology Execution | PASS | `splitmix64=PASS edges=3 macros=10 pruned=3` |
| 5 | SHA-256 Integrity (Snapshot + Source + Environment + Constitution) | PASS | `snap_files=41 const_files=6` |
| 6 | Lossless 1-to-1 Kraft + Complete Active MDL Sensitivity | PASS | `active_bits=2441 archive_bits=29642 active_mdl_billed=PASS` |
| 7 | Finite Conformance + Universal Domain Spec Lean Proof (+ Strict Reject) | PASS | `finite_conf=PASS universal_domain_spec=PASS strict_logical_neg_reject=PASS` |
| 8 | Provenance, Proof-Gate L5 State, & Event DAG Integrity | PASS | `events_linked=4 proof_gate=PASS` |
| 9 | Cleanroom Constitution & OS Sandbox Access Isolation | PASS | `cleanroom=PASS os_guard_denied_referee_and_fixtures=PASS` |
| 10 | Physical Append-Only Page & L2 Write-Once Immutability | PASS | `physical_prefix_pages_immutable=13 L2_WriteOnce=PASS` |

