# Tri-Domain Anti-Unification & 6-Way Control Harness Gate Report (`MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE`)

- Autonomous Phase-I Open-Ended Search: `NOT_IMPLEMENTED_IN_PHASE0`
- Structural `anti_unify_pair(organ_10000, organ_10001)`: `TypeVars=3`, `PatternHoles=2`, distinct parent schema SHA=`d47f534c2653b6da...`
- Schema Instantiation Adapter Cost: `92 bits`, `7 ticks`

| Mode | Passed / 16 | Measured VM Ticks | Adapter Bits | Verified Match |
| :--- | :---: | :---: | :---: | :---: |
| `NoTransfer` | 0/16 | `16` | `0` | FALSE |
| `RandomTransfer` | 0/16 | `48` | `0` | FALSE |
| `ShamTransfer` | 0/16 | `80` | `0` | FALSE |
| `ManualTransfer_L1` | 16/16 | `80` | `92` | TRUE |
| `AutoSelect_L2` | 0/16 | `80` | `0` | FALSE |
| `AutoMerge_L3` | 16/16 | `80` | `92` | TRUE |
