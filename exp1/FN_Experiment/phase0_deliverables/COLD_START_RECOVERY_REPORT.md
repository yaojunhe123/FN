# Phase 0 Independent Cold-Start Verification Report (exp1)

- Negative Sabotage Suite (10 attacks): **10/10_CAUGHT**

## `S00_initial`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `41/41 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=0 pages=6 payload_sha=4153f48f2145...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `empty S00 TrapInvalid verified` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched b5a983f52da7...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=40` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=1126 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=0 certs=0` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=0` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `pristine zero-prior baseline verified` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `N/A (baseline epoch)` |

## `fixture_pre`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `41/41 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=5 pages=11 payload_sha=c187c3f4a53c...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=7` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched f78e3b9e12f8...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=40` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=4764 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=1 certs=1` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=1` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (0 preserved), pages 6->11` |

## `fixture_post`

| Gate | Verification Check | Status | Detail |
| :---: | :--- | :---: | :--- |
| 1 | Non-Stub White-Box File & Graph Completeness | `PASS` | `41/41 artifacts` |
| 2 | On-Disk .fngenome Payload Extraction & CoW L2 Integrity | `PASS` | `epoch=13 pages=16 payload_sha=e307b69ecb3c...` |
| 3 | Multi-Input & Trap-Code Differential Execution (VM vs .so) | `PASS` | `differential cases=14` |
| 4 | Standalone Disk Replay (S00 .fngenome + event_stream.jsonl) | `PASS` | `independent subprocess disk replay matched 9dd4a0527d43...` |
| 5 | Bidirectional SHA-256 Integrity Check (All Files) | `PASS` | `verified_files=40` |
| 6 | Complete 15-Section Prefix-Free Kraft Roundtrip & Canary | `PASS` | `active_bits=9788 canary=37bit` |
| 7 | Decoded-AST SHA-256 & Proof Certificate Binding | `PASS` | `bound_organs=2 certs=2` |
| 8 | Knowledge Provenance Traceability | `PASS` | `provenance_records=2` |
| 9 | S00 Quarantine & Core11 Tier-Purity Enforcement | `PASS` | `tier-isolated non-S00 snapshot` |
| 10 | 7-Layer Write-Once L2 Page Immortality (.fngenome) | `PASS` | `immutable L2 pages (1 preserved), pages 11->16` |

