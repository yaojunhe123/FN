# Phase 0 Independent Cold-Start Verification Report (exp3)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- Blind Learner Bank (origin vault physically isolated): **VERIFIED**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=0 pages=6 payload_sha=9fd774675d03...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid verified` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched 3b4134327f87...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=1142 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=0 certs=0` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=0` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `snapshot_A_phys`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=2 pages=11 payload_sha=1bd7c6bc19ed...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=7` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched ffa9f8d2e75c...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=4643 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=1 certs=1` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=1` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (0 preserved), pages 6->11` |

## `snapshot_B_math`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=4 pages=16 payload_sha=5ad5d8a17564...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=14` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched 730475e5cb12...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=8258 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=2 certs=2` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (1 preserved), pages 11->16` |

## `snapshot_C_cf`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=8 pages=21 payload_sha=e96168d9021a...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=14` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched af232b98ff96...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=14495 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=3 certs=3` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=3` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (2 preserved), pages 16->21` |

## `snapshot_D_unified`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=14 pages=27 payload_sha=f7ad88084147...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=28` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched bdb1cdda0753...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=23704 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=5 certs=5` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=5` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (3 preserved), pages 21->27` |

