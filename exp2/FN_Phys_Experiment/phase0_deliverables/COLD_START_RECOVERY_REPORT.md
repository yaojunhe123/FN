# Phase 0 Independent Cold-Start Verification Report (exp2)

- Zero Hardcoded Gates (`true` removed): **ENFORCED**
- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=0 pages=6 payload_sha=cf5fcc54290c...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid verified` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched abb587f99418...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=1142 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=0 certs=0` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=0` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `S00_memory_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=0 pages=6 payload_sha=066846a790b3...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid verified` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched 6978bfbcae64...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=1200 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=0 certs=0` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=0` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=5 pages=12 payload_sha=3b72838142a1...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=14` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched ddcf48a20fdf...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=7481 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=2 certs=2` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (0 preserved), pages 6->12` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `51/51 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=10 pages=17 payload_sha=2c707ac51a71...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=21` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched 2f04e62fe674...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=50` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=10290 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=3 certs=3` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=3` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (2 preserved), pages 12->17` |

