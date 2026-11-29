#!/usr/bin/env python3
"""
Exp4 Gate G5-0 Unified Runner (`run_g5_0_all.py`).

Supports:
  - `python3 fn_g5_0/run_g5_0_all.py --stage1-only [--exp4-root ...]`
      Read-only Stage-1 provenance, manifest lock, call-chain, 4-track TSV, and Bare Lean check.
      Writes zero tracked files by default (100% byte-idempotent across repeated executions),
      and emits an optional JSON receipt when `--receipt-out <path>` is supplied.
  - `python3 fn_g5_0/run_g5_0_all.py`
      Runs the exact same Stage-1 & manifest lock check AT ENTRY (Step 0) BEFORE compiling,
      BEFORE running Red-Team/Pilot, and NEVER silently rewrites EXP4_V1_2_1_FROZEN_PROTOCOL.md
      or constitution/manifest.sha256.json!
"""

import argparse
import concurrent.futures
import hashlib
import json
import pathlib
import subprocess
import sys

PINNED_MANIFEST_SHA256 = "9e7b5024c8787e1b039031a34a6fb90ea1b19e3aa00c9b7b3f9aa6d1b1d9f0a8"
LEAN_BIN = "/home/yaojunhe/.elan/bin/lean"


def sha256_file(p: pathlib.Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def run_step(name: str, cmd: list[str], cwd: pathlib.Path) -> str:
    print(f"\n=== [{name}] ===")
    res = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    if res.stdout.strip():
        print(res.stdout.strip())
    if res.stderr.strip():
        print(res.stderr.strip())
    if res.returncode != 0:
        raise RuntimeError(f"Step failed ({res.returncode}): {name}")
    return res.stdout


def verify_entry_manifest_lock(exp4_root: pathlib.Path) -> str:
    m_path = exp4_root / "constitution" / "manifest.sha256.json"
    if not m_path.is_file():
        raise RuntimeError(f"Missing frozen manifest at entry: {m_path}")
    actual_sha = sha256_file(m_path)
    if actual_sha != PINNED_MANIFEST_SHA256:
        raise RuntimeError(
            f"ENTRY_MANIFEST_LOCK_VIOLATION: expected {PINNED_MANIFEST_SHA256}, got {actual_sha}"
        )
    m_data = json.loads(m_path.read_text(encoding="utf-8"))
    for rel_k, expected_h in sorted(m_data.items()):
        tf = exp4_root / rel_k
        if not tf.is_file():
            raise RuntimeError(f"ENTRY_MANIFEST_MISSING_TARGET: {rel_k}")
        got_h = sha256_file(tf)
        if got_h != expected_h:
            raise RuntimeError(
                f"ENTRY_MANIFEST_FILE_TAMPERED: {rel_k} expected={expected_h} actual={got_h}"
            )
    print(f"ENTRY_MANIFEST_LOCK_OK: {actual_sha} ({len(m_data)} files verified)")
    return actual_sha


def run_stage1_checks(
    exp4_root: pathlib.Path,
    cl_theory_root: str = "",
    cl_native_root: str = "",
    cl_synth_root: str = "",
    extra_evidence_json: str = "",
    skip_git_head_manifest_check: bool = False,
    write_audit_json: bool = False,
    receipt_out: str = "",
) -> None:
    # Step 0a: Fast entry manifest lock check (collects error if any, still runs full auditor so ALL semantic/hash/git violations are reported!)
    entry_lock_err = None
    manifest_sha = "MISSING"
    try:
        manifest_sha = verify_entry_manifest_lock(exp4_root)
    except Exception as exc:
        entry_lock_err = str(exc)
        print(f"ENTRY_LOCK_ALERT: {entry_lock_err}", file=sys.stderr)

    # Step 0b: Full Stage-1 & provenance auditor
    audit_cmd = [
        sys.executable,
        str(exp4_root / "fn_g5_0" / "audit_g5_0_provenance.py"),
        "--exp4-root",
        str(exp4_root),
    ]
    if cl_theory_root:
        audit_cmd += ["--cl-theory-root", cl_theory_root]
    if cl_native_root:
        audit_cmd += ["--cl-native-root", cl_native_root]
    if cl_synth_root:
        audit_cmd += ["--cl-synth-root", cl_synth_root]
    if extra_evidence_json:
        audit_cmd += ["--extra-evidence-json", extra_evidence_json]
    if skip_git_head_manifest_check:
        audit_cmd.append("--skip-git-head-manifest-check")
    if write_audit_json:
        audit_cmd.append("--write-audit-json")
    run_step("Stage-1 Provenance, Call-Chain & Evidence Gate", audit_cmd, cwd=exp4_root)
    if entry_lock_err is not None:
        raise RuntimeError(entry_lock_err)

    # Step 0c: Verify constitutional Bare Lean 4.36.0 files
    for lf in ["dsl_meta_and_fuel_semantics.lean", "kraft_meta_prefix_free_proof.lean"]:
        run_step(f"Bare Lean: {lf}", [LEAN_BIN, "-DwarningAsError=true", str(exp4_root / "constitution" / lf)], cwd=exp4_root)

    if receipt_out:
        git_root = exp4_root.parent
        head_sha = "NO_GIT"
        if (git_root / ".git").exists():
            head_sha = subprocess.check_output(["git", "-C", str(git_root), "rev-parse", "HEAD"], text=True).strip()
        rec = {
            "schema_version": "FN-Exp4-G5-0-Stage1-Receipt-v1",
            "git_head": head_sha,
            "pinned_manifest_sha256": manifest_sha,
            "deliverables_sha256": {
                "cl_ontology_reuse_manifest.json": sha256_file(exp4_root / "constitution" / "cl_ontology_reuse_manifest.json"),
                "protocol_change_audit_ledger.json": sha256_file(exp4_root / "constitution" / "protocol_change_audit_ledger.json"),
                "cl_four_track_semantics.tsv": sha256_file(exp4_root / "constitution" / "cl_four_track_semantics.tsv"),
                "EXP4_V1_2_1_FROZEN_PROTOCOL.md": sha256_file(exp4_root / "EXP4_V1_2_1_FROZEN_PROTOCOL.md"),
            },
            "stage1_status": "PASS",
        }
        pathlib.Path(receipt_out).write_text(json.dumps(rec, indent=2) + "\n", encoding="utf-8")


def main() -> int:
    ap = argparse.ArgumentParser(description="Exp4 Gate G5-0 Runner")
    ap.add_argument("--stage1-only", action="store_true", help="Run Stage-1 read-only verification only")
    ap.add_argument("--exp4-root", default=str(pathlib.Path(__file__).resolve().parent.parent))
    ap.add_argument("--cl-theory-root", default="")
    ap.add_argument("--cl-native-root", default="")
    ap.add_argument("--cl-synth-root", default="")
    ap.add_argument("--extra-evidence-json", default="")
    ap.add_argument("--skip-git-head-manifest-check", action="store_true")
    ap.add_argument("--receipt-out", default="")
    args = ap.parse_args()

    exp4_root = pathlib.Path(args.exp4_root).resolve()
    root = exp4_root / "fn_g5_0"
    bin_dir = root / "bin"

    if args.stage1_only:
        run_stage1_checks(
            exp4_root=exp4_root,
            cl_theory_root=args.cl_theory_root,
            cl_native_root=args.cl_native_root,
            cl_synth_root=args.cl_synth_root,
            extra_evidence_json=args.extra_evidence_json,
            skip_git_head_manifest_check=args.skip_git_head_manifest_check,
            write_audit_json=False,
            receipt_out=args.receipt_out,
        )
        print("\nSTAGE-1 READ-ONLY AUDIT PASSED!")
        return 0

    # Full run: MUST pass Stage-1 entry lock & provenance BEFORE compiling or running Pilot!
    run_stage1_checks(
        exp4_root=exp4_root,
        cl_theory_root=args.cl_theory_root,
        cl_native_root=args.cl_native_root,
        cl_synth_root=args.cl_synth_root,
        extra_evidence_json=args.extra_evidence_json,
        skip_git_head_manifest_check=args.skip_git_head_manifest_check,
        write_audit_json=False,
    )

    bin_dir.mkdir(parents=True, exist_ok=True)
    compile_jobs = [
        ("worker", ["g++", "-std=c++20", "-O3", "-static", "-DFN_EXP4_CLEANROOM_WORKER_ONLY=1",
                    "-Wall", "-Wextra", "-Werror",
                    "fn_g5_0/src/c0_meta_learner_worker.cpp", "-o", "fn_g5_0/bin/c0_meta_learner_worker"]),
        ("build_s03", ["g++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", "-Ifn_g5_0/include",
                       "fn_g5_0/src/build_g5_0_s03.cpp", "-o", "fn_g5_0/bin/build_g5_0_s03"]),
        ("replay_cli", ["g++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", "-Ifn_g5_0/include",
                        "fn_g5_0/src/replay_exp4_cold_cli.cpp", "-ldl", "-o", "fn_g5_0/bin/replay_exp4_cold_cli"]),
        ("verify_rel", ["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "-Ifn_g5_0/include",
                        "fn_g5_0/src/run_g5_0_verification_and_redteam.cpp", "-ldl", "-o", "fn_g5_0/bin/run_g5_0_verification_and_redteam"]),
        ("verify_asan", ["g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                         "-Wall", "-Wextra", "-Werror", "-Ifn_g5_0/include",
                         "fn_g5_0/src/run_g5_0_verification_and_redteam.cpp", "-ldl", "-o", "fn_g5_0/bin/run_g5_0_verification_and_redteam_asan"]),
        ("pilot_rel", ["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "-Ifn_g5_0/include",
                       "fn_g5_0/src/run_g5_pilot_and_power.cpp", "-lpthread", "-o", "fn_g5_0/bin/run_g5_pilot_and_power"]),
    ]

    print("\n=== [Parallel C++20 Compilation (Worker + Release + ASan/UBSan)] ===")
    with concurrent.futures.ThreadPoolExecutor() as pool:
        futs = {pool.submit(subprocess.run, cmd, cwd=str(exp4_root), capture_output=True, text=True): name for name, cmd in compile_jobs}
        for fut, name in futs.items():
            r = fut.result()
            if r.returncode != 0:
                print(r.stdout)
                print(r.stderr)
                raise RuntimeError(f"Compile failed: {name}")
    print("PARALLEL_COMPILE_OK (6/6 targets)")

    run_step("Freeze S03_initial", [str(bin_dir / "build_g5_0_s03"), "FN_Exp4_G5_0_Experiment/phase0_deliverables/S03_initial"], cwd=exp4_root)
    run_step("Verification & RedTeam (ASan+UBSan)", [str(bin_dir / "run_g5_0_verification_and_redteam_asan"), str(exp4_root), str(bin_dir / "c0_meta_learner_worker")], cwd=exp4_root)
    run_step("Verification & RedTeam (-O3)", [str(bin_dir / "run_g5_0_verification_and_redteam"), str(exp4_root), str(bin_dir / "c0_meta_learner_worker")], cwd=exp4_root)
    run_step("Dev-Power-120 20-Seed Pilot & Calibration", [str(bin_dir / "run_g5_pilot_and_power"), str(exp4_root), str(bin_dir / "c0_meta_learner_worker")], cwd=exp4_root)

    snap_json = (exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables" / "dev_pilot_snapshot" / "snapshot.sha256").read_text().split()[0]
    run_step("Cold Disk Replay CLI (Real Pilot Snapshot)", [
        str(bin_dir / "replay_exp4_cold_cli"),
        "FN_Exp4_G5_0_Experiment/phase0_deliverables/dev_pilot_snapshot/events/exp4_events.jsonl",
        snap_json,
        "--require-nonempty-graveyard",
    ], cwd=exp4_root)

    # Post-run provenance check (NEVER rewrites EXP4_V1_2_1_FROZEN_PROTOCOL.md or manifest.sha256.json!)
    run_stage1_checks(
        exp4_root=exp4_root,
        cl_theory_root=args.cl_theory_root,
        cl_native_root=args.cl_native_root,
        cl_synth_root=args.cl_synth_root,
        skip_git_head_manifest_check=args.skip_git_head_manifest_check,
        write_audit_json=True,
    )
    print("\nALL G5-0 GATES PASSED!")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"RUNNER_ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
