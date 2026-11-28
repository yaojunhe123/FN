# FN Exp4 v1.2.1 Execution Protocol (Gate G5-0 Prototype)

- **Branch / Base**: `exp4-g5-0` from `02c4376567116b48adee6383f82335198675fa2b` (isolated from `main`).
- **Formal Blind Run Status**: `NOT_STARTED_AWAITING_APPROVAL`.
- **Mandate #3 Integration Blocker**: `ACTIVE` (awaiting `exp1..exp3` shared proof `P0` sign-off prior to any merge into `main`).
- **Scale**: `24` continual families (600 tasks across `M1..M5`) + `6` sealed families (`150` retrospective tasks) x `20` seeds x `6` arms (`Frozen`, `Library-only`, `Structure-only`, `Full_FN`, `Bandit-L1`, `WakeSleep-LibRec`).
- **Closed P0 Contracts**:
  1. `(K, A, H)` C0 `memfd_create + fexecve + FD 3/4 + pivot_root` isolation + `WindowReplayReferee` 40-byte little-endian IPC wire + `14:6` deterministic window split.
  2. Multi-frame ancestor-bounded `FuelStack`, per-node loop billing (`AstConstruct`, `AstSplice`, `AntiUnifyRaw`), Bare Lean `4.36.0` `OBL-META-01` & nested fuel proofs, plus `Phi_0` unbiased size-ordered enumerator starting from `O_0 = empty`.
  3. Strict censored penalty `D_i^(B)` + dual deterministic (`L_alg`) and physical (`L_phys`) ledgers.
  4. Five-state causal reconstruction (`S_00, S_10, S_01_Flat, S_01, S_11`), `Clean Transplant (0 K-organs)`, `Parent Ablation` (16 substreams/seed), and `Studentized Bootstrap-t` (`99.5%` / `99.75%` Holm `C2` CIs + separate `99.0%` TOST + zero-variance guards).
