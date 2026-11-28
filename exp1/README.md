# FN v2.3-Final — Experiment 1 (CF–Math–CF) Phase 0 Submission

**Status**: `Phase 0 Infrastructure & Forensic Deliverables Frozen for Review`  
**Important Scope Notice**: This directory contains **ONLY Experiment 1 Phase 0** (constitutional Bare Lean 4.36.0 proofs, 11 unified low-level typed AST constructors, 7-layer mutability-separated 4KB CoW page storage, prefix-free Kraft codec, `S00_initial` snapshot, quarantined synthetic fixture replay, 10-gate cold-start verifier, and 9-surface provenance/IP-redaction audit). **NO Phase I formal learning experiments have been started.**

---

## Phase 0 Deliverables Index

| # | Deliverable | Path | Summary Result |
| :---: | :--- | :--- | :--- |
| 1 | **`S00_initial` White-Box Snapshot** | [`FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html`](FN_Experiment/phase0_deliverables/S00_initial/whitebox_report.html) | `0` organs, `0` laws, `0` routes, `41` white-box files |
| 2 | **Quarantined Fixture Pre/Post & 5D Diff** | [`FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg`](FN_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg) | L2 Write-Once `OrganPayload #0` unchanged across `Superseded` |
| 3 | **Independent Cold-Start 10-Gate Report** | [`FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md`](FN_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md) | `S00=10/10`, `fixture_pre=10/10`, `fixture_post=10/10` |
| 4 | **Event-Chain Hash Replay Report** | [`FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md`](FN_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md) | `11/11` events covering all 10 event types verified from `S00` |
| 5 | **Bare Lean 4.36.0 Formal Proofs** | [`FN_Experiment/constitution/primitive_semantics.lean`](FN_Experiment/constitution/primitive_semantics.lean) & [`kraft_prefix_free_proof.lean`](FN_Experiment/constitution/kraft_prefix_free_proof.lean) | `0 import`, `0 sorry`, `-DwarningAsError=true` |
| 6 | **Source Manifest & 9-Surface Audit** | [`FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md`](FN_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md) | `0` violations across all 9 audit surfaces |

---

## Standalone Reproduction (Linux / WSL2)

```bash
# Requires g++ (C++20), python3, and Lean 4.36.0
cd exp1
python3 fn_phase0/run_phase0_only.py
```

To cold-verify the already committed snapshots without re-running generation:

```bash
cd exp1
g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror \
  fn_phase0/src/verify_phase0_coldstart.cpp -ldl -o verify_coldstart
./verify_coldstart FN_Experiment
python3 fn_phase0/audit_phase0_provenance.py
```
