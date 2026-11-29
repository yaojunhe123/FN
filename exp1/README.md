# FN v2.3-Final — Experiment 1 (CF–Math–CF) Phase 0 Submission

**Status**: `Phase 0 Final Integration Frozen for Phase I Gate Release (Round-4/5 Red-Team Remediated)`  
**Important Scope Notice**: This directory contains **ONLY Experiment 1 Phase 0** (physically isolated [`held_out_referee/`](held_out_referee/referee_task_theorems.lean) + separately compiled static [`c0_isolated_learner_worker.cpp`](fn_phase0/src/c0_isolated_learner_worker.cpp) launched via `O_CLOEXEC` + `execveat` inside Linux `CLONE_NEWUSER|CLONE_NEWNS` + `pivot_root` + `MS_RDONLY` kernel jail + strict `EACCES` preload guard, cleanroom Bare Lean 4.36.0 11-AST/12-ALU 128-bit semantics & 1-to-1 field-matched 14-section Kraft codec proofs, POSIX `fsync`-checked append-only CoW storage with 7 fault-injection tests, unified native/`CheckedInt128` VM contracts + `fn_eval_organ_i128`/`fn_eval_task_i128` runtime domain/tick traps, unforgeable fail-closed `TrustedProofAuthority` (`(task_idx, task_name, task_spec_id, AST, Spec, spec_sha256, Domain, Resources, Semantics)` + RFC 2104 `HMAC-SHA256` + independent `.so` differential verifier + registry-backed `proof_coverage_manifest.json` + all-routes cold audit), graph-wired 4-role executable learner organ network, independent cold disk event replay, and `CE-01`..`CE-19` regression evidence). **NO Phase I formal learning experiments have been started.**

---

## Phase 0 Deliverables Index

| # | Deliverable | Path | Summary Result |
| :---: | :--- | :--- | :--- |
| 1 | **Phase 0 Final Acceptance & Phase I Release Application** | [`FN_Experiment/phase0_deliverables/PHASE0_FINAL_ACCEPTANCE_AND_PHASE1_APPLICATION.md`](FN_Experiment/phase0_deliverables/PHASE0_FINAL_ACCEPTANCE_AND_PHASE1_APPLICATION.md) | Round-4/5 (`R5-P0-01`) closure & Phase I `C0` entry checklist |
| 2 | **Red-Team Counterexample Regressions (`CE-01`..`CE-19`)** | [`FN_Experiment/phase0_deliverables/ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md`](FN_Experiment/phase0_deliverables/ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) | `19/19 PASS` covering Round-2/3/4/5 findings |
| 3 | **Red-Team Remediation Matrix** | [`FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md`](FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md) | Surgical remediation trace (`fb02d33` `R5-P0-01` + R2/R3/R4) |
| 4 | **Static `C0` Learner, Kernel `fexecve` Jail & Held-Out Referee** | [`c0_isolated_learner_worker.cpp`](fn_phase0/src/c0_isolated_learner_worker.cpp), [`c0_kernel_jail_probe.cpp`](fn_phase0/src/c0_kernel_jail_probe.cpp) & [`task_domain_specs.json`](held_out_referee/task_domain_specs.json) | Cleanroom static ELF + `fexecve` + `pivot_root` + `MS_RDONLY` + `EACCES` |
| 5 | **`S00_initial` White-Box Snapshot** | [`FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html`](FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html) | `0` organs, `0` learner organs, Lean `encodeFullOrganome phiS = cppBits` |
| 6 | **Quarantined Fixture Pre/Post & 5D Diff** | [`FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg`](FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg) | Graph-wired 4-role `LearnerOrgan`s, authority-backed `proof_coverage_manifest.json` |
| 7 | **CoW Persistence & Fault-Injection Report** | [`FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md`](FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md) | `7/7 PASS` (`fsync` rollback + cross-layer desync + 1500 dir) |
| 8 | **Independent Cold-Start 10-Gate Report** | [`FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md`](FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md) | `S00=10/10`, `fixture_pre=10/10`, `fixture_post=10/10` |
| 9 | **Cold Disk-Only Event Replay Report** | [`FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md`](FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md) | `11/11` events replayed from disk + Bare Lean cert re-check |
| 10 | **Bare Lean 4.36.0 Formal Proofs & 10-Surface Audit** | [`primitive_semantics.lean`](FN_Experiment/constitution/primitive_semantics.lean), [`kraft_prefix_free_proof.lean`](FN_Experiment/constitution/kraft_prefix_free_proof.lean) & [`SOURCE_AUDIT_REPORT.md`](FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md) | `0 import`, `0 sorry`, `0` violations across all 10 surfaces |

---

## Standalone Reproduction (Linux / WSL2)

### Prerequisites

