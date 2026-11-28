# Experiment 3 (`Phys–Math–CF` · `FN-PhysX v2.1`) — Phase 0 Cross-Domain Architecture & Boundaries

## 1. Unified Trusted Kernel (`../shared_kernel/`) & Origin Isolation
- Uses `../shared_kernel/` for AST VM, `.so` codegen, append-only `.fngenome` CoW pages, 15-section Kraft codec, `replay_state_cli` disk replay, 51-file white-box snapshots (`snapshot_A_phys -> snapshot_B_math -> snapshot_C_cf -> snapshot_D_unified`), dynamic 10-gate verification, and 10-attack negative sabotage testing.
- `include/blind_learner_bank.hpp` exposes ONLY `AnonymousOrganHandle` (zero `origin`, zero `birth_stage`), while `forensics_vault/origin_audit_vault.hpp` lives in an audit-checked separate directory. `CarrierTag` exposure is explicitly logged in the prior exposure ledger.

## 2. Structural Anti-Unification & 6-Way Control Fixture
- `include/structural_anti_unifier.hpp` runs recursive `anti_unify_pair(a, b)` + `instantiate_schema(...)` on distinct blind parent organs `organ_10000` (`ModM(1000000007)`) and `organ_10001` (`ExactRat`), producing polymorphic parent schema `organ_10002` (`TypeVar` + `PatternHole`s) with measured `adapter_bits > 0` and `adapter_ticks > 0`.
- `CROSS_DOMAIN_HARNESS_GATE_REPORT.{md,json}` executes all 6 control modes (`NoTransfer`, `RandomTransfer`, `ShamTransfer`, `ManualTransfer_L1`, `AutoSelect_L2`, `AutoMerge_L3`) on 16 test vectors while explicitly marking `phase1_open_ended_autonomous_discovery = NOT_IMPLEMENTED_IN_PHASE0`.
