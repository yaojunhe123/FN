# Phase 0 Independent Cold-Start Recovery & 10-Gate Verification Report

Executed in an **independent cold OS process** reading only persisted snapshot directories from disk.

## Snapshot: `S00_initial` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness (All White-Box Files) | PASS | `files=41` |
| 2 | Cold-Start Binary Restoration (.fngenome CoW + Kraft) | PASS | `cow_superblock=OK organs=0` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM) | PASS | `differential_checks=0 mismatches=0` |
| 4 | Deterministic RNG & Event Stream Consistency | PASS | `events=0 (pristine)` |
| 5 | SHA-256 Integrity Check (All Files) | PASS | `verified_files=40` |
| 6 | Structural & Prefix-Free Kraft Proof Check | PASS | `active_bits=124 canary_tail=PASS` |
| 7 | Proof Certificate ast_sha256 Content Binding | PASS | `bound_organs=0` |
| 8 | Knowledge Provenance Traceability | PASS | `0 learned artifacts` |
| 9 | Quarantine & Future-Isolation Gate | PASS | `S00 verified zero priors & zero fixture contamination` |
| 10 | 7-Layer Write-Once Immutability (across Superseded) | PASS | `N/A (baseline)` |

## Snapshot: `fixture_pre` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness (All White-Box Files) | PASS | `files=41` |
| 2 | Cold-Start Binary Restoration (.fngenome CoW + Kraft) | PASS | `cow_superblock=OK organs=1` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM) | PASS | `differential_checks=8 mismatches=0` |
| 4 | Deterministic RNG & Event Stream Consistency | PASS | `events logged` |
| 5 | SHA-256 Integrity Check (All Files) | PASS | `verified_files=40` |
| 6 | Structural & Prefix-Free Kraft Proof Check | PASS | `active_bits=368 canary_tail=PASS` |
| 7 | Proof Certificate ast_sha256 Content Binding | PASS | `bound_organs=1` |
| 8 | Knowledge Provenance Traceability | PASS | `provenance present` |
| 9 | Quarantine & Future-Isolation Gate | PASS | `stage isolated` |
| 10 | 7-Layer Write-Once Immutability (across Superseded) | PASS | `N/A (baseline)` |

## Snapshot: `fixture_post` — **10/10 PASS**

| Gate | Verification Item | Status | Evidence |
| :---: | :--- | :---: | :--- |
| 1 | Completeness (All White-Box Files) | PASS | `files=41` |
| 2 | Cold-Start Binary Restoration (.fngenome CoW + Kraft) | PASS | `cow_superblock=OK organs=2` |
| 3 | Cold Functional Replay (dlopen vs CheckedInt128 VM) | PASS | `differential_checks=15 mismatches=0` |
| 4 | Deterministic RNG & Event Stream Consistency | PASS | `events logged` |
| 5 | SHA-256 Integrity Check (All Files) | PASS | `verified_files=40` |
| 6 | Structural & Prefix-Free Kraft Proof Check | PASS | `active_bits=699 canary_tail=PASS` |
| 7 | Proof Certificate ast_sha256 Content Binding | PASS | `bound_organs=2` |
| 8 | Knowledge Provenance Traceability | PASS | `provenance present` |
| 9 | Quarantine & Future-Isolation Gate | PASS | `stage isolated` |
| 10 | 7-Layer Write-Once Immutability (across Superseded) | PASS | `Organ#0 L2 SHA immutable (70a6ed0c15df...) despite Superseded in L5` |

