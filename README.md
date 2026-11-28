# FN Experimental Program Repository

This repository implements the **Unified Shared Kernel (`shared_kernel/`)**, formal **Bare Lean 4.36.0** constitutional proofs (`0 import`, `0 sorry`, `-DwarningAsError=true`), and **Phase 0 & Kernel Gate Verification** packages across three experimental tracks (**NO Phase I autonomous formal learning has been started**).

## Unified Architecture

- **`shared_kernel/`**: Single trusted C++20 kernel shared across `exp1/`, `exp2/`, and `exp3/`:
  - True 4-carrier AST Virtual Machine & trap-accurate C++20 `.so` codegen (`Int128`, `ModM`, full reduced `ExactRat`, outward-rounded `WideInt256` `IntervalQ64_64`, `DSL-Core 11`, `DSL-Memory 15` supporting $N \ge 10^5$, strict tier/bounds/variant traps, zero silent `"0"` codegen fallback);
  - True append-only persistent Copy-on-Write `.fngenome` page store preserving immutable L2 organ pages across epochs with alternating superblock crash fallback and direct on-disk payload verification;
  - Complete 15-section prefix-free codec & full-payload `event_stream.jsonl` supporting independent subprocess replay (`shared_kernel/bin/replay_state_cli`) solely from disk `S00` + `event_stream.jsonl`;
  - Full non-stub white-box exporters, dynamic 10-gate cold-start verifiers (zero hardcoded `true`s; unimplemented Phase-I probes explicitly marked `NOT_IMPLEMENTED_IN_PHASE0`), and an automated **10-Attack Negative / Sabotage Suite** (`NEGATIVE_SABOTAGE_REPORT.{md,json}`).

## Experiments (Phase 0 & Kernel Gates Only)

| Directory | Track | Phase-0 Status & Key Deliverables | Entry |
| :---: | :--- | :--- | :--- |
| **`shared_kernel/`** | **Shared Kernel** | Single Source of Truth (VM, Codegen, Append-Only CoW, Codec, Replay CLI, Sabotage Suite) | `shared_kernel/include/fn_shared/` |
| **`exp1/`** | **`CF–Math–CF`** | Phase 0 Baseline + 10-Gate Cold-Start + 10-Attack Sabotage Verified | [`exp1/README.md`](exp1/README.md) |
| **`exp2/`** | **`Phys–Math–Phys`** | 4-Carrier VM, `N=100,000` Memory, `ExactRat`-Verified Rotation Wrapping Fixture, Causal Surgery | [`exp2/README.md`](exp2/README.md) |
| **`exp3/`** | **`Phys–Math–CF`** | Isolated Blind Bank, Structural Anti-Unifier, 6-Way Control Fixture, `A/B/C/D` Snapshots | [`exp3/README.md`](exp3/README.md) |

## Quick Reproduction

```bash
cd exp1 && python3 fn_phase0/run_phase0_only.py
cd ../exp2 && python3 fn_phase0/run_phase0_only.py
cd ../exp3 && python3 fn_phase0/run_phase0_only.py
```
