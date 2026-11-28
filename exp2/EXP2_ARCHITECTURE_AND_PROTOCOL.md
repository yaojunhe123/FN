# FN-PhysX v2.1 Experiment 2 (`Phys -> Math -> Phys`) Engineering & Code Architecture

## 1. Four-Zone Physical Isolation Architecture

1. **`zone_a_phase0_core` (`fn_phase0/include/`)**: 4KB CoW dual-superblock `.fngenome` store, prefix-free `.kraft.bin` codec, `WideInt256` / `IntervalQ64` / `ExactRat` / `CheckedInt128` carriers, `DSL-Core` (11 constructors) + `DSL-Memory` (+3 buffer constructors), 51-file white-box snapshot exporter, and deterministic SVG/HTML/MD renderer.
2. **`zone_b_phys_learner` (Future Phase I Cleanroom Learner)**: Strictly blind to oracle parameters and external library files (`Regime C0: Cleanroom`), reading only unlabeled multi-IC double channels `w[0..k-1]` over pipe IPC.
3. **`zone_c_lean_verifier` (`FN_Phys_Experiment/constitution/*.lean`)**: Bare Lean 4.36.0 (`0 import`, `0 sorry`, `-DwarningAsError=true`) proving `WideInt256` inclusion, outward-rounded interval `HullJoin`, discrete-invariant manifold intersection soundness, semigroup (`T >= 1`) vs monoid (`T = 0`) halving, and prefix-free `Encode/Decode`.
4. **`zone_d_heldout_oracles` (Isolated Process & Baselines)**: Exact event-driven collision / 1D sheet / reaction ODE oracles, MuJoCo 4.0.1 / ASE 3.29.0 cross-checks, isolated 10-axis evaluator (`eval_10axis_runner`), and fair-budget external baselines (`SINDy`, `AI Poincare`, `Sparse Jacobian-Rank`, `DreamCoder`, `Stormer-Verlet`).

## 2. Numerical Carrier Separation & `2x2` Manifold Tightening Gate

- **`Int128` (`CheckedInt128`)**: Conditional associativity only when all intermediate terms are overflow-safe (counterexample at `M = 2^127 - 1`: `(M+1)+(-1) = TrapOverflow != M = M+(1-1)`).
- **`ModM(m)`**: Explicitly separates prime fields from composite modulus rings.
- **`ExactRat`**: Reduced arbitrary-precision `(num, den)` auditing 4 separate costs `(alu_steps, bit_ops, output_bit_len, peak_ram_bytes)` and separating full value expansion from symbolic powers.
- **`IntervalQ64_64` (`WideInt256`)**: 128x128 -> 256-bit exact product avoids `1.0 * 1.0 = 2^128` overflow; outward rounding + `HullJoin` branching on overlapping guards (`[0,2] < [1,3]`) + `2x2` factorial isolation of `OpPrecomp` vs `InvTighten` (requiring explicit proof of `I(F_disc(s)) = I(s)` before any state tightening).

## 3. Sixteen Physics Scenarios & Five Acceptance Boundaries

- **9 Reducible Scenarios (`P01a`, `P01b`, `P02..P08`)** + **7 Adversarial/Identifiability Scenarios (`PT1..PT7`: damped, chaotic pendulum, 3D cluster, inelastic chain, `PT5` stroboscopic aliasing with multi-step distinguishability check, `PT6` hidden DOF `MultiBranchConflict`, `PT7` coordinate gauge equivalence)**.
- **6 Separate Geometric Certificates**: `det(DF)=1`, `DF(s)^T J(F(s)) DF(s)=J(s)`, exact energy `H`, discrete shadow `H_h`, momentum/reversibility, and long-horizon bound.
- **5 Independent Invariant Metrics**: generic Jacobian rank delta, polynomial subalgebra independence, global fiber witness (`x^2` vs `x`), quotient closure, and observable recovery.
