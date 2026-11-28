# FN Experimental Program Repository

This repository organizes the **FN v2.3-Final** and **FN-PhysX v2.1** research program into self-contained experiment directories.

## Experiments

| Directory | Experiment | Scope & Status | Entry |
| :---: | :--- | :--- | :--- |
| **`exp1/`** | **Experiment 1: CF–Math–CF** (`FN v2.3-Final`) | **Phase 0 Infrastructure & Forensic Deliverables Frozen for Review** (NO Phase I formal learning started) | [`exp1/README.md`](exp1/README.md) |
| **`exp2/`** | **Experiment 2: Phys–Math–Phys** (`FN-PhysX v2.1`) | **Phase 0 & PhysX Numerical Kernel Gate Verified for Review** (NO Phase I formal learning started) | [`exp2/README.md`](exp2/README.md) |
| **`exp3/`** | **Experiment 3: Phys–Math–CF** (`FN-PhysX v2.1`) | **Phase 0 & Cross-Domain Infrastructure Gate Verified for Review** (NO Phase I formal learning started) | [`exp3/README.md`](exp3/README.md) |

## Quick Reproduction

```bash
# Experiment 1
cd exp1 && python3 fn_phase0/run_phase0_only.py

# Experiment 2
cd ../exp2 && python3 fn_phase0/run_phase0_only.py

# Experiment 3
cd ../exp3 && python3 fn_phase0/run_phase0_only.py
```
