# Exp4: Gate G5-0 Engineering Prototype (`exp4-g5-0` Isolated Branch)

- **Branch / Base**: `exp4-g5-0` branched from `02c4376567116b48adee6383f82335198675fa2b` (`exp1/`, `exp2/`, `exp3/`, `shared_kernel/` untouched).
- **Formal Blind Run Status**: `NOT_STARTED_AWAITING_APPROVAL` (**zero** formal 600/150 execution).
- **Mandate #3 Integration Blocker**: `ACTIVE` (awaiting `exp1..exp3` shared proof `P0` sign-off prior to any merge into `main`).

## Implemented G5-0 Modules (`exp4/fn_g5_0/`)
1. **`dsl_meta_vm.hpp` + `dsl_meta_and_fuel_semantics.lean`**: Five-variant `MetaValue`, immutable `ProgObj`, `MetaOp` reflection primitives (`QueryEnv`, `AstInspect`, `AstConstruct`, `AstSplice`, `EvalAst`, `AntiUnifyRaw`), multi-frame ancestor-bounded `FuelStack`, per-node loop billing, and Bare Lean `4.36.0` verified `OBL-META-01` & nested fuel invariants.
2. **`exp4_proof_authority.hpp`**: RFC 2104 CSPRNG HMAC proof authority, `spec_sha256` binding, and 3-stage cleanroom surrogate `R2` quotient verification (`SurrogateProved_EmpiricalScopedVerified`).
3. **`ka_boundary_and_ipc.hpp`, `window_replay_referee.hpp`, `c0_meta_learner_worker.cpp`**: Separate cleanroom worker ELF (`memfd_create`, `FD >= 5` closed/`EBADF`, `CLONE_NEWUSER|CLONE_NEWNS`, `pivot_root`, `MS_RDONLY`, `SYS_execveat`), strict `(K, A, H)` stage mounts, `14:6` split, explicit little-endian 40-byte IPC wire summary, and billed baseline replay cache.
4. **`phi0_meta_evolver.hpp`, `exp4_cow_and_whitebox.hpp`, `learner_causal_surgeon.hpp`**: Enumerative `Phi_0` starting from `O_0 = empty`, 32-trace finite novelty filter, `S-Tier × U-Class` separation, POSIX CoW `7/7` fault suite + disk-only cold replay, 5-state causal surgery, `Clean Transplant` (`0 K-organs`), and 16-stream `Parent Ablation`.
5. **`task_family_bank.hpp`, `six_arm_continual_runner.hpp`, `bootstrap_stats_engine.hpp`**: Concrete deterministic specs for 24 continual + 6 sealed + 6 `Dev-Power-120` families, 6-arm dual-ledger runner, and `Studentized Bootstrap-t` (`99.5%`/`99.75%` CIs, `ln(0.85)` cost ratio, `99.0%` TOST, zero-variance guards).

## Reproduction (`Gate G5-0` & `Dev-Power-120` Only)
```bash
cd exp4 && python3 fn_g5_0/run_g5_0_all.py
```
