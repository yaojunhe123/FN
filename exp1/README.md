# FN v2.3-Final — Experiment 1 (CF–Math–CF) Phase 0 Submission

**Status**: `Phase 0 Infrastructure & Forensic Deliverables Frozen for Review (Post-Audit Remediated)`  
**Important Scope Notice**: This directory contains **ONLY Experiment 1 Phase 0** (physically isolated [`held_out_referee/`](held_out_referee/referee_task_theorems.lean), cleanroom Bare Lean 4.36.0 11-AST/12-ALU 128-bit semantics & 14-section lossless Kraft codec proofs, POSIX append-only 4KB dual-superblock CoW page storage with 5-test crash/corruption fault injection, `S00_initial` snapshot, quarantined synthetic fixture replay, independent cold disk event replay, live Lean AST 10-gate cold-start verifier, and 10-surface provenance/IP-redaction audit). **NO Phase I formal learning experiments have been started.**

---

## Phase 0 Deliverables Index

| # | Deliverable | Path | Summary Result |
| :---: | :--- | :--- | :--- |
| 1 | **Red-Team Remediation Matrix** | [`FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md`](FN_Experiment/phase0_deliverables/PHASE0_REMEDIATION_VERIFICATION_REPORT.md) | All 6 P0 defects & 10 directives verified end-to-end |
| 2 | **Held-Out Referee Isolation** | [`held_out_referee/referee_task_theorems.lean`](held_out_referee/referee_task_theorems.lean) | Task-specific formulas removed from cleanroom `constitution/` |
| 3 | **`S00_initial` White-Box Snapshot** | [`FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html`](FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html) | `0` organs, `0` learner organs, `0` laws, `42` files |
| 4 | **Quarantined Fixture Pre/Post & 5D Diff** | [`FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg`](FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg) | Executable `LearnerOrgan` ASTs, 8D capability `0->8/8` |
| 5 | **CoW Persistence & Fault-Injection Report** | [`FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md`](FN_Experiment/phase0_deliverables/COW_FAULT_INJECTION_REPORT.md) | `5/5 PASS` (prefix immutability, torn EOF, SB fallback, bit-flip, `1500` dir) |
| 6 | **Independent Cold-Start 10-Gate Report** | [`FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md`](FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md) | `S00=10/10`, `fixture_pre=10/10`, `fixture_post=10/10` (Live Lean AST checked) |
| 7 | **Cold Disk-Only Event Replay Report** | [`FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md`](FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md) | `11/11` events replayed in separate process from disk JSONL/Kraft (`strict_equals=PASS`) |
| 8 | **Bare Lean 4.36.0 Formal Proofs** | [`FN_Experiment/constitution/primitive_semantics.lean`](FN_Experiment/constitution/primitive_semantics.lean) & [`kraft_prefix_free_proof.lean`](FN_Experiment/constitution/kraft_prefix_free_proof.lean) | `0 import`, `0 sorry`, `-DwarningAsError=true` |
| 9 | **Freeze Manifests & 10-Surface Audit** | [`FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md`](FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md) | `0` violations across all 10 audit surfaces |

---

## Standalone Reproduction (Linux / WSL2)

```bash
# Requires g++ (C++20), python3, and Lean 4.36.0
cd exp1
python3 fn_phase0/run_phase0_only.py
```

To independently replay events from disk and cold-verify committed snapshots without regenerating:

```bash
cd exp1
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/replay_events_cold.cpp -o replay_cold
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror fn_phase0/src/verify_phase0_coldstart.cpp -ldl -o verify_coldstart
./replay_cold FN_Experiment
./verify_coldstart FN_Experiment
python3 fn_phase0/audit_phase0_provenance.py
```
