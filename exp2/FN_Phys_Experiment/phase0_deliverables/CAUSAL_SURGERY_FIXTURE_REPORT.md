# Causal Surgery Functional & Cost Gate Report (exp2)

| Intervention | Routed Organ | Measured VM Ticks | Functional Checksum Matches |
| :--- | :---: | :---: | :---: |
| `Baseline` | `organ_2` | `112` | TRUE |
| `TargetOrganKnockout` | fallback `organ_0` | `1264` | TRUE |
| `TargetOrganRestoration` | `organ_2` | `112` | TRUE |
| `RandomNonTargetKnockout` | `organ_2` | `112` | TRUE |
| `ShamIntervention` | `organ_2` | `112` | TRUE |
