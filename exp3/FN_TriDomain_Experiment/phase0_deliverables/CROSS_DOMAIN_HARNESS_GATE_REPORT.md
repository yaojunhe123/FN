# Tri-Domain Anti-Unification & Fair Equal-Budget 5-Way Control Report (`MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE`)

- C0 Kernel `pivot_root` Read-Only Jail (8 `TRAIN` pairs ONLY, 0 `TEST` lines mounted, host unmounted + `EROFS` verified): **VERIFIED**
- General MDL `AutoMerge_L3` (`hole_count >= 1`, no hardcoded 2-hole filter): discovered `TypeVars=9`, `PatternHoles=2`, feeding directly into `organ_10002` & `organ_10003` (`adapter_bits=443`, `adapter_ticks=12`)

| Autonomous Arm | Train Hits | Test Passed | Budget Used | Test Ticks | Verified |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `NoTransfer` | 0/8 | 0/16 | 300/300 | 48 | FAIL |
| `RandomTransfer` | 0/8 | 0/16 | 300/300 | 112 | FAIL |
| `ShamTransfer` | 0/8 | 0/16 | 289/300 | 112 | FAIL |
| `AutoSelect_L2` | 0/8 | 0/16 | 300/300 | 144 | FAIL |
| `AutoMerge_L3` | 8/8 | 16/16 | 233/300 | 144 | **PASS** |
