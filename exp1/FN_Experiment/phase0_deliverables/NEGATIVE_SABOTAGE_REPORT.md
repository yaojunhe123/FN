# Negative & Sabotage Verification Report (10 Attacks)

| ID | Sabotage Attack | Target Gate | Expected | Observed | Caught? | Detail |
| :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| 1 | Delete algebra.json in snapshot | Gate 1 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `40/41 artifacts` |
| 2 | 1B payload flip in .fngenome (genome.kraft.bin intact + manifest rehashed) | Gate 2 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `On-disk .fngenome payload page SHA-256 mismatch against superblock` |
| 3 | Torn Superblock fallback recovery vs dual-slot corruption | Gate 2 | `FALLBACK_PASS_DUAL_REJECT` | `FALLBACK_PASS_DUAL_REJECT` | **CAUGHT** | `fallback_epoch=5 dual=Both Superblock slots failed CRC/magic verification` |
| 4 | Poisoned executable.so (-999999999) + corrupt AST codegen refusal | Gate 3 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `mismatch after 0` |
| 5 | 1-nibble tamper in events/event_stream.jsonl payload_kraft_hex | Gate 4 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `independent replay_state_cli exited non-zero` |
| 6 | Unhashed whitespace/content edit to algebra.json | Gate 5 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `verified_files=0` |
| 7 | Truncate genome.kraft.bin by 4 bytes | Gate 6 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `active_bits=512 canary=37bit` |
| 8 | Break certs.json AST SHA-256 binding + TODO theorem | Gate 7 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `bound_organs=2 certs=2` |
| 9 | S00 organ injection + Core11 AllocBuf TrapTierViolation + WhileLoop TrapVariant | Gate 9 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `TrapTierViolation / TrapVariant` |
| 10 | Mutate Organ#0 immutable L2 page inside post .fngenome (manifest rehashed) | Gate 10 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `N/A (baseline epoch)` |
