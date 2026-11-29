#!/usr/bin/env python3
"""Unified Phase I Builder, Pre-Run Gate Runner, and Locked Execution Wrapper.
Formal deliverables (`exp1/FN_Experiment/phase1_deliverables`) remain DISABLED unless
`--execute-approved-phase1` is passed explicitly after external pre-run review sign-off.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def run_cmd(cmd, cwd=None, allow_exit_codes=(0,)):
    print(f"[RUN] {' '.join(str(c) for c in cmd)}", flush=True)
    res = subprocess.run(cmd, cwd=cwd)
    if res.returncode not in allow_exit_codes:
        raise RuntimeError(f"Command failed (rc={res.returncode}): {' '.join(str(c) for c in cmd)}")
    return res


def compile_binaries(fn_phase1_dir: Path, build_dir: Path, asan: bool = False):
    sfx = "_asan" if asan else ""
    flags = [
        "-std=c++20",
        "-O1" if asan else "-O3",
        "-Wall",
        "-Wextra",
        "-Werror",
    ]
    if asan:
        flags += ["-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]

    bins = {}
    if not asan:
        worker_out = build_dir / "c0_phase1_learner_worker"
        run_cmd([
            "g++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror", "-static",
            str(fn_phase1_dir / "src" / "c0_phase1_learner_worker.cpp"),
            "-o", str(worker_out),
        ])
        bins["worker"] = worker_out

    targets = [
        ("run_phase1_experiments", fn_phase1_dir / "src" / "run_phase1_experiments.cpp", ["-ldl"]),
        ("verify_phase1_coldstart", fn_phase1_dir / "src" / "verify_phase1_coldstart.cpp", ["-ldl"]),
        ("replay_phase1_cold", fn_phase1_dir / "src" / "replay_phase1_cold.cpp", []),
        ("run_phase1_redteam_regressions", fn_phase1_dir / "tests_quarantined" / "run_phase1_redteam_regressions.cpp", ["-ldl"]),
    ]
    for name, src, extra in targets:
        out_p = build_dir / f"{name}{sfx}"
        run_cmd(["g++", *flags, str(src), *extra, "-o", str(out_p)])
        bins[name] = out_p
    return bins


def verify_bare_lean_contracts(const_dir: Path, referee_dir: Path):
    lean_bin = shutil.which("lean") or str(Path.home() / ".elan" / "bin" / "lean")
    for lean_file in [
        const_dir / "primitive_semantics.lean",
        const_dir / "kraft_prefix_free_proof.lean",
        referee_dir / "phase1_referee_theorems.lean",
    ]:
        run_cmd([lean_bin, "-DwarningAsError=true", str(lean_file)])

    fd, tmp_name = tempfile.mkstemp(prefix=f"fn_p1_preamble_check_{os.getpid()}_", suffix=".lean")
    os.close(fd)
    tmp_pre = Path(tmp_name)
    try:
        tmp_pre.write_text(
            (const_dir / "primitive_semantics.lean").read_text(encoding="utf-8")
            + "\nnamespace FNP1PreCheck\nopen FNConstitutional\n\n"
            + (referee_dir / "phase1_spec_preamble.leanfrag").read_text(encoding="utf-8")
            + "\nend FNP1PreCheck\n",
            encoding="utf-8",
        )
        run_cmd([lean_bin, "-DwarningAsError=true", str(tmp_pre)])
    finally:
        tmp_pre.unlink(missing_ok=True)


def run_frozen_preserving_phase0_audit(fn_phase0_dir: Path, exp_root: Path):
    # `audit_phase0_provenance.py` rewrites Phase 0 deliverable reports; restore exact bytes afterward
    # so `--pre-run-code-check` leaves frozen `exp1/FN_Experiment` bit-identical to baseline.
    frozen_reports = [
        exp_root / "phase0_deliverables" / "SOURCE_AUDIT_REPORT.md",
        exp_root / "phase0_deliverables" / "source_and_provenance_audit.json",
    ]
    snapshots = [(p, p.read_bytes()) for p in frozen_reports if p.exists()]
    try:
        run_cmd([sys.executable, "-B", str(fn_phase0_dir / "audit_phase0_provenance.py")])
    finally:
        for p, raw in snapshots:
            p.write_bytes(raw)


def main() -> int:
    parser = argparse.ArgumentParser(description="FN Phase I Pre-Run Verification & Locked Runner")
    parser.add_argument("--pre-run-code-check", action="store_true",
                        help="Verify Bare Lean, compile -O3 + ASan/UBSan, audit code/ELF, & run pre-run checks")
    parser.add_argument("--execute-approved-phase1", action="store_true",
                        help="Execute formal Phase I experiments (requires prior sign-off)")
    args = parser.parse_args()

    if not args.pre_run_code_check and not args.execute_approved_phase1:
        print(
            "REFUSED: Formal Phase I execution is LOCKED pending external review sign-off.\n"
            "Run `python3 -B fn_phase1/run_phase1_all.py --pre-run-code-check` for pre-run verification.",
            file=sys.stderr,
        )
        return 2

    fn_phase1_dir = Path(__file__).resolve().parent
    exp1_dir = fn_phase1_dir.parent
    fn_phase0_dir = exp1_dir / "fn_phase0"
    exp_root = exp1_dir / "FN_Experiment"
    referee_dir = exp1_dir / "held_out_referee"
    specs_path = referee_dir / "phase1_task_specs.json"
    const_dir = exp_root / "constitution"
    deliv_dir = exp_root / "phase1_deliverables"

    build_dir = Path(tempfile.mkdtemp(prefix=f"fn_p1_build_{os.getpid()}_"))
    try:
        if args.pre_run_code_check:
            if deliv_dir.exists():
                print(f"[FAIL] Pre-run hold violated: {deliv_dir} exists!", file=sys.stderr)
                return 1
            verify_bare_lean_contracts(const_dir, referee_dir)

        bins_opt = compile_binaries(fn_phase1_dir, build_dir, asan=False)
        worker_elf = bins_opt["worker"]

        if args.pre_run_code_check:
            # 1. Phase 0 frozen provenance audit (preserving frozen Phase 0 report bytes) & Phase 1 cleanroom audit
            run_frozen_preserving_phase0_audit(fn_phase0_dir, exp_root)
            run_cmd([
                sys.executable, "-B", str(fn_phase1_dir / "audit_phase1_code_pre_run.py"),
                "--worker-elf", str(worker_elf),
            ])

            # 2. -O3 verified binaries: dry-run gate, refusal lock, selftest, 10-gate+7-fault coldstart, replay, RT1-01..16
            run_cmd([
                str(bins_opt["run_phase1_experiments"]), "--dry-run-gate-check",
                "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
            ])
            run_cmd(
                [
                    str(bins_opt["run_phase1_experiments"]),
                    "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
                ],
                allow_exit_codes=(2,),
            )
            run_cmd([
                str(bins_opt["run_phase1_experiments"]), "--selftest-authority-and-jail-tmp",
                "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
            ])
            run_cmd([
                str(bins_opt["verify_phase1_coldstart"]), "--pre-run-selfcheck",
                str(exp_root), str(specs_path), str(worker_elf),
            ])
            run_cmd([
                str(bins_opt["replay_phase1_cold"]), "--pre-run-selfcheck",
                str(exp_root), str(specs_path),
            ])
            run_cmd([
                str(bins_opt["run_phase1_redteam_regressions"]),
                "--exp-root", str(exp_root), "--specs", str(specs_path),
            ])

            # 3. ASan + UBSan builds & checks
            bins_asan = compile_binaries(fn_phase1_dir, build_dir, asan=True)
            run_cmd([
                str(bins_asan["run_phase1_experiments"]), "--dry-run-gate-check",
                "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
            ])
            run_cmd([
                str(bins_asan["run_phase1_experiments"]), "--selftest-authority-and-jail-tmp",
                "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
            ])
            run_cmd([
                str(bins_asan["verify_phase1_coldstart"]), "--pre-run-selfcheck",
                str(exp_root), str(specs_path), str(worker_elf),
            ])
            run_cmd([
                str(bins_asan["replay_phase1_cold"]), "--pre-run-selfcheck",
                str(exp_root), str(specs_path),
            ])
            run_cmd([
                str(bins_asan["run_phase1_redteam_regressions"]),
                "--exp-root", str(exp_root), "--specs", str(specs_path),
            ])

            if deliv_dir.exists():
                print(f"[FAIL] Pre-run hold violated: {deliv_dir} created during check!", file=sys.stderr)
                return 1

            print("PHASE1_PRE_RUN_SUITE: FULL_PASS", flush=True)
            return 0

        # Formal Approved Execution (`--execute-approved-phase1`)
        run_cmd([
            str(bins_opt["run_phase1_experiments"]), "--execute-approved-phase1",
            "--exp-root", str(exp_root), "--specs", str(specs_path), "--worker-elf", str(worker_elf),
        ])
        for stg in ["S00B_warmup", "S01_empirical", "S02_abstract", "S03_reorganized", "S04_continual"]:
            run_cmd([
                str(bins_opt["verify_phase1_coldstart"]),
                str(deliv_dir / stg), str(specs_path), str(const_dir), str(worker_elf),
            ])
        run_cmd([
            str(bins_opt["replay_phase1_cold"]),
            str(exp_root / "phase0_deliverables" / "S00_initial" / "genome.fngenome"),
            str(deliv_dir / "S04_continual" / "events"),
            str(specs_path),
            str(deliv_dir),
        ])
        print("PHASE1_APPROVED_EXECUTION_AND_COLD_VERIFY: FULL_PASS", flush=True)
        return 0
    finally:
        shutil.rmtree(build_dir, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