- Linux or WSL2 Ubuntu kernel supporting unprivileged user + mount namespaces (`CLONE_NEWUSER | CLONE_NEWNS`) and `pivot_root`
- `g++` (C++20 with static C/C++ runtime `libc.a` / `libstdc++.a`, standard in Ubuntu `build-essential`)
- `python3` (standard library only)
- Bare **Lean `4.36.0`** (`elan toolchain install leanprover/lean4:v4.36.0`, zero Mathlib / zero external imports)

### Mode 1: Cold Verification Without Regenerating Snapshots (Cleanroom Audit)

```bash
git clone --depth 1 https://github.com/yaojunhe123/FN.git fn_verify
cd fn_verify/exp1
mkdir -p fn_phase0/bin

# 1. Bare Lean 4.36.0 formal proofs (-DwarningAsError=true, 0 import, 0 sorry)
lean -DwarningAsError=true FN_Experiment/constitution/primitive_semantics.lean
lean -DwarningAsError=true FN_Experiment/constitution/kraft_prefix_free_proof.lean
lean -DwarningAsError=true held_out_referee/referee_task_theorems.lean

# 2. Separately compile cleanroom static C0 learner, sandbox probes, and cold verifiers
g++ -std=c++20 -O3 -shared -fPIC -Wall -Wextra -Werror fn_phase0/src/learner_sandbox_preload.cpp -ldl -o fn_phase0/bin/libfn_learner_guard.so
g++ -std=c++20 -O3 -static -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/c0_isolated_learner_worker.cpp -o fn_phase0/bin/c0_isolated_learner_worker
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/learner_sandbox_probe.cpp -ldl -o fn_phase0/bin/learner_sandbox_probe
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/c0_kernel_jail_probe.cpp -ldl -o fn_phase0/bin/c0_kernel_jail_probe
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/replay_events_cold.cpp -ldl -o replay_cold
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/verify_phase0_coldstart.cpp -ldl -o verify_coldstart
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/run_round2_counterexample_regressions.cpp -ldl -o round2_regressions

# 3. Independent audit checks
./replay_cold FN_Experiment          # Expected: COLD_DISK_EVENT_REPLAY: events=11/11 pre_strict_eq=PASS post_strict_eq=PASS status=PASS
./verify_coldstart FN_Experiment     # Expected: cow_faults=7/7_PASS S00=10/10_PASS fixture_pre=10/10_PASS fixture_post=10/10_PASS
./round2_regressions FN_Experiment   # Expected: ROUND2_COUNTEREXAMPLE_REGRESSIONS: passed=19/19_PASS
python3 fn_phase0/audit_phase0_provenance.py  # Expected: TEN_SURFACE_PROVENANCE_AND_IP_AUDIT: total_violations=0
```

### Mode 2: Full Regeneration From Zero + ASan & UBSan Check

```bash
cd fn_verify/exp1
python3 fn_phase0/run_phase0_only.py
```

### Mode 3: Cross-Directory & Frozen Constitution Byte-Level Check

```bash
# Output MUST be empty: exp2, exp3, shared_kernel, and frozen constitution files are untouched
git diff fb02d33bd62e2ec6b8c2a7d0843c4cf78beb293d..HEAD -- \
  exp2 exp3 shared_kernel \
  exp1/FN_Experiment/constitution/primitive_semantics.lean \
  exp1/FN_Experiment/constitution/kraft_prefix_free_proof.lean \
  exp1/FN_Experiment/constitution/protocol_v2_3_final.json
```

---

## Phase I Pre-Run Experimental Code Submission (Round-1 Remediated, Awaiting External Review Sign-Off)

- **Gate Status**: `CODE SUBMITTED FOR PRE-RUN REVIEW — ZERO PHASE I TRAINING EXECUTED` (`FN_Experiment/phase1_deliverables/` does **not** exist; formal execution is hard-locked behind explicit `--execute-approved-phase1`).
- **Frozen Phase 0 & Held-Out Referee Guarantee**: `exp1/FN_Experiment/`, `exp1/fn_phase0/`, and `exp1/held_out_referee/` remain bit-identical to commit `3e8e48f903501df511886ff04ce17005d310d314`, and this Phase I remediation commit introduces zero changes to `exp2/`, `exp3/`, `shared_kernel/`, repository root `README.md`, `exp1/FN_Experiment/`, `exp1/fn_phase0/`, or `exp1/held_out_referee/` (`HEAD~1`).
- **Red-Team Remediation Summary**: See [`PHASE1_PRERUN_REDTEAM_REMEDIATION.md`](fn_phase1/PHASE1_PRERUN_REDTEAM_REMEDIATION.md) for the complete `P0-01..07` and `P1-01..09` fix matrix.

### Submitted Phase I Modules

