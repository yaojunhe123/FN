# Exp4 Dev-Power-120 Pilot & Skewed Monte Carlo Calibration Report

## 1. Window Auxiliary Budget Feasibility (`Structure-only`, Dev-Power-120)

| `B_aux_ticks` | Solve Rate | Aux Ticks Spent | `L3` Commits |
| :---: | :---: | :---: | :---: |
| `3000000` | 0.4000 | `349433` | `0` |
| `6000000` | 0.4000 | `349433` | `0` |
| `12000000` | 0.4000 | `349433` | `0` |

## 2. Six-Arm Dual-Ledger Sanity on `Dev-Power-120` (`B_aux = 3,000,000` ticks)

| Arm | Solve Rate | Mean `D_B` | Actual VM Ticks | Aux Ticks | CPU (ms) |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `Frozen` | 0.4000 | 1200110.0 | `38170` | `0` | 18.824 |
| `Library-only` | 0.4000 | 1200040.0 | `42895` | `0` | 21.623 |
| `Structure-only` | 0.4000 | 1200110.0 | `38170` | `349433` | 336.069 |
| `Full_FN` | 0.4000 | 1200040.0 | `42895` | `350767` | 301.331 |
| `Bandit-L1` | 0.4000 | 1200110.0 | `38170` | `0` | 22.324 |
| `WakeSleep-LibRec` | 0.4000 | 1200040.0 | `42895` | `0` | 22.973 |

## 3. Skewed Bounded Null (`skew = +2.0`, `S=20`, `alpha=0.005`) Monte Carlo Calibration

- **MC Trials**: `400`
- **Empirical Two-Sided Type-I Error**: `0.0150`
- **Power vs Zero (`delta=+0.09`)**: `0.9625`
- **Power vs SESOI (`delta=+0.05`, `delta_true=+0.09`)**: `0.9625`
