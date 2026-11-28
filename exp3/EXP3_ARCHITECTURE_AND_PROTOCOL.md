# Experiment 3 (`Phys–Math–CF` · `FN-PhysX v2.1`) — Phase 0 Cross-Domain Architecture & Boundaries

## 1. Unified Trusted Kernel (`../shared_kernel/`) & `C0` `pivot_root` Read-Only Jail
- Built on `../shared_kernel/` for AST VM, `.so` codegen, POSIX CoW `.fngenome` pages (`7/7` fault injection + cross-layer checks), Kraft codec, `replay_state_cli`, `TrustedProofAuthority` CSPRNG HMAC Commit Gate, Live Bare Lean `4.36.0` Gate 7, and 10-attack sabotage suite across 7 snapshots (`S00 -> snapshot_A_phys -> snapshot_B_math -> snapshot_C_cf -> snapshot_D_unified`, `fixture_pre`, `fixture_post`).
- `run_blind_transfer_learner` compiles independently of `forensics_vault/` and executes inside `run_in_c0_readonly_jail` (`CLONE_NEWUSER | CLONE_NEWNS` + `pivot_root` + read-only mounts of `/constitution`, `/observations/blind_learner_bank.bin`, and `/observations/train_only_io.txt`). Held-out 16 `TEST` pairs remain solely on the host referee side and are never mounted into the child namespace.

## 2. General MDL Anti-Unification, Shared Enumerator, & End-to-End Instantiation
- `structural_anti_unifier.hpp` checks full semantic `AstNode` equality (`op`, `subop`, `node_tier`, `bound_slot`, `region`, `imm`), implements deep `CarrierBindingSpec::operator==`, and enforces strict hole-count/carrier/tier/modulus checks in `instantiate_schema`.
- `FairBottomUpTuple2Enumerator` orders `Tuple2` Core11 `ModM` ASTs bottom-up across Depth-1, Depth-2, and Depth-3 affine tiers (target `(13*x0, 13*x1 + 11)` sits at rank `6671 > B=300`).
- `AutoMerge_L3` ranks compatible cross-domain merges by full MDL library compression gain (`raw_bits - (schema_bits + fillers_a_bits + fillers_b_bits) > 0`, no `hole_count == 2` filter), yielding `TypeVars = 9`, `PatternHoles = 2`, `adapter_bits = 443`, `adapter_ticks = 12`, `8/8` train, `16/16` held-out test (`budget_used = 233/300`). Its Kraft-serialized `BlindLearnerIpcBundle` directly constructs `organ_10002` (`PolySchema`, zero certs, `UnverifiedOutOfScope`) and instantiates `organ_10003`.

## 3. Live-Verified `R1`/`R2` Suite & Disaggregated `EvidenceLevel` Manifest
- `snapshot_D_unified/proof_certificates/proof_coverage_manifest.json` reports `total_organs = 9`: `7` `UniversalDomainProved` (`10000`, `10005`, `10003`, `10006`, `10007`, `10008`, `10004`), `1` `FiniteConformanceVerified` (`10001` `ExactRat`, blocked from `RouteUpdated`), and `1` `UnverifiedOutOfScope` (`10002` `PolySchema`, zero certificates).
- `ev22_learner_evolved` wires all 4 `LearnerOrganRole`s (`DiagnosticFeatureExtractor`, `?H0` `SubtermGeneratorMacro`, `PruningFilter`, `CandidateScoringPolicy`) via 3 `LearnerTopologyEdge`s verified in Gate 4.
