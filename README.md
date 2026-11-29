# FN Experimental Program Repository

This repository implements the **Unified Shared Kernel (`shared_kernel/`)**, formal **Bare Lean 4.36.0** constitutional proofs (`0 import`, `0 sorry`, `-DwarningAsError=true`), and **Phase 0 & Kernel Gate Verification** packages across three experimental tracks (**NO Phase I autonomous formal learning has been started in exp2 or exp3**).

## Unified Architecture (`shared_kernel/`)

Single trusted C++20 kernel shared by `exp1/`, `exp2/`, and `exp3/`:
- **True 4-Carrier AST VM & Native C++20 `.so` Codegen**: `Int128` (checked overflow), `ModM`, reduced `ExactRat`, `WideInt256` outward-rounded `IntervalQ64_64`, `DSL-Core 11`, `DSL-Memory 15` (`N >= 100,000`), full 128-bit `BitAnd`/`BitXor`, strict tier/bounds/variant traps, and zero silent `"0"` codegen fallback.
- **POSIX Append-Only Persistent CoW Page Store (`cow_page_store.hpp`)**: `::open(..., O_CREAT | O_RDWR, ...)` (zero `O_TRUNC`), `::pread`/`::pwrite`, dual `::fsync` transaction barriers, alternating 4KB superblock slots, unbounded chained `FnDirPage` directories (`>64` organs & `>100` entries), immutable L2 payload SHA-256 verification across epochs, cross-layer `StatusIndex`/`RoutingTable`/`L2 Organ` integrity validation, and **7-test live fault-injection** (`F1..F7` including Barrier-1 `fsync` rollback and L2 cross-layer desync rejection, `COW_FAULT_INJECTION_REPORT.{md,json}`).
- **Open-Ended 4-Role Learner Organ Network**: Dynamic `LearnerOrgan`s (`DiagnosticFeatureExtractor`, `SubtermGeneratorMacro` with `?H0` expansion, `PruningFilter`, `CandidateScoringPolicy`) wired by explicit `LearnerTopologyEdge`s with full Kraft serialization, topology sensitivity, severed-edge causal checks, and native `.so` parity (zero fixed `probe_mask` slots).
- **`TrustedProofAuthority`, Trusted Proposition Reconstruction (`P0-01`), Held-Out Referee Task Contracts & Fail-Closed Dispatch (`P0-02`), RFC 2104 HMAC (`lean_live_bridge.hpp`)**:
  - `TrustedProofAuthority::verify_and_issue` and cold `reverify_persisted_cert_and_register` strip untrusted `.lean` proof bodies between delimited `UNTRUSTED_PROOF_BODY` markers (`namespace FNUntrustedCertProof ... end FNUntrustedCertProof`), deterministically reconstruct the constitutional semantic AST (`semantics_sha16`), expected `RefereeTaskSpec` proposition (`prop_sha16`), structural recursion fuel (`gcdNatFuel`), `ExactRat` `Decidable` boolean predicate, and explicit metered `runLiveWithBudget` / `runForRangeTimed` resource bound directly from the trusted kernel, rejecting irrelevant `n = n := rfl` proofs (`P0-01`), `sorryAx`, `axiom`, `partial`, `unsafe`, and `def` cheats under Bare Lean `4.36.0 -DwarningAsError=true`.
  - Independent `held_out_referee/` task contracts (`task_domain_specs.json`, `referee_task_specs.lean`, SHA-256 `referee_manifest.json`) define per-task `(task_id, task_name, spec_kind, domain_lo, domain_hi, max_resource_ticks)` independently of learner requests (`P0-02`). `apply_evolution_event(RouteUpdated)` enforces fail-closed `check_route_coverage`, rejecting unproved domains (`DomainTooNarrow`), wrong theorems/specs (`SpecMismatch`), unregistered tasks, and over-budget ticks; `evaluate_routed_task` and compiled `executable.so::fn_eval_routed_task_full` enforce runtime domain bounds (`TrapOutOfBounds` / exit `5`).
  - `TrustedProofRegistry` binds `/dev/urandom` CSPRNG 256-bit keys via full RFC 2104 `hmac_sha256_hex` separated from public `sha256_text_hex` receipts (`proof_coverage_manifest.json` explicitly tracks `"authority_backed"`, `"authority_verified"`, `"semantics_sha16"`, `"spec_sha256"`, `[domain_lo, domain_hi]`, `"max_ticks_bound"`, downgrading unbacked exports to `UnknownUnproved`).
  - Strict epistemic `EvidenceLevel` separation: decidable `Int128`/`ModM` Core11 organs receive `UniversalDomainProved`; `ExactRat` is capped at `FiniteConformanceVerified` (`ActiveWithBoundary`, cannot be routed for universal dispatch); `PolySchema`/`TypeVar`/`Memory15` organs are classified as `UnverifiedOutOfScope` with zero certificates.
  - Gate 7 & cold `replay_state_cli` perform cold `.lean` re-verification (`reverify_persisted_cert_and_register`) plus 5-way negative tamper refutation (`AST` corrupt, `sorry`, `axiom cheat`, wrong RHS, and `P0-01` `n = n := rfl`).
