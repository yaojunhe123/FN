# Exp1 Phase 0 Final Acceptance Report & Formal Phase I Release Application

- **Submission Baseline Base**: `fb02d33bd62e2ec6b8c2a7d0843c4cf78beb293d` + `R5-P0-01` Local Gate Tightening
- **Scope Discipline**: **Phase 0 infrastructure & trusted integration ONLY — ZERO Phase I autonomous learning started.**
- **Untouched Tracks / Constitution**: `exp2/`, `exp3/`, `shared_kernel/`, `constitution/primitive_semantics.lean`, `constitution/kraft_prefix_free_proof.lean`, and `constitution/protocol_v2_3_final.json` remain frozen and bit-identical.

## 1. Round-4 & Round-5 (`R5-P0-01`) Final Gate Closure

1. **Fail-Closed Unified Task Routing & Full Spec Content Hash (`R5-P0-01` + `R4-P0-01`)**:
   - Unregistered `task_idx` and empty `task_name` values fail closed at `TrustedProofRegistry::check_route_coverage`, `ProofAccepted`, `StructureSuperseded`, runtime `evaluate_routed_task` / `fn_eval_task_i128`, and cold verification (`verify_all_organs_via_proof_authority`).
   - Authoritative referee identity `(task_idx, task_name, task_spec_id, spec_fn_name, spec_sha256, domain, ticks)` is keyed by `task_idx` from `held_out_referee/task_domain_specs.json`, binding the full 64-hex `spec_sha256` digest of independent referee spec content inside `CanonicalCertBinding` and checking **every** route referencing an organ on cold recovery.
2. **Separately Built & Isolated `C0` Execution Boundary (`R4-P0-02`)**:
   - Production learner `c0_isolated_learner_worker` is compiled separately as a static cleanroom ELF (`-static -Wall -Wextra -Werror`) containing zero referee/authority strings or headers (audited both on source `S2` and compiled ELF bytes).
   - Launched into a kernel user+mount namespace (`CLONE_NEWUSER | CLONE_NEWNS`, `pivot_root`, `MNT_DETACH`, `MS_RDONLY`, `PR_SET_NO_NEW_PRIVS`) via `O_CLOEXEC` + `execveat(..., empty_env)` with exclusive FDs `{3, 4}` for black-box referee IPC and parent `TrustedProofAuthority` submission.
3. **Finishing Hardening (`P1-01`..`P1-05`)**:
   - Unified `kMaxLeanKraftDecideBits = 8192`; registry-backed `proof_coverage_manifest.json`; standard RFC 2104 `hmac_sha256_hex`; independent compiled native `.so` vs `CheckedInt128` VM differential verifier inside `TrustedProofAuthority`; task-indexed `RefereeTaskSpecRegistry`.

## 2. Independent Verification Scorecard (Full Pipeline)

| Suite | Result | Report / Evidence |
| :--- | :--- | :--- |
| Bare Lean 4.36.0 (`-DwarningAsError=true`) | `3 / 3 PASS` (`0 import`, `0 sorry`) | [`lean_proof_verification_log.json`](lean_proof_verification_log.json) |
| Red-Team Counterexample Suite | **`19 / 19 PASS`** (`CE-01`..`CE-19`) | [`ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| CoW Persistence Fault Injection | **`7 / 7 PASS`** (`fsync`, desync, 1500 dir) | [`COW_FAULT_INJECTION_REPORT.md`](COW_FAULT_INJECTION_REPORT.md) |
| Cold Disk-Only Event Replay | **`11 / 11 PASS`** (`strict_equals=PASS` + Lean certs) | [`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md) |
| Cold-Start 10-Gate Verifier | **`30 / 30 PASS`** (`S00`, `fixture_pre`, `fixture_post`) | [`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md) |
| Ten-Surface Provenance & IP Audit | **`0 violations`** (across 10 surfaces) | [`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md) |

## 3. Application for Phase I Release Approval

All Phase 0 architectural foundations, fail-closed task routing & proof authority bindings, persistence invariants, cleanroom `C0` process isolation boundaries, and regression gates are verified closed. Requesting formal release sign-off to commence **Phase I `S00 -> S00B -> S01 -> S02 -> S03 -> S04`** experiments under the frozen `protocol_v2_3_final.json` protocol.
