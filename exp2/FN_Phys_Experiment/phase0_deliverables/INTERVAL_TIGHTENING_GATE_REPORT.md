# Interval Tightening 2x2 Factorial Gate Report (`MANUAL_PHASE0_NUMERICAL_MECHANISM_FIXTURE`)

- Endpoint-T ExactRat Inclusion (All 8 Conditions): **VERIFIED_TRUE**
- Stepwise Full-Trajectory ExactRat Inclusion (`OpPrecomp=OFF` 4/4 Conditions): **VERIFIED_TRUE** (`OpPrecomp=ON` evaluates jump matrix $M^T$ at target horizon $T$ directly and reports `N/A` for intermediate trajectory steps)
- Empirical Result Preserved at `T=64`: `OpPrecomp=ON,InvTighten=OFF` X-width ratio `1.93563901154822335e+07x`; `OpPrecomp=OFF,InvTighten=ON` achieves narrower X-width ratio `1.58883702197916657e+08x` (`5.20417e-18` vs `1.52873e-17` joint).

| T | Mode | X Width (Q64.64) | Y Width (Q64.64) | Inclusion Scope | Full Traj 1..T | Endpoint T | Status | Attribution |
| :---: | :--- | :---: | :---: | :--- | :---: | :---: | :---: | :--- |
| 64 | `OpPrecomp=OFF,InvTighten=OFF` | `8.26857864458501596e-10` | `8.26857864458501596e-10` | `full_trajectory_steps_1_to_T` | `TRUE` | TRUE | `Valid` | `baseline_naive_wrapping` |
| 64 | `OpPrecomp=ON,InvTighten=OFF` | `4.27175655959288747e-17` | `4.26091453786803243e-17` | `target_horizon_endpoint_T_only` | `N/A (jump_T_only)` | TRUE | `Valid` | `precomp_matrix_binary_squaring_only` |
| 64 | `OpPrecomp=OFF,InvTighten=ON` | `5.20417042793042128e-18` | `1.43114686768086585e-17` | `full_trajectory_steps_1_to_T` | `TRUE` | TRUE | `Valid` | `circle_and_box_invariant_clamping_only` |
| 64 | `OpPrecomp=ON,InvTighten=ON` | `1.52872506320456125e-17` | `4.26091453786803243e-17` | `target_horizon_endpoint_T_only` | `N/A (jump_T_only)` | TRUE | `Valid` | `combined_precomp_plus_circle_invariant` |
| 160 | `OpPrecomp=OFF,InvTighten=OFF` | `8.82515388131834043e+04` | `8.82515388131834043e+04` | `full_trajectory_steps_1_to_T` | `TRUE` | TRUE | `Valid` | `baseline_naive_wrapping` |
| 160 | `OpPrecomp=ON,InvTighten=OFF` | `1.52221985016964823e-16` | `1.52276195125589098e-16` | `target_horizon_endpoint_T_only` | `N/A (jump_T_only)` | TRUE | `Valid` | `precomp_matrix_binary_squaring_only` |
| 160 | `OpPrecomp=OFF,InvTighten=ON` | `2.47740196412937763e-17` | `2.86229373536173171e-17` | `full_trajectory_steps_1_to_T` | `TRUE` | TRUE | `Valid` | `circle_and_box_invariant_clamping_only` |
| 160 | `OpPrecomp=ON,InvTighten=ON` | `1.31567933631115963e-16` | `1.52276195125589098e-16` | `target_horizon_endpoint_T_only` | `N/A (jump_T_only)` | TRUE | `Valid` | `combined_precomp_plus_circle_invariant` |
