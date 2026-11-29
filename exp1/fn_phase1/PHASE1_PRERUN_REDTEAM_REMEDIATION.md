# Exp1 Phase I Pre-Run Red-Team Remediation Report

**Audit Baseline Commit**: `3e8e48f903501df511886ff04ce17005d310d314`
**Pre-Run Hold Status**: `FN_Experiment/phase1_deliverables` **ABSENT**; formal Phase I execution remains **HARD-LOCKED** (`--execute-approved-phase1` required after external review sign-off).
**Frozen Baseline Invariance**: Zero modifications vs `3e8e48f903501df511886ff04ce17005d310d314` across `exp1/FN_Experiment/`, `exp1/fn_phase0/`, and `exp1/held_out_referee/`, and zero modifications in this commit vs `HEAD~1` across `exp2/`, `exp3/`, `shared_kernel/`, repository root `README.md`, `exp1/FN_Experiment/`, `exp1/fn_phase0/`, or `exp1/held_out_referee/`.

---

## 1. P0 Scientific Blocker Remediation (`P0-01` .. `P0-07`)

| ID | Original Finding | Concrete Remediation | Regression / Gate |
|---|---|---|---|
| **P0-01** | Non-commutativity arms used index selection, snapshot substitution, `eff_budget = 0` (`E_prime`), and fixed hit subtraction (`F_prime`). | Replaced with real per-cell execution in `run_single_operator_sequence_experiment` (`src/run_phase1_experiments.cpp`): each of the 6 arms x 9 grid cells x 20 seeds runs `synthesize_and_certify_in_process` from frozen `S00B` using identical budget `B_budget`, zero index hit counting, zero `E_prime` zero-budget handicap, and zero `F_prime` subtraction. | `RT1-01` |
| **P0-02** | `S02` pre-baked 4 algebraic closure structures in C++ and hardcoded `associative_ok = true` and `variational_cost`. | Replaced with trace-driven discovery `discover_algebraic_closures_from_trace` (`include/phase1_cleanroom_search.hpp`) over empirical organ traces (`0..14`), genuine modular modulus inference, rank-1..3 bilinear composition verification, associative identity checks on 64 triples, real `code_bits`, and VM ticks; isolated the theoretical comparison baseline into `include/phase1_oracle_reference.hpp` (`fair_ranking_eligible = false`). | `RT1-02`, `RT1-03`, `RT1-16`, `G2` |
| **P0-03** | Cleanroom search and static C0 worker embedded problem-specific target constants and pre-designed algebraic loop skeletons. | Removed hardcoded target moduli/recurrences/2D-5mul templates from `include/phase1_cleanroom_search.hpp` and `src/c0_phase1_learner_worker.cpp`. Enforced `FORBIDDEN_CLEANROOM_CONSTANTS` and `FORBIDDEN_ELF_CLEANROOM_STRINGS` in `audit_phase1_code_pre_run.py`. Kept oracle structures isolated in `include/phase1_oracle_reference.hpp`. | `RT1-04`, `G2`, `G4` |
| **P0-04** | Stage-4 continual learning arms cleared `callable_organs` (`Structure_only`), froze single-task `lr`, and reported sample fit `found` as `solved`. | Unified budget (`12000ULL`) and `allow_stage2` across `Frozen_A0_G3`, `Library_Only_A0_G_Grows`, `Structure_Only_A3_G_Fixed_To_G3`, and `Full_FN_G_And_A_CoEvolve`; kept `G_3` (`s03_call`) intact in `Structure_only`; preserved real sequential `LearnerMechanismState` evolution across `U01..U04`; unified `solved == verified_solved`. | `RT1-07`, `--selftest-authority-and-jail-tmp` |
| **P0-05** | `c0_phase1_learner_worker` created a fresh default `LearnerMechanismState`, ignored serialized learner topology/weights, and `ObsQuotientBank` did not steer or prune search. | Serialized full `LearnerMechanismState` (`topology_edges`, `op_prior_weights`, `learner_organs`, search state) via `encode_learner_state_hex` / `decode_learner_state_hex` (`src/c0_phase1_learner_worker.cpp` exits `16` if missing in experiment modes); gated Stage-2 Newton-Horner / algebraic paths strictly on wired `LearnerTopologyEdge` channels; activated `ObsQuotientBank` equivalence-class admission pruning (`collapsed` skipping) and adaptive CEGIS probe splitting. | `RT1-05`, `RT1-06`, `RT1-09` |
| **P0-06** | Report / SVG generators contained a hardcoded comparative winner assertion independent of measured outcomes. | Removed all pre-written winner/ranking strings from `src/run_phase1_experiments.cpp` and added `FORBIDDEN_PREBAKED_CONCLUSIONS` to `audit_phase1_code_pre_run.py`; SVGs and Markdown summaries report strictly measured metrics. | `RT1-08`, `G2` |
| **P0-07** | `verify_phase1_coldstart` computed 5 checks with partial native diff; `replay_phase1_cold` checked event count rather than canonical per-event parity and authority verification. | Upgraded `src/verify_phase1_coldstart.cpp` to full 10-gate verification (`G1`..`G10`, native vs VM differential check across full arity, `vm_ticks`, and domain bounds) plus 7 real dual-slot CoW fault/tamper injections (`F1`..`F7`). Upgraded `src/replay_phase1_cold.cpp` to canonical Kraft `BitWriter` bit-for-bit equality per event, cold Bare Lean 4.36.0 + native/VM re-verification from standalone `proof_certificates/*.lean`, forged-cert rejection, and `strict_equals` stage verification. | `PHASE1_COLDSTART_PRE_RUN_SELFCHECK: 10/10_PASS 7/7_PASS`, `PHASE1_REPLAY_PRE_RUN_SELFCHECK: PASS` |

