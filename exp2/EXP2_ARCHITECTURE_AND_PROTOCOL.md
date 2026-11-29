# Experiment 2 (`Phys–Math–Phys` · `FN-PhysX v2.1`) — Phase 0 Architecture & Verification Boundaries

## 1. Unified Trusted Kernel (`../shared_kernel/`)
- Shares the single-source-of-truth C++20 VM, `.so` codegen, POSIX `open/pread/pwrite/fsync` append-only CoW `.fngenome` store, 15-section Kraft codec, `replay_state_cli`, `TrustedProofAuthority` RFC 2104 CSPRNG HMAC Commit Gate, Live Bare Lean `4.36.0` Gate 7 `.lean` trusted-proposition verifier + 5-way negative refutation (including `P0-01` `n = n := rfl`), `held_out_referee/` task/domain/tick-budget contracts with runtime `TrapOutOfBounds` (`P0-02`), **7-test CoW fault injection (`F1..F7` with cross-layer L2/Status/Route desync checks)**, and 10-attack negative sabotage suite.
- Gate 7 binds `rot345_preserves_radius_sq` strictly to 2D rotation `(3x - 4y, 4x + 3y)`, `closedTriangularSum_safe_and_exact` to closed/bounded sums, and `modAdd_comm_assoc_bounded` to `ModM` addition, persisting individual `.lean` proof certificates and disaggregated `proof_coverage_manifest.json`.
- `fixture_post` wires all 4 `LearnerOrganRole`s (`DiagnosticFeatureExtractor`, `?H0` `SubtermGeneratorMacro`, `PruningFilter`, `CandidateScoringPolicy`) via `LearnerTopologyEdge`s with severed-topology causality checks in Gate 4.

## 2. Numerical Carriers & `DSL_Memory_15`
- Per-node `CarrierTag` dispatch in both VM and `executable.so`: `Int128`, `ModM(m)`, arbitrary-precision reduced `ExactRat`, and `WideInt256` outward-rounded `IntervalQ64_64` (full `FnNativeFullVal` Gate 3 differential check across `[iv_lo, iv_hi]`, `(rat_num, rat_den)`, 4 lanes, and 128-bit `BitAnd`/`BitXor`).
- `DSL_Memory_15` (`AllocBuf`, `BufLoad`, `Store`, `BufLen`) verified at `N = 100,000` elements with explicit `TrapOutOfBounds`, `TrapTierViolation`, and `WhileLoop` `TrapVariant`.

## 3. Honest Phase-0 Fixture Attribution & Scope Separation (`NO Phase I Autonomous Learning`)
- `INTERVAL_TIGHTENING_GATE_REPORT.{md,json}` (`MANUAL_PHASE0_NUMERICAL_MECHANISM_FIXTURE`) tests rotation `[[3/5,-4/5],[4/5,3/5]]` at `T=64` and `T=160` against `ExactRat` ground truth: iterative arms (`OpPrecomp=OFF`) verify `full_trajectory_steps_1_to_T`, while squaring arms (`OpPrecomp=ON`) explicitly verify `target_horizon_endpoint_T_only` (`full_trajectory_1_to_T_included: null`). Both preserve exact `T=64`/`T=160` interval bounds while distinguishing width reduction from computation speedup.
- `CAUSAL_SURGERY_FIXTURE_REPORT.{md,json}` (`MANUAL_PHASE0_CAUSAL_SURGERY_FIXTURE`) asserts `ExecStatus::Ok` and exact `16/16` per-input vector equality against Baseline (`112 -> 1264 -> 112` ticks), separating `DeterministicNonTargetAblation` (`4/4` non-targets `{1,3,4,5}`) and SplitMix64 `SeededRandomNonTargetKnockout` (`8/8` draws).
