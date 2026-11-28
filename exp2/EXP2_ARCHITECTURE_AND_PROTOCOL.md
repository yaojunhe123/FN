# Experiment 2 (`Phys–Math–Phys` · `FN-PhysX v2.1`) — Phase 0 Architecture & Verification Boundaries

## 1. Unified Trusted Kernel (`../shared_kernel/`)
- Shares the single-source-of-truth C++20 VM, codegen, append-only `.fngenome` CoW page store, 15-section prefix-free Kraft codec, full-payload `event_stream.jsonl` + standalone `replay_state_cli`, non-stub 51-file exporter, 10-gate cold-start verifier, and 10-attack negative sabotage suite (`NEGATIVE_SABOTAGE_REPORT.{md,json}`).
- Eliminates per-track kernel duplication and silent `"0"` fallback codegen.

## 2. Numerical Carriers & `DSL_Memory_15`
- Genuine per-node `CarrierTag` dispatch inside both `unified_ast_vm.hpp` and native `executable.so`: `Int128` (checked overflow), `ModM(m)` (`6 + 3 = 2 mod 7`), arbitrary-precision reduced `ExactRat`, and `WideInt256` outward-rounded `IntervalQ64_64` (including `from_ratio(INT64_MIN, -1) -> PrecisionExhausted`, overflow-safe `width_real()`, and `Select` `HullJoin`).
- `DSL_Memory_15` (`AllocBuf`, `BufLoad`, `Store`, `BufLen`) tested at `N = 100,000` elements with explicit `TrapOutOfBounds`, `TrapTierViolation` (under `Core11`), and `WhileLoop` decreasing-variant `TrapVariant`.

## 3. Honest Phase-0 Fixture Attribution (`NO Phase I Autonomous Learning`)
- `INTERVAL_TIGHTENING_GATE_REPORT.{md,json}` is explicitly classified `MANUAL_PHASE0_NUMERICAL_MECHANISM_FIXTURE`: checks step-by-step inclusion against `ExactRat` ground truth at `T=64` and `T=160` with 17-digit scientific floats, and explicitly distinguishes width reduction from computation speedup.
- `capability_profile.json` marks Phase-I autonomous learning axes as `NOT_IMPLEMENTED_IN_PHASE0`.