- **`C0` Kernel Read-Only Jail (`c0_kernel_jail.hpp`)**: `CLONE_NEWUSER | CLONE_NEWNS` + `pivot_root` + `MS_RDONLY` root remount detaching the entire host filesystem (`ENOENT`/`EROFS`) with length-prefixed pipe IPC; `run_isolated_elf_in_c0_readonly_jail` executes static cleanroom worker ELFs via sealed `memfd_create` (`F_SEAL_*`) + `SYS_execveat` with empty `environ` and inherited FDs `>= 4` closed.
- **Strict Cold-Start & Anti-Regression Suites**: Full `FnNativeFullVal` 4-lane/interval Gate 3 differential check, Gate 4 severed-topology causal check, strict Gate 5 file-set equality (`listed == on_disk`), Gate 6 6-field Kraft/state sensitivity, Gate 8 acyclic provenance DAG check, Gate 10 physical 4KB prefix-page immutability, 10-attack sabotage suite, and the `R01..R25` Cross-Version Non-Regression Suite (`shared_kernel/CROSS_VERSION_REGRESSION_REPORT.{md,json}`).

## Experiments (Phase 0 & Kernel Gates Only)

| Directory | Track | Verified Phase-0 Deliverables & Mechanisms | Entry |
| :---: | :--- | :--- | :--- |
| **`shared_kernel/`** | **Shared Kernel** | Unified VM, Codegen, `TrustedProofAuthority`, `RefereeTaskSpecRegistry`, POSIX CoW (`7/7`), `C0` `pivot_root` Sealed-ELF Jail, `25/25` `R01..R25` Regression Suite (ASan+UBSan & `-O3`) | [`shared_kernel/CROSS_VERSION_REGRESSION_REPORT.md`](shared_kernel/CROSS_VERSION_REGRESSION_REPORT.md) |
| **`exp1/`** | **`CF-Math-CF`** | Preserved `origin/main` baseline (`02c4376` / `2cb471c`, zero diff): `S00_initial`, POSIX CoW Faults, `10/10` Cold-Start Gates, `CE-01..CE-18`, Fail-Closed Routing, `C0` Kernel Jail & `TrustedProofAuthority` | [`exp1/README.md`](exp1/README.md) |
| **`exp2/`** | **`Phys-Math-Phys`** | 4-Carrier VM, `N=100,000` Memory, Scoped `ExactRat` Interval Fixture (`T=64`/`160`), Vector+Status Causal Surgery (`112->1264->112`), 4-Role Learner Network, Held-Out Referee (`[0,200] -> [0,10^9]` + OOB trap), `7/7` CoW, `10/10` Gates | [`exp2/README.md`](exp2/README.md) |
| **`exp3/`** | **`Phys-Math-CF`** | Sealed-ELF Static `c0_blind_learner_worker` (`C0` `pivot_root` RO Jail, `TRAIN`-only mount), Fair Bottom-Up Enumerator (`B=300` vs rank `6671`), General MDL `AutoMerge_L3` (`8/8` train, `16/16` test, `233/300` budget) feeding `organ_10002`/`organ_10003`, `ExactRat` `FiniteConformanceVerified`, Held-Out Referee `R1`+`R2` Contracts, `7/7` CoW, `10/10` Gates | [`exp3/README.md`](exp3/README.md) |

## Quick Reproduction

```bash
cd exp1 && python3 fn_phase0/run_phase0_only.py
cd ../exp2 && python3 fn_phase0/run_phase0_only.py
cd ../exp3 && python3 fn_phase0/run_phase0_only.py
cd .. && g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror -Ishared_kernel/include shared_kernel/src/run_cross_version_regression.cpp -ldl -o shared_kernel/bin/run_cross_version_regression && ./shared_kernel/bin/run_cross_version_regression .
```
