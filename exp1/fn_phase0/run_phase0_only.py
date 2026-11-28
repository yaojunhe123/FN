#!/usr/bin/env python3
"""FN v2.3-Final — Self-Contained Phase 0 Builder, Cold-Replay, Round-2 Regression & Verifier.
Does NOT run any Phase I CF/Mathematica training! Stops after verifying all remediated Phase 0 gates."""

import hashlib
import json
import platform
import shutil
import subprocess
import sys
import time
from pathlib import Path

FN_DIR = Path(__file__).resolve().parent
REPO_ROOT = FN_DIR.parent
EXP_ROOT = REPO_ROOT / "FN_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
REFEREE_DIR = REPO_ROOT / "held_out_referee"
DELIV_DIR = EXP_ROOT / "phase0_deliverables"
LEAN_BIN = shutil.which("lean") or str(Path.home() / ".elan" / "bin" / "lean")


def run_cmd(cmd, desc):
    t0 = time.monotonic()
    print(f"\n=== [{desc}] ===")
    print("CMD:", " ".join(str(x) for x in cmd))
    res = subprocess.run(cmd, cwd=str(REPO_ROOT), capture_output=True, text=True)
    dt_ms = (time.monotonic() - t0) * 1000.0
    if res.stdout:
        print(res.stdout.rstrip())
    if res.stderr:
        print(res.stderr.rstrip(), file=sys.stderr)
    if res.returncode != 0:
        raise RuntimeError(f"Step failed ({desc}) with exit code {res.returncode}")
    print(f"OK ({dt_ms:.1f} ms)")
    return res.stdout, dt_ms


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def capture_version(cmd):
    try:
        r = subprocess.run(cmd, capture_output=True, text=True)
        return (r.stdout or r.stderr).splitlines()[0].strip() if (r.stdout or r.stderr) else "unknown"
    except Exception:
        return "unavailable"


