#!/usr/bin/env python3
"""FN v2.3-Final — Self-Contained Shared Phase 0 Builder, Verifier & Packager.
Does NOT run any Phase I CF/Mathematica training! Stops after verifying Phase 0 gates."""

import hashlib
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

FN_DIR = Path(__file__).resolve().parent
REPO_ROOT = FN_DIR.parent
EXP_ROOT = REPO_ROOT / "FN_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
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


def main() -> int:
    (FN_DIR / "bin").mkdir(parents=True, exist_ok=True)
    DELIV_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Verify Bare Lean 4.36.0 Proofs (-DwarningAsError=true, 0 import, 0 sorry) using relative paths
    lean_logs = {}
    for lf in ["primitive_semantics.lean", "kraft_prefix_free_proof.lean"]:
        rel_lf = Path("FN_Experiment") / "constitution" / lf
        out, ms = run_cmd([LEAN_BIN, "-DwarningAsError=true", str(rel_lf)], f"Bare Lean 4.36: {lf}")
        lean_logs[lf] = {"elapsed_ms": round(ms, 2), "axioms_output": out.strip()}

    (DELIV_DIR / "lean_proof_verification_log.json").write_text(json.dumps(lean_logs, indent=2), encoding="utf-8")

    # 2. Freeze Constitution Source Manifest & constitution.sha256
    source_files = sorted(
        p for p in [
            *(FN_DIR / "include").glob("*.hpp"),
            *(FN_DIR / "src").glob("*.cpp"),
            *(FN_DIR / "tests_quarantined").glob("*.cpp"),
            CONST_DIR / "primitive_semantics.lean",
            CONST_DIR / "kraft_prefix_free_proof.lean",
            CONST_DIR / "grammar.json",
            CONST_DIR / "protocol_v2_3_final.json",
        ]
        if p.exists()
    )
    manifest = {
        "schema_version": "FN-v2.3-Final",
        "phase": "Phase_0_Infrastructure_Gate",
        "files": [
            {"path": p.relative_to(REPO_ROOT).as_posix(), "sha256": sha256_file(p), "bytes": p.stat().st_size}
            for p in source_files
        ],
    }
    (CONST_DIR / "source_manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")

    const_entries = sorted(p for p in CONST_DIR.iterdir() if p.is_file() and p.name != "constitution.sha256")
    const_sha_lines = [f"{sha256_file(p)}  {p.name}" for p in const_entries]
    (CONST_DIR / "constitution.sha256").write_text("\n".join(const_sha_lines) + "\n", encoding="utf-8")

    # 3. Compile Phase 0 Binaries cleanly (zero third-party proprietary headers!)
    asan_bin = Path("fn_phase0/bin/run_phase0_fixture_asan")
    run_cmd([
        "g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
        "-Wall", "-Wextra", "-Werror",
        "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp",
        "-ldl", "-o", str(asan_bin)
    ], "Compile ASan+UBSan Fixture Sanity")

    targets = [
        ("fn_phase0/bin/build_phase0_s00", "fn_phase0/src/build_phase0_s00.cpp"),
        ("fn_phase0/bin/run_phase0_fixture_test", "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp"),
        ("fn_phase0/bin/verify_phase0_coldstart", "fn_phase0/src/verify_phase0_coldstart.cpp"),
    ]
    for out_bin, src in targets:
        run_cmd([
            "g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
            src, "-ldl", "-o", out_bin
        ], f"Compile -O3 -Werror: {out_bin}")

    # 4. Run Phase 0 Pipelines (Strict Phase 0 Only — ZERO Phase I Learning)
    run_cmd(["./fn_phase0/bin/build_phase0_s00", "FN_Experiment"], "Freeze S00_initial White-Box Snapshot")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_Experiment"], "Run Quarantined Fixture & Event Replay")
    run_cmd([str(asan_bin), "FN_Experiment"], "Verify Fixture under ASan + UBSan")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_Experiment"], "Regenerate Release Fixture Snapshot")
    run_cmd(["./fn_phase0/bin/verify_phase0_coldstart", "FN_Experiment"], "Independent Cold-Start 10-Gate Verifier")
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "9-Surface Provenance & IP Redaction Audit")

    # 5. Write Submission Index Package
    pkg = """# FN v2.3-Final — Phase 0 工程证据送审总包

本目录严格遵循 **Phase 0 准入边界** 构建，**尚未启动任何 Phase I 正式学习实验**。六项送审实物证据索引如下：

1. **S00 先天白盒快照**：[`S00_initial/`](S00_initial/whitebox_report.html)（含 `genome.fngenome`、`genome.kraft.bin`、自动生成 SVG 拓扑图及 `manifest.json` 证实 `0` 习得器官、`0` 习得定律）
2. **隔离沙箱人工夹具前后快照与五维差分**：[`quarantined_fixture_sandbox/`](quarantined_fixture_sandbox/fixture_diff/structure_diff.svg)（完整覆盖 10 类事件、7 层写一次不可变性及 `fixture_pre -> fixture_post` 差分）
3. **独立进程冷启动恢复 10 项验收报告**：[`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md)（[`cold_start_recovery_report.json`](cold_start_recovery_report.json)）
4. **事件级加密哈希链增量重放报告**：[`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md)（[`event_replay_report.json`](event_replay_report.json)）
5. **Bare Lean 4.36.0 无前缀编解码与机器语义形式化证明**：[`primitive_semantics.lean`](../constitution/primitive_semantics.lean)、[`kraft_prefix_free_proof.lean`](../constitution/kraft_prefix_free_proof.lean) 及 [`lean_proof_verification_log.json`](lean_proof_verification_log.json)
6. **源码清单与九面审计台账（含脱敏核查）**：[`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md)（[`source_and_provenance_audit.json`](source_and_provenance_audit.json)）与 [`source_manifest.json`](../constitution/source_manifest.json)
"""
    (DELIV_DIR / "PHASE0_SUBMISSION_PACKAGE.md").write_text(pkg, encoding="utf-8")
    # Run audit one final time after writing submission package
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "Final 9-Surface Audit after Packaging")
    print("\nALL PHASE 0 GATES COMPLETED SUCCESSFULLY. READY FOR REVIEW.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
