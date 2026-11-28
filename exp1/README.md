# FN v2.3-Final — Experiment 1 (CF–Math–CF) Phase 0 Submission

**Status**: `Phase 0 Infrastructure & Forensic Deliverables Frozen for Review (Round-2 Red-Team Remediated)`  
**Important Scope Notice**: This directory contains **ONLY Experiment 1 Phase 0** (physically isolated [`held_out_referee/`](held_out_referee/referee_task_theorems.lean) + OS preload confinement guard, cleanroom Bare Lean 4.36.0 11-AST/12-ALU 128-bit semantics & 1-to-1 field-matched 14-section Kraft codec proofs, POSIX `fsync`-checked append-only CoW storage with 7 fault-injection tests, unified native/`CheckedInt128` VM contracts, trusted proof-submission gate, graph-wired 4-role executable learner organ network, independent cold disk event replay, and `CE-01`..`CE-09` regression evidence). **NO Phase I formal learning experiments have been started.**

---

## Phase 0 Deliverables Index

| # | Deliverable | Path | Summary Result |
| :---: | :--- | :--- | :--- |
| 1 | **Round-2 Counterexample Regressions (`CE-01`..`CE-09`)** | [`FN_Experiment/phase0_deliverables/ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md`](FN_Experiment/phase0_deliverables/ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) | `9/9 PASS` covering P0-01..P0-05 & P1-01..P1-04 |
| 2 | **Round-2 Red-Team Remediation Matrix** | [`FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md`](FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md) | Surgical remediation trace vs `2a325e7` findings |
| 3 | **Held-Out Referee & OS Sandbox Guard** | [`held_out_referee/referee_task_theorems.lean`](held_out_referee/referee_task_theorems.lean) & [`learner_sandbox_preload.cpp`](fn_phase0/src/learner_sandbox_preload.cpp) | `EACCES` verified on referee, fixtures & sibling experiments |
| 4 | **`S00_initial` White-Box Snapshot** | [`FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html`](FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html) | `0` organs, `0` learner organs, Lean `encodeFullOrganome phiS = cppBits` |
| 5 | **Quarantined Fixture Pre/Post & 5D Diff** | [`FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg`](FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg) | Graph-wired 4-role `LearnerOrgan`s, engineering harness `ENG_P1..P8` |
| 6 | **CoW Persistence & Fault-Injection Report** | [`FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md`](FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md) | `7/7 PASS` (`fsync` rollback + cross-layer desync + 1500 dir) |
| 7 | **Independent Cold-Start 10-Gate Report** | [`FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md`](FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md) | `S00=10/10`, `fixture_pre=10/10`, `fixture_post=10/10` |
| 8 | **Cold Disk-Only Event Replay Report** | [`FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md`](FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md) | `11/11` events replayed from disk (`strict_equals=PASS`) |
| 9 | **Bare Lean 4.36.0 Formal Proofs** | [`primitive_semantics.lean`](FN_Experiment/constitution/primitive_semantics.lean) & [`kraft_prefix_free_proof.lean`](FN_Experiment/constitution/kraft_prefix_free_proof.lean) | `0 import`, `0 sorry`, `-DwarningAsError=true` |
| 10 | **Freeze Manifests & 10-Surface Audit** | [`FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md`](FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md) | `0` violations across all 10 audit surfaces |

---

## Standalone Reproduction (Linux / WSL2)

```bash
# Requires g++ (C++20), python3, and Lean 4.36.0
cd exp1
python3 fn_phase0/run_phase0_only.py
```

To independently run cold verification, disk event replay, and `CE-01`..`CE-09` regressions without regeneration:

```bash
cd exp1
g++ -std=c++20 -O3 -shared -fPIC -Wall -Wextra -Werror fn_phase0/src/learner_sandbox_preload.cpp -ldl -o fn_phase0/bin/libfn_learner_guard.so
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/learner_sandbox_probe.cpp -ldl -o fn_phase0/bin/learner_sandbox_probe
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/replay_events_cold.cpp -o replay_cold
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/verify_phase0_coldstart.cpp -ldl -o verify_coldstart
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/run_round2_counterexample_regressions.cpp -ldl -o round2_regressions
./replay_cold FN_Experiment
./verify_coldstart FN_Experiment
./round2_regressions FN_Experiment
python3 fn_phase0/audit_phase0_provenance.py
```