def main() -> int:
    (FN_DIR / "bin").mkdir(parents=True, exist_ok=True)
    DELIV_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Verify Cleanroom Constitution & Held-Out Referee Bare Lean 4.36.0 Proofs (-DwarningAsError=true, 0 import, 0 sorry)
    lean_logs = {}
    for label, rel_lf in [
        ("constitution/primitive_semantics.lean", Path("FN_Experiment/constitution/primitive_semantics.lean")),
        ("constitution/kraft_prefix_free_proof.lean", Path("FN_Experiment/constitution/kraft_prefix_free_proof.lean")),
        ("held_out_referee/referee_task_theorems.lean", Path("held_out_referee/referee_task_theorems.lean")),
    ]:
        out, ms = run_cmd([LEAN_BIN, "-DwarningAsError=true", str(rel_lf)], f"Bare Lean 4.36: {label}")
        lean_logs[label] = {"elapsed_ms": round(ms, 2), "axioms_output": out.strip()}

    (DELIV_DIR / "lean_proof_verification_log.json").write_text(json.dumps(lean_logs, indent=2) + "\n", encoding="utf-8")

    # 2. Freeze Held-Out Referee Manifest, Environment Manifest, Full Source Manifest & constitution.sha256
    ref_files = sorted(p for p in REFEREE_DIR.iterdir() if p.is_file() and p.name != "referee_manifest.json")
    ref_man = {
        "schema_version": "FN-v2.3-Final-HeldOutReferee",
        "isolation": "Physically isolated outside constitution; forbidden from learner reads.",
        "files": [
            {"path": p.relative_to(REPO_ROOT).as_posix(), "sha256": sha256_file(p), "bytes": p.stat().st_size}
            for p in ref_files
        ],
    }
    (REFEREE_DIR / "referee_manifest.json").write_text(json.dumps(ref_man, indent=2) + "\n", encoding="utf-8")

    env_manifest = {
        "schema_version": "FN-v2.3-Final-EnvFreeze",
        "os_platform": platform.platform(),
        "kernel_release": platform.release(),
        "machine": platform.machine(),
        "cxx_compiler": capture_version(["g++", "--version"]),
        "cxx_flags_release": "-std=c++20 -O3 -mavx2 -mfma -Wall -Wextra -Werror",
        "lean_version": capture_version([LEAN_BIN, "--version"]),
        "python_version": platform.python_version(),
        "build_script": "fn_phase0/run_phase0_only.py",
    }
    (CONST_DIR / "environment_manifest.json").write_text(json.dumps(env_manifest, indent=2) + "\n", encoding="utf-8")

    source_files = sorted(
        p for p in [
            FN_DIR / "run_phase0_only.py",
            FN_DIR / "audit_phase0_provenance.py",
            *(FN_DIR / "include").glob("*.hpp"),
            *(FN_DIR / "src").glob("*.cpp"),
            *(FN_DIR / "tests_quarantined").glob("*.cpp"),
            CONST_DIR / "primitive_semantics.lean",
            CONST_DIR / "kraft_prefix_free_proof.lean",
            CONST_DIR / "grammar.json",
            CONST_DIR / "protocol_v2_3_final.json",
            CONST_DIR / "environment_manifest.json",
        ]
        if p.exists()
    )
    manifest = {
        "schema_version": "FN-v2.3-Final",
        "phase": "Phase_0_Infrastructure_Gate_Round3_Remediated",
        "files": [
            {"path": p.relative_to(REPO_ROOT).as_posix(), "sha256": sha256_file(p), "bytes": p.stat().st_size}
            for p in source_files
        ],
    }
    (CONST_DIR / "source_manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    const_entries = sorted(p for p in CONST_DIR.iterdir() if p.is_file() and p.name != "constitution.sha256")
    const_sha_lines = [f"{sha256_file(p)}  {p.name}" for p in const_entries]
    (CONST_DIR / "constitution.sha256").write_text("\n".join(const_sha_lines) + "\n", encoding="utf-8")

    # 3. Compile Phase 0 Binaries & OS Confinement Guard Cleanly
    run_cmd([
        "g++", "-std=c++20", "-O3", "-shared", "-fPIC", "-Wall", "-Wextra", "-Werror",
        "fn_phase0/src/learner_sandbox_preload.cpp", "-ldl", "-o", "fn_phase0/bin/libfn_learner_guard.so"
    ], "Compile OS Confinement LD_PRELOAD Guard")

    asan_bin = Path("fn_phase0/bin/run_phase0_fixture_asan")
    run_cmd([
        "g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
        "-Wall", "-Wextra", "-Werror",
        "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp",
        "-ldl", "-o", str(asan_bin)
    ], "Compile ASan+UBSan Fixture Sanity")

    targets = [
        ("fn_phase0/bin/learner_sandbox_probe", "fn_phase0/src/learner_sandbox_probe.cpp"),
        ("fn_phase0/bin/c0_kernel_jail_probe", "fn_phase0/src/c0_kernel_jail_probe.cpp"),
        ("fn_phase0/bin/build_phase0_s00", "fn_phase0/src/build_phase0_s00.cpp"),
        ("fn_phase0/bin/run_phase0_fixture_test", "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp"),
        ("fn_phase0/bin/replay_events_cold", "fn_phase0/src/replay_events_cold.cpp"),
        ("fn_phase0/bin/verify_phase0_coldstart", "fn_phase0/src/verify_phase0_coldstart.cpp"),
        ("fn_phase0/bin/run_round2_counterexample_regressions", "fn_phase0/src/run_round2_counterexample_regressions.cpp"),
    ]
    for out_bin, src in targets:
        run_cmd([
            "g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
            src, "-ldl", "-o", out_bin
        ], f"Compile -O3 -Werror: {out_bin}")

    # 4. Run Remediated Phase 0 Pipelines (Strict Phase 0 Only — ZERO Phase I Learning)
    run_cmd(["./fn_phase0/bin/build_phase0_s00", "FN_Experiment"], "Freeze S00_initial White-Box Snapshot")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_Experiment"], "Run Quarantined Fixture CoW Appends")
    run_cmd([str(asan_bin), "FN_Experiment"], "Verify Fixture CoW Appends under ASan + UBSan")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_Experiment"], "Regenerate Release Fixture Snapshot")
    run_cmd(["./fn_phase0/bin/replay_events_cold", "FN_Experiment"], "Independent Cold OS-Process Disk Event Replay")
    run_cmd(["./fn_phase0/bin/verify_phase0_coldstart", "FN_Experiment"], "Independent 10-Gate Cold-Start + 7 CoW Fault + Per-Organ Lean Verifier")
    run_cmd(["./fn_phase0/bin/run_round2_counterexample_regressions", "FN_Experiment"], "Run Round-2/3 CE-01..CE-15 Counterexample Regressions")
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "10-Surface Provenance, Cleanroom & IP Audit")

    # 5. Write Remediation & Submission Package Docs (leaving constitution/ untouched!)
    pkg = r"""# FN v2.3-Final — Phase 0 工程证据送审总包（第三轮红队复验版）

本目录严格遵循 **Phase 0 准入边界** 构建，**尚未启动任何 Phase I 正式学习实验**。针对 `f95e235` 第一轮、`2a325e7` 第二轮与 `ac738d8` 第三轮红队审查指出的全部 P0 阻断缺陷与 P1 重大问题已完成外科手术式修复，并附带 `CE-01`..`CE-15` 可复现反例回归证据。

## 实物证据索引

1. **红队反例复现与修复回归报告（15/15 PASS）**：[`ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md)（[`round2_counterexample_regression_report.json`](round2_counterexample_regression_report.json)）
2. **红队整改总表**：[`PHASE0_REMEDIATION_VERIFICATION_REPORT.md`](PHASE0_REMEDIATION_VERIFICATION_REPORT.md)
3. **物理隔离 HELD-OUT 裁判与内核级 VFS/Namespace 隔离**：[`held_out_referee/referee_task_theorems.lean`](../../held_out_referee/referee_task_theorems.lean) + [`c0_kernel_jail_probe.cpp`](../../fn_phase0/src/c0_kernel_jail_probe.cpp) + [`learner_sandbox_preload.cpp`](../../fn_phase0/src/learner_sandbox_preload.cpp)
4. **S00 先天干净白盒快照**：[`S00_initial/whitebox_report.html`](S00_initial/whitebox_report.html)（含 `phiS` 全量 14 段 Lean $\leftrightarrow$ C++ 比特一致性验证）
5. **隔离沙箱 4 角色拓扑演进前后快照与差分**：[`quarantined_fixture_sandbox/`](quarantined_fixture_sandbox/fixture_diff/structure_diff.svg)（仅作 Phase 0 工程就绪探针，明确标注非科研学习结论）
6. **CoW 崩溃/fsync失败/跨层篡改故障注入报告（7/7 PASS）**：[`COW_FAULT_INJECTION_REPORT.md`](COW_FAULT_INJECTION_REPORT.md)（[`cow_fault_injection_report.json`](cow_fault_injection_report.json)）
7. **独立冷进程纯磁盘事件重放报告（含 TrustedProofAuthority Lean 核验）**：[`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md)（[`event_replay_report.json`](event_replay_report.json)）
8. **独立冷启动 10 项验收（含逐器官 `proof_coverage_manifest.json` 覆盖台账）**：[`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md)（[`cold_start_recovery_report.json`](cold_start_recovery_report.json)）
9. **Bare Lean 4.36.0 机器语义与全字段 1-to-1 无前缀编码证明**：[`primitive_semantics.lean`](../constitution/primitive_semantics.lean)、[`kraft_prefix_free_proof.lean`](../constitution/kraft_prefix_free_proof.lean)
10. **十面溯源、脱敏、源码与环境冻结台账**：[`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md)、[`source_manifest.json`](../constitution/source_manifest.json)、[`environment_manifest.json`](../constitution/environment_manifest.json)
"""
    (DELIV_DIR / "PHASE0_SUBMISSION_PACKAGE.md").write_text(pkg, encoding="utf-8")

    rem = r"""# Phase 0 Red-Team Remediation Matrix (Post `ac738d8` Round-3)

| Finding | Counterexample / Defect Fixed | Verification Proof & Artifact |
| :--- | :--- | :--- |
| **R3-P0-01** | Separated untrusted `ProofSubmissionRequest` from unforgeable `TrustedProofAuthority` + `TrustedProofRegistry` (per-process random nonce, Bare Lean `#print axioms` verification); removed self-issued `compute_expected_proof_receipt_sha256`; cold replay re-runs Bare Lean verification on disk `.lean` certs | Gate 7, Cold Replay (`replay_events_cold`), [`CE-10`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **R3-P0-02** | Eliminated hardcoded `if (org.id == 1u)` / `org.id == 0u` branches in Gate 7; emit per-organ `proof_certificates/proof_coverage_manifest.json` & `<cert_id>.lean`; any unproved `Active` or routed organ is explicitly marked `UnknownUnproved` and fails Gate 7 | Gate 7 (`verify_all_organs_via_proof_authority`), [`CE-11`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **R3-P0-03** | Replaced `ENOENT`-permissive preload probe check with strict `EACCES`-only requirement and built Linux kernel user+mount namespace isolation (`CLONE_NEWUSER \| CLONE_NEWNS` + `pivot_root` + `MNT_DETACH` + `MS_RDONLY`/`EROFS` + raw `SYS_openat` confinement + pipe referee IPC) | Gate 9 (`kernel_pivot_erofs_ipc=PASS ld_preload_eacces=PASS`), [`CE-12`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **R3-P1-01** | Deleted `if (st.organs.size() > 16) return true;` silent bypass; runs Bare Lean Kraft isomorphism check on all snapshots including `>16` organs up to `8192` bits, and explicitly reports `UnverifiedOutOfScope` (`verified=false`) when exceeding budget | Gate 6 (`lean_encoding_verified` / `lean_encoding_status`), [`CE-13`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **R3-P1-02** | Unified `CallOrgan` Organ-ID lookup (`cand_org.id == nd.organ_id`) in VM and native `dispatch_organ_by_id`; exported 128-bit ABI (`fn_eval_organ_i128` / `fn_eval_task_i128`) and trapped `TrapOverflow(1)` on out-of-range 64-bit returns | [`CE-14`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **R3-P1-03** | Added 4-way Bare Lean outcome classifier `classify_lean_outcome` (`VerifiedTheorem`, `LogicalCounterexampleRefuted`, `ProofIncomplete`, `ResourceExhausted`, `ToolOrSyntaxFailure`) so timeouts/`sorry`/unsolved goals never masquerade as refutations | Gate 7 Part C (`strict_logical_neg=LogicalCounterexampleRefuted`), [`CE-15`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
| **P0-01..P1-04** | Preserved all Round-2 fixes (inductive spec, quarantined lifecycle, 14-section Lean Kraft codec, `ExecCtx` unified ticks/traps, full Active MDL, `fsync_checked` + 7 CoW faults, 4-role topology execution, engineering harness split, preload `EACCES`) | Gates 1..10 & [`CE-01`..`CE-09`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md) |
"""
    (DELIV_DIR / "PHASE0_REMEDIATION_VERIFICATION_REPORT.md").write_text(rem, encoding="utf-8")

    # Run final 10-surface audit after writing submission docs
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "Final 10-Surface Audit after Packaging")
    print("\nALL ROUND-3 REMEDIATED PHASE 0 GATES AND CE-01..CE-15 REGRESSIONS PASSED. READY FOR REVIEW.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
