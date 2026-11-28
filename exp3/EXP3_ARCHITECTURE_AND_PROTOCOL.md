# Experiment 3 (`Phys–Math–CF` · `FN-PhysX v2.1`) — Phase 0 Cross-Domain Architecture & Boundaries

## 1. Unified Trusted Kernel (`../shared_kernel/`) & OS Permission Isolation
- Built on `../shared_kernel/` for AST VM, `.so` codegen, POSIX CoW `.fngenome` pages, Kraft codec, `replay_state_cli` disk replay, 51-file white-box snapshots (`S00 -> snapshot_A_phys -> snapshot_B_math -> snapshot_C_cf -> snapshot_D_unified`), `TrustedRefereeReceipt` Commit Gate, Live Bare Lean `4.36.0` Gate 7, and 10-attack negative sabotage testing.
- `run_blind_transfer_learner` compiles independently of `forensics_vault/`, reads only binary Kraft `BlindLearnerBank` + anonymous `(x0, x1) -> (y0, y1)` I/O pairs, and asserts `errno == EACCES` (`chmod 0000`) when probing the isolated origin vault before running transfer controls.

## 2. Plotkin LGG Anti-Unification & Fair Equal-Budget 5-Way Controls
- `structural_anti_unifier.hpp` compares all semantic `AstNode` fields (`op`, `subop`, `node_tier`, `bound_slot`, `region`, `imm` including `CallOrgan` targets, and child-slot arity) and memoizes repeated `(sub_sha_a, sub_sha_b)` disagreement pairs so parameter-tied cross-domain patterns contract from 3 independent leaves to 2 LGG `PatternHole`s (`adapter_bits = 443` via `BitWriter`, `adapter_ticks = 12`).
- `CROSS_DOMAIN_HARNESS_GATE_REPORT.{md,json}` runs the 5 autonomous arms (`NoTransfer`, `RandomTransfer`, `ShamTransfer`, `AutoSelect_L2`, `AutoMerge_L3`) under identical `8` training pairs and budget `B = 300`, scoring on `16` held-out test vectors (`AutoMerge_L3`: `8/8` train, `16/16` test, `budget_used=233/300`; other 4 arms: `0/16`), while isolating privileged `ManualTransfer_L1_Oracle` under `privileged_oracle_reference`.

## 3. Live-Verified `R1` & 4-Organ `R2` Quotient Suite
- Gate 7 Bare Lean `4.36.0` directly evaluates the serialized ASTs and theorems of `R1` parametric step & composition organs (`10000`, `10001`, `10005`, `10003` against `parametricAffineStep_composes` / `affineComposeSchema_assoc_int`) and the complete 4-organ `R2` two-body order-quotient suite (`10006` full step, `10007` `piSort`, `10008` `qStep`, and `10004` `obsPipeline` calling `10007`/`10008` via `CallOrgan`, against `twoBodySwapOrderQuotient_commutes`).
