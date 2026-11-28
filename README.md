# FN Experimental Program Repository

This repository implements the **Unified Shared Kernel (`shared_kernel/`)**, formal **Bare Lean 4.36.0** constitutional proofs (`0 import`, `0 sorry`, `-DwarningAsError=true`), and **Phase 0 & Kernel Gate Verification** packages across three experimental tracks (**NO Phase I autonomous formal learning has been started**).

## Unified Architecture (`shared_kernel/`)

Single trusted C++20 kernel shared by `exp1/`, `exp2/`, and `exp3/`:
- **True 4-Carrier AST VM & Native C++20 `.so` Codegen**: `Int128` (checked overflow), `ModM`, reduced `ExactRat`, `WideInt256` outward-rounded `IntervalQ64_64`, `DSL-Core 11`, `DSL-Memory 15` (`N >= 100,000`), full 128-bit `BitAnd`/`BitXor`, strict tier/bounds/variant traps, and zero silent `"0"` codegen fallback.
- **POSIX Append-Only Persistent CoW Page Store (`cow_page_store.hpp`)**: `::open(..., O_CREAT | O_RDWR, ...)` (zero `O_TRUNC`), `::pread`/`::pwrite`, dual `::fsync` transaction barriers, alternating 4KB superblock slots, unbounded chained `FnDirPage` directories (`>64` organs & `>100` entries), on-disk write-once SHA-256 verification, and 6-test live fault-injection (`COW_FAULT_INJECTION_REPORT.{md,json}`).
- **Open-Ended Learner Organ Network**: Dynamic `LearnerOrgan`s + `LearnerTopologyEdge`s with full Kraft serialization and native `.so` parity (zero fixed `probe_mask` slots).
- **Cryptographic Commit Gate & Live Bare Lean 4.36.0 Gate 7**: `OrganBirth` clamps status to `CandidateUnverified`; `RouteUpdated` rejects unverified targets; `CertAttached` verifies `TrustedRefereeReceipt`; Gate 7 rejects `def` declarations and runs live Bare Lean `4.36.0 -DwarningAsError=true` AST+spec evaluation + negative tamper checks.
- **Strict Cold-Start & Anti-Regression Suites**: Full `FnNativeFullVal` 4-lane/interval Gate 3 differential check, strict Gate 5 file-set equality (`listed == on_disk`), Gate 8 acyclic provenance DAG check, Gate 10 physical 4KB prefix-page immutability, 10-attack sabotage suite, and the `R01..R14` Cross-Version Non-Regression Suite (`shared_kernel/CROSS_VERSION_REGRESSION_REPORT.{md,json}`).

## Experiments (Phase 0 & Kernel Gates Only)

| Directory | Track | Verified Phase-0 Deliverables & Mechanisms | Entry |
| :---: | :--- | :--- | :--- |
| **`shared_kernel/`** | **Shared Kernel** | Unified VM, Codegen, POSIX CoW, Codec, Replay CLI, Gate 7 Live Lean, `14/14` `R01..R14` Regression Suite | [`shared_kernel/CROSS_VERSION_REGRESSION_REPORT.md`](shared_kernel/CROSS_VERSION_REGRESSION_REPORT.md) |
| **`exp1/`** | **`CF-Math-CF`** | `S00_initial` (41 files), `6/6` POSIX CoW Faults, `10/10` Cold-Start Gates, `CE-01..CE-15` Regressions, `C0` Kernel Jail & `LD_PRELOAD` Sandbox | [`exp1/README.md`](exp1/README.md) |
| **`exp2/`** | **`Phys-Math-Phys`** | 4-Carrier VM, `N=100,000` Memory, Scoped `ExactRat` Interval Fixture (`T=64`/`160`), Vector+Status Causal Surgery, `10/10` Gates | [`exp2/README.md`](exp2/README.md) |
| **`exp3/`** | **`Phys-Math-CF`** | OS-Isolated Blind Learner (`chmod 0000` `EACCES`), Plotkin LGG + Real `BitWriter` Costs, Fair Budget `B=300` 5-Way Controls (`ManualTransfer_L1_Oracle` separate), Live Lean `R1` + 4-Organ `R2` | [`exp3/README.md`](exp3/README.md) |

## Quick Reproduction

```bash
cd exp1 && python3 fn_phase0/run_phase0_only.py
cd ../exp2 && python3 fn_phase0/run_phase0_only.py
cd ../exp3 && python3 fn_phase0/run_phase0_only.py
cd .. && g++ -std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror -Ishared_kernel/include shared_kernel/src/run_cross_version_regression.cpp -ldl -o shared_kernel/bin/run_cross_version_regression && ./shared_kernel/bin/run_cross_version_regression .
```
