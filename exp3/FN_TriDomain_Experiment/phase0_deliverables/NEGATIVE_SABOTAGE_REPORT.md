# Negative & Sabotage Verification Report (10 Attacks)

| ID | Sabotage Attack | Target Gate | Expected | Observed | Caught? | Detail |
| :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| 1 | Delete algebra.json in snapshot | Gate 1 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `51/52 artifacts` |
| 2 | 1B payload flip in .fngenome (genome.kraft.bin intact + manifest rehashed) | Gate 2 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `Full Kraft state blob CRC/chain failed` |
| 3 | Torn Superblock fallback recovery vs dual-slot corruption | Gate 2 | `FALLBACK_PASS_DUAL_REJECT` | `FALLBACK_PASS_DUAL_REJECT` | **CAUGHT** | `fallback_epoch=9 dual=Both Superblock slots failed CRC/magic/bounds verification` |
| 4 | Poisoned executable.so fn_native_eval_full + corrupt AST codegen refusal | Gate 3 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `organ 10000 arity mismatch so=1 vm=2` |
| 5 | 1-nibble tamper in events/event_stream.jsonl payload_kraft_hex | Gate 4 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `disk replay, search determinism, or 4-role topology causality failed` |
| 6 | Unhashed edit to algebra.json rejected by Gate 5 | Gate 5 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `required file absent from manifest: manifest.json` |
| 7 | Truncate genome.kraft.bin by 4 bytes | Gate 6 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `active_bits=741 canary=37bit sens_6x=PASS` |
| 8 | Forged HMAC + P0-01 irrelevant (n=n:=rfl) theorem + broken certs.json rejected | Gate 7 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `Verified organ AST hash missing in certs.json for organ 10000 p01_rfl_rej=true` |
| 9 | S00 organ injection + Core11 AllocBuf TrapTierViolation + WhileLoop TrapVariant | Gate 9 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `TrapTierViolation / TrapVariant` |
| 10 | Mutate Organ#0 immutable L2 page inside post .fngenome (manifest rehashed) | Gate 10 | `REJECT_FAIL` | `FAIL` | **CAUGHT** | `N/A (baseline epoch)` |
