# Dev-Power-120 Feasibility & 20-Seed Statistical Calibration Report

- **Dataset**: `Dev-Power-120_ONLY_disjoint_from_formal_750` (20 seeds x 6 arms)

## Auxiliary Budget Grid (`Structure-only`, Seed 0)

| `B_aux_ticks` | SolveRate | Aux Ticks Spent | L3 Commits | Graveyard |
| --- | --- | --- | --- | --- |
| `3000000` | 0.0917 | `5435007` | `0` | `108` |
| `6000000` | 0.0917 | `5435007` | `0` | `108` |
| `12000000` | 0.0917 | `5435007` | `0` | `108` |

## 20-Seed x 6-Arm Summary (`B_aux = 3,000,000`)

| Arm | SolveRate (Mean +/- SD) | Mean D_B | L3 Commits (20 seeds) | Graveyard (20 seeds) |
| --- | --- | --- | --- | --- |
| `Frozen` | 0.1042 +/- 0.0182 | `1791670.0` | `0` | `0` |
| `Library-only` | 0.1042 +/- 0.0182 | `1791670.0` | `0` | `0` |
| `Structure-only` | 0.1042 +/- 0.0182 | `1791670.0` | `0` | `2160` |
| `Full_FN` | 0.1042 +/- 0.0182 | `1791670.0` | `0` | `2160` |
| `Bandit-L1` | 0.1042 +/- 0.0182 | `1791720.0` | `0` | `0` |
| `WakeSleep-LibRec` | 0.1042 +/- 0.0182 | `1791670.0` | `0` | `0` |

## 10,000-Trial Finite-Sample Calibration (`S=20`, `alpha=0.005`)

- Skewed (`+2.0`) Empirical Type-I Error: `0.0048`
- Normal Empirical Type-I Error: `0.0026`
- Laplace Empirical Type-I Error: `0.0032`
