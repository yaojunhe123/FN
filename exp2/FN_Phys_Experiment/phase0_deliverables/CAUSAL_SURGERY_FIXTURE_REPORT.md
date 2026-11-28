# Causal Surgery Functional & Cost Gate Report (exp2)

- Vector-Wise Exact Check: All 16 test inputs verified individually (`per_input_outputs == baseline`, all `ExecStatus::Ok` checked).

| Intervention | Routed Organ | Measured VM Ticks | 16/16 Per-Input Vector Match | Status OK |
| :--- | :---: | :---: | :---: | :---: |
| `Baseline` | `organ_2` | `112` | 16/16 TRUE | OK |
| `TargetOrganKnockout` | fallback `organ_0` | `1264` | 16/16 TRUE | OK |
| `TargetOrganRestoration` | `organ_2` | `112` | 16/16 TRUE | OK |
| `DeterministicNonTargetAblation` (all 4: `{1,3,4,5}`) | `organ_2` | `112` | 16/16 TRUE (4/4) | OK |
| `SeededRandomNonTargetKnockout` (8 SplitMix64 draws) | `organ_2` | `112` | 16/16 TRUE (8/8) | OK |
| `ShamIntervention` | `organ_2` | `112` | 16/16 TRUE | OK |
