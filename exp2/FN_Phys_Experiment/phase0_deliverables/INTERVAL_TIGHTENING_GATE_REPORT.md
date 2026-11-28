# Interval Tightening 2x2 Factorial Gate Report (`MANUAL_PHASE0_NUMERICAL_MECHANISM_FIXTURE`)

- Exact Ground Truth Inclusion (ExactRat at every step): **VERIFIED_TRUE**
- Honest Finding at `T=64`: `OpPrecomp` reduces X-width by `1.93563901154822335e+07x`, whereas `InvTighten` alone gives `1.58883702197916657e+08x` at `T=64` (note: width reduction is numerical precision improvement, NOT runtime wall-clock speedup).

| T | Mode | X Width (Q64.64) | Y Width (Q64.64) | ExactRat Included | Status | Attribution |
| :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| 64 | `OpPrecomp=OFF,InvTighten=OFF` | `8.26857864458501596e-10` | `8.26857864458501596e-10` | TRUE | `Valid` | `baseline_naive_wrapping` |
| 64 | `OpPrecomp=ON,InvTighten=OFF` | `4.27175655959288747e-17` | `4.26091453786803243e-17` | TRUE | `Valid` | `precomp_matrix_binary_squaring_only` |
| 64 | `OpPrecomp=OFF,InvTighten=ON` | `5.20417042793042128e-18` | `1.43114686768086585e-17` | TRUE | `Valid` | `circle_and_box_invariant_clamping_only` |
| 64 | `OpPrecomp=ON,InvTighten=ON` | `1.52872506320456125e-17` | `4.26091453786803243e-17` | TRUE | `Valid` | `combined_precomp_plus_circle_invariant` |
| 160 | `OpPrecomp=OFF,InvTighten=OFF` | `8.82515388131834043e+04` | `8.82515388131834043e+04` | TRUE | `Valid` | `baseline_naive_wrapping` |
| 160 | `OpPrecomp=ON,InvTighten=OFF` | `1.52221985016964823e-16` | `1.52276195125589098e-16` | TRUE | `Valid` | `precomp_matrix_binary_squaring_only` |
| 160 | `OpPrecomp=OFF,InvTighten=ON` | `2.47740196412937763e-17` | `2.86229373536173171e-17` | TRUE | `Valid` | `circle_and_box_invariant_clamping_only` |
| 160 | `OpPrecomp=ON,InvTighten=ON` | `1.31567933631115963e-16` | `1.52276195125589098e-16` | TRUE | `Valid` | `combined_precomp_plus_circle_invariant` |
