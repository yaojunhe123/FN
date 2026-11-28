# FN-PhysX v2.1 — Experiment 2 (Phys–Math–Phys) Phase 0 & Kernel Gate Submission

**Status**: `Phase 0 White-Box Infrastructure & PhysX Numerical Kernel Gate Verified`  
**Important Scope Notice**: This directory contains **ONLY Experiment 2 Phase 0 and Numerical Kernel Gate artifacts** (constitutional Bare Lean 4.36.0 proofs, `DSL-Core` 11-op + `DSL-Memory` 3-op typed AST, `WideInt256` outward-rounded `IntervalQ64` arithmetic, `ExactRat` 4-metric bit-complexity ledger, dual `S00_initial` + `S00_memory_initial` pristine snapshots, quarantined `2x2` conservation-manifold interval tightening fixture, 10-gate cold-start verifier, causal surgery harness, and 10-surface provenance/IP-redaction audit). **NO Phase I formal training experiments have been started.**

---

## Deliverables Index

| # | Deliverable | Path | Summary Result |
| :---: | :--- | :--- | :--- |
| 1 | **`S00_initial` & `S00_memory_initial` White-Box Snapshots** | [`FN_Phys_Experiment/phase0_deliverables/S00_initial/whitebox_report.html`](FN_Phys_Experiment/phase0_deliverables/S00_initial/whitebox_report.html) | `0` organs, `0` laws, `51` white-box files (`41` base + `10` PhysX) per snapshot |
| 2 | **Quarantined Fixture Pre/Post & 5D Diff** | [`FN_Phys_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg`](FN_Phys_Experiment/phase0_deliverables/quarantined_fixture_sandbox/fixture_diff/structure_diff.svg) | L2 Write-Once `OrganPayload #0` unchanged across `Superseded` |
| 3 | **`2x2` Factorial Interval Tightening & `ExactRat` Ledger** | [`FN_Phys_Experiment/phase0_deliverables/INTERVAL_TIGHTENING_GATE_REPORT.md`](FN_Phys_Experiment/phase0_deliverables/INTERVAL_TIGHTENING_GATE_REPORT.md) | `WideInt256` Q64.64 wrapping comparison (`Off/Off`, `On/Off`, `Off/On`, `On/On`) + `(3/2)^T` bit growth |
| 4 | **Independent Cold-Start 10-Gate Report** | [`FN_Phys_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md`](FN_Phys_Experiment/phase0_deliverables/COLD_START_RECOVERY_REPORT.md) | `S00=10/10`, `S00_mem=10/10`, `fixture_pre=10/10`, `fixture_post=10/10` |
| 5 | **Event-Chain & Causal Surgery Reports** | [`FN_Phys_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md`](FN_Phys_Experiment/phase0_deliverables/EVENT_REPLAY_REPORT.md) | `11/11` micro-events verified + Knockout/Restoration/Random/Sham checks |
| 6 | **Bare Lean 4.36.0 Formal Proofs** | [`FN_Phys_Experiment/constitution/phys_carrier_and_interval_semantics.lean`](FN_Phys_Experiment/constitution/phys_carrier_and_interval_semantics.lean) & [`kraft_phys_prefix_free_proof.lean`](FN_Phys_Experiment/constitution/kraft_phys_prefix_free_proof.lean) | `0 import`, `0 sorry`, `-DwarningAsError=true` |
| 7 | **Architecture & Source Audit Report** | [`EXP2_ARCHITECTURE_AND_PROTOCOL.md`](EXP2_ARCHITECTURE_AND_PROTOCOL.md) & [`SOURCE_AUDIT_REPORT.md`](FN_Phys_Experiment/phase0_deliverables/SOURCE_AUDIT_REPORT.md) | `0` violations across all audit surfaces |

---

## Standalone Reproduction (Linux / WSL2)

```bash
cd exp2
python3 fn_phase0/run_phase0_only.py
```