---

## 2. P1 Engineering & Protocol Remediation (`P1-01` .. `P1-09`)

| ID | Summary of Fix | Verification |
|---|---|---|
| **P1-01** | `D_Shuffled` uses full multi-draw `SplitMix64` Fisher-Yates permutation (`permute_bottleneck_scores_preserving_distribution`) deterministic in `seed` while preserving empirical tension score distribution. | `RT1-13` |
| **P1-02** | Removed synthetic CoW byte/tick fabrication; garbage collection / compaction commits real `FnCowPageStore` append transactions and verifies raw recovery parity. | `RT1-14` |
| **P1-03** | Task progression in `S03` iterates strictly over `profile_anonymous_structural_bottlenecks` sorted by descending `tension_score`. | `RT1-15`, `run_phase1_experiments.cpp` |
| **P1-04** | Surgical causal interventions (`IP-1..IP-8`: organ pruning, CoW unreferenced commit, law toggle, wire cut & rollback, downstream `CallOrgan` knockout, mechanism graft, prior-weight knock-down, rule transplant strict failure check) fail closed without copying `S03` fallback ticks. | `RT1-10`, `--selftest-authority-and-jail-tmp` |
| **P1-05** | Strictly enforced `measure_routed_ticks_strict`: missing or uncertified routes fail closed instead of substituting alternative stage timings. | `RT1-10` |
| **P1-06** | `SearchBudgetMeter` charges cumulative evaluation and quotient-probe budgets and halts search cleanly when `exhausted()`. | `RT1-11` |
| **P1-07** | `LearnerOrgan` topology traversal and `ObsQuotientBank` probe evaluations charge real `learner_network_ticks` and `vm_ticks_spent`. | `RT1-12` |
| **P1-08** | Separated `origin` provenance (`system_discovered_via_c0_eval_ast` vs `referee_theoretical_reference`) in RPAC and stage records; oracle closure reference kept separate from fair ranking. | `RT1-16` |
| **P1-09** | Unified anonymous structural bottleneck profiler operates strictly on live AST node counts and `k=4` vs `k=256` VM tick scaling ratio without task-name heuristics. | `RT1-15` |

---

## 3. Registered Innate Search Priors (`IP-1` .. `IP-4`) & Quarantined Regressions

- **Registered Innate Search Priors**:
  1. `IP-1`: Bottom-up bounded AST enumerator with equivalence-class pruning (`ObsQuotientBank`).
  2. `IP-2`: Checked `int128` VM evaluator with loop depth / tick bounds (`bare_ast_vm.hpp`).
  3. `IP-3`: Newton-Horner finite-difference & modular period-fold generalizer gated strictly by `LearnerTopologyEdge` wiring.
  4. `IP-4`: Trace-driven recurrence & modular monoid synthesizer (`discover_algebraic_closures_from_trace`).
- **Privileged Oracle Isolation**: [`include/phase1_oracle_reference.hpp`](include/phase1_oracle_reference.hpp) is excluded from C0 cleanroom compilation and blocked in cleanroom source/ELF audits (`audit_phase1_code_pre_run.py`).
- **Quarantined Regression Suite (`RT1-01..RT1-16`)**: [`tests_quarantined/run_phase1_redteam_regressions.cpp`](tests_quarantined/run_phase1_redteam_regressions.cpp) executes solely in temporary directories under both `-O3 -Werror` and `-g -fsanitize=address,undefined` via `python3 -B fn_phase1/run_phase1_all.py --pre-run-code-check`, verifying all 16 remediation invariants while leaving `exp1/FN_Experiment/phase1_deliverables` non-existent.