| Component | Path | Responsibility |
| :--- | :--- | :--- |
| **Held-Out Referee Specs** | [`phase1_task_specs.json`](held_out_referee/phase1_task_specs.json), [`phase1_spec_preamble.leanfrag`](held_out_referee/phase1_spec_preamble.leanfrag), [`phase1_referee_theorems.lean`](held_out_referee/phase1_referee_theorems.lean) | Frozen `task_idx=0..17` domain/tick/spec contracts verified in Bare Lean `4.36.0` |
| **Multi-Organ Proof Authority** | [`phase1_proof_authority.hpp`](fn_phase1/include/phase1_proof_authority.hpp), [`phase1_lean_proof_templates.hpp`](fn_phase1/include/phase1_lean_proof_templates.hpp) | Fail-closed routing & `spec_sha256` authority with `phase1Organs` `CallOrgan` Bare Lean verification, RFC 2104 `HMAC-SHA256`, content-addressed in-process proof cache, `.so` vs `CheckedInt128` VM parity, and `KnockedOut` callee trapping |
| **Zero-Prior Quotient Search & Static `C0` Worker** | [`phase1_cleanroom_search.hpp`](fn_phase1/include/phase1_cleanroom_search.hpp), [`c0_phase1_learner_worker.cpp`](fn_phase1/src/c0_phase1_learner_worker.cpp) | Observational quotient pruning (`ObsQuotientBank`) + CEGIS probe splitting, strict `LearnerTopologyEdge`-gated 4-role `LearnerOrgan` execution via serialized `LearnerMechanismState`, anonymous bottleneck profiling, trace-driven modular monoid discovery (`discover_algebraic_closures_from_trace`), and `pivot_root` + `MS_RDONLY` + `EBADF` isolated static worker |
| **Isolated Oracle Comparison Reference** | [`phase1_oracle_reference.hpp`](fn_phase1/include/phase1_oracle_reference.hpp) | Theoretical reference closures (`fair_ranking_eligible = false`), excluded from C0 cleanroom compilation and blocked by cleanroom source/ELF audits |
| **Gated Phase I Orchestrator & Independent Cold Verifiers** | [`run_phase1_experiments.cpp`](fn_phase1/src/run_phase1_experiments.cpp), [`verify_phase1_coldstart.cpp`](fn_phase1/src/verify_phase1_coldstart.cpp), [`replay_phase1_cold.cpp`](fn_phase1/src/replay_phase1_cold.cpp) | Full 5-part `FN v2.3-Final` pipeline gated behind `--execute-approved-phase1` (genuine 6-arm x 9-cell x 20-seed sequence runs, unified 4-arm Stage-4 continual learning, all 8 surgical causal interventions, neutral non-prebaked SVGs/reports), 10-gate + 7-fault CoW cold-start verifier, and bit-exact Kraft + Bare Lean certificate cold replay |
| **Quarantined Red-Team Regression Suite** | [`run_phase1_redteam_regressions.cpp`](fn_phase1/tests_quarantined/run_phase1_redteam_regressions.cpp) | `RT1-01..RT1-16` `/tmp`-only regressions covering `P0-01..07` and `P1-01..09` under `-O3 -Werror` and ASan/UBSan |
| **Pre-Run Compile & Cleanroom Audit** | [`run_phase1_all.py`](fn_phase1/run_phase1_all.py), [`audit_phase1_code_pre_run.py`](fn_phase1/audit_phase1_code_pre_run.py) | One-command `-O3 -Werror` + `-static` + ASan/UBSan build, 10-surface Phase 0 audit + `G1..G7` Phase 1/ELF audit, `--dry-run-gate-check`, `--selftest-authority-and-jail-tmp`, `10+7` coldstart selfcheck, cold replay selfcheck, and `RT1-01..16` |

### Pre-Run Verification Reproduction (Does NOT Execute Phase I Experiments)

```bash
cd fn_verify/exp1

# 1. Run full Phase 0 provenance audit, Phase I code & ELF audits, -O3 & ASan/UBSan builds,
#    dry-run gate lock check, authority+jail selftest, 10+7 coldstart selfcheck, bit-exact replay selfcheck, and RT1-01..16
python3 -B fn_phase1/run_phase1_all.py --pre-run-code-check

# 2. Confirm ZERO bytes changed across frozen exp1 Phase 0 / held_out_referee vs 3e8e48f and outside exp1/README.md + exp1/fn_phase1 vs HEAD~1
git diff --exit-code 3e8e48f903501df511886ff04ce17005d310d314 -- \
  exp1/FN_Experiment exp1/fn_phase0 exp1/held_out_referee
git diff --exit-code HEAD~1 -- \
  exp2 exp3 shared_kernel README.md exp1/FN_Experiment exp1/fn_phase0 exp1/held_out_referee
```

### Post-Approval Execution Command (Run ONLY After Red-Team Sign-Off)

```bash
python3 -B fn_phase1/run_phase1_all.py --execute-approved-phase1
```
