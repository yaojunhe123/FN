#!/usr/bin/env python3
"""FN v2.3-Final Phase I Pre-Run Code Validation & Approved Execution Wrapper.

Default (`--pre-run-code-check`):
  1. Verifies Bare Lean 4.36.0 (`-DwarningAsError=true`) across constitution & Phase I held-out referee files.
  2. Compiles all Phase I binaries into temporary `/tmp/fn_phase1_precheck_bin` under `-O3 -Wall -Wextra -Werror`,
     static `-static` for `c0_phase1_learner_worker`, and `-fsanitize=address,undefined` for runtime safety.
  3. Runs `audit_phase1_code_pre_run.py` (cleanroom source scan + compiled ELF byte audit + IP/CRLF check + zero deliverables check).
  4. Runs `--dry-run-gate-check`, `--selftest-authority-and-jail-tmp` (Release & ASan+UBSan), cold `--pre-run-selfcheck`,
     and verifies refusal without `--execute-approved-phase1`.
  5. Deletes `/tmp/fn_phase1_precheck_bin` cleanly and asserts `FN_Experiment/phase1_deliverables` DOES NOT EXIST.

Formal Phase I training runs ONLY if `--execute-approved-phase1` is passed explicitly.
"""
import shutil
import subprocess
import sys
import time
from pathlib import Path

FN1_DIR = Path(__file__).resolve().parent
REPO_EXP1 = FN1_DIR.parent
EXP_ROOT = REPO_EXP1 / "FN_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
REFEREE_DIR = REPO_EXP1 / "held_out_referee"
LEAN_BIN = shutil.which("lean") or str(Path.home() / ".elan" / "bin" / "lean")


def run_cmd(cmd, desc, allow_exit_codes=(0,)):
    t0 = time.monotonic()
    print(f"\n=== [{desc}] ===")
    print("CMD:", " ".join(str(x) for x in cmd))
    res = subprocess.run(cmd, cwd=str(REPO_EXP1), capture_output=True, text=True)
    dt = (time.monotonic() - t0) * 1000.0
    if res.stdout:
        print(res.stdout.rstrip())
    if res.stderr:
        print(res.stderr.rstrip(), file=sys.stderr)
    if res.returncode not in allow_exit_codes:
        raise RuntimeError(f"Step failed ({desc}) exit={res.returncode}")
    print(f"OK ({dt:.1f} ms)")
    return res


def run_pre_run_code_check() -> int:
    tmp_bin = Path("/tmp/fn_phase1_precheck_bin")
    shutil.rmtree(tmp_bin, ignore_errors=True)
    tmp_bin.mkdir(parents=True, exist_ok=True)
    try:
        # 1. Bare Lean 4.36.0 checks on constitution & Phase I referee files
        run_cmd([LEAN_BIN, "-DwarningAsError=true", str(CONST_DIR / "primitive_semantics.lean")],
                "Bare Lean 4.36.0: primitive_semantics.lean")
        run_cmd([LEAN_BIN, "-DwarningAsError=true", str(CONST_DIR / "kraft_prefix_free_proof.lean")],
                "Bare Lean 4.36.0: kraft_prefix_free_proof.lean")
        run_cmd([LEAN_BIN, "-DwarningAsError=true", str(REFEREE_DIR / "phase1_referee_theorems.lean")],
                "Bare Lean 4.36.0: phase1_referee_theorems.lean")

        tmp_pre = Path("/tmp/fn_p1_preamble_check.lean")
        tmp_pre.write_text(
            (CONST_DIR / "primitive_semantics.lean").read_text(encoding="utf-8")
            + "\nnamespace FNP1PreCheck\nopen FNConstitutional\n\n"
            + (REFEREE_DIR / "phase1_spec_preamble.leanfrag").read_text(encoding="utf-8")
            + "\nend FNP1PreCheck\n",
            encoding="utf-8",
        )
        try:
            run_cmd([LEAN_BIN, "-DwarningAsError=true", str(tmp_pre)],
                    "Bare Lean 4.36.0: phase1_spec_preamble.leanfrag")
        finally:
            tmp_pre.unlink(missing_ok=True)

        # 2. Compile Cleanroom Static Worker + Orchestrator + Cold Verifiers (-Wall -Wextra -Werror)
        worker_elf = tmp_bin / "c0_phase1_learner_worker"
        orch_bin = tmp_bin / "run_phase1_experiments"
        orch_asan = tmp_bin / "run_phase1_experiments_asan"
        replay_bin = tmp_bin / "replay_phase1_cold"
        verify_bin = tmp_bin / "verify_phase1_coldstart"

        run_cmd([
            "g++", "-std=c++20", "-O3", "-static", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
            "fn_phase1/src/c0_phase1_learner_worker.cpp", "-o", str(worker_elf)
        ], "Compile Static Cleanroom Worker ELF")

        for out_p, src_rel in [
            (orch_bin, "fn_phase1/src/run_phase1_experiments.cpp"),
            (replay_bin, "fn_phase1/src/replay_phase1_cold.cpp"),
            (verify_bin, "fn_phase1/src/verify_phase1_coldstart.cpp"),
        ]:
            run_cmd([
                "g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
                src_rel, "-ldl", "-o", str(out_p)
            ], f"Compile -O3 -Werror: {src_rel}")

        run_cmd([
            "g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
            "-Wall", "-Wextra", "-Werror",
            "fn_phase1/src/run_phase1_experiments.cpp", "-ldl", "-o", str(orch_asan)
        ], "Compile ASan+UBSan Phase I Orchestrator")

        # 3. Cleanroom Source + Compiled Static ELF + IP Audit
        run_cmd([
            "python3", "-B", "fn_phase1/audit_phase1_code_pre_run.py", "--worker-elf", str(worker_elf)
        ], "Pre-Run Cleanroom, Static ELF & IP Audit")

        # 4. Pre-Run Hold Gate, Refusal Check, Cold Binary Smoke & Authority/Jail Self-Test
        specs_arg = str(REFEREE_DIR / "phase1_task_specs.json")
        run_cmd([str(orch_bin), "--dry-run-gate-check", "--exp-root", "FN_Experiment",
                 "--specs", specs_arg, "--worker-elf", str(worker_elf)],
                "Dry-Run Pre-Run Gate Check")

        run_cmd([str(orch_bin), "--exp-root", "FN_Experiment", "--specs", specs_arg,
                 "--worker-elf", str(worker_elf)],
                "Verify Execution Lock Refusal Without --execute-approved-phase1", allow_exit_codes=(2,))

        run_cmd([str(orch_bin), "--selftest-authority-and-jail-tmp", "--exp-root", "FN_Experiment",
                 "--specs", specs_arg, "--worker-elf", str(worker_elf)],
                "Release Authority + C0 Jail Worker Selftest (/tmp only)")

        run_cmd([str(orch_asan), "--selftest-authority-and-jail-tmp", "--exp-root", "FN_Experiment",
                 "--specs", specs_arg, "--worker-elf", str(worker_elf)],
                "ASan+UBSan Authority + C0 Jail Worker Selftest (/tmp only)")

        run_cmd([str(replay_bin), "--pre-run-selfcheck"], "Cold Event Replay Binary Self-Check")
        run_cmd([str(verify_bin), "--pre-run-selfcheck"], "Cold-Start Verifier Binary Self-Check")

        if (EXP_ROOT / "phase1_deliverables").exists():
            raise RuntimeError("PRE_RUN_VIOLATION: phase1_deliverables was created during pre-run check!")

        print("\nPHASE1_PRE_RUN_CODE_VERIFICATION: FULL_PASS (0 deliverables generated; waiting for review sign-off)")
        return 0
    finally:
        shutil.rmtree(tmp_bin, ignore_errors=True)


def main() -> int:
    if "--execute-approved-phase1" in sys.argv[1:]:
        bin_dir = Path("/tmp/fn_phase1_approved_bin")
        bin_dir.mkdir(parents=True, exist_ok=True)
        worker_elf = bin_dir / "c0_phase1_learner_worker"
        orch_bin = bin_dir / "run_phase1_experiments"
        replay_bin = bin_dir / "replay_phase1_cold"
        verify_bin = bin_dir / "verify_phase1_coldstart"
        run_cmd(["g++", "-std=c++20", "-O3", "-static", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
                 "fn_phase1/src/c0_phase1_learner_worker.cpp", "-o", str(worker_elf)], "Build Static Worker")
        run_cmd(["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
                 "fn_phase1/src/run_phase1_experiments.cpp", "-ldl", "-o", str(orch_bin)], "Build Orchestrator")
        run_cmd(["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
                 "fn_phase1/src/replay_phase1_cold.cpp", "-ldl", "-o", str(replay_bin)], "Build Replay")
        run_cmd(["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror",
                 "fn_phase1/src/verify_phase1_coldstart.cpp", "-ldl", "-o", str(verify_bin)], "Build Cold Verifier")
        specs_arg = str(REFEREE_DIR / "phase1_task_specs.json")
        run_cmd([str(orch_bin), "--execute-approved-phase1", "--exp-root", "FN_Experiment",
                 "--specs", specs_arg, "--worker-elf", str(worker_elf)], "Run Approved Phase I Experiments")
        run_cmd([str(replay_bin), "FN_Experiment", specs_arg], "Cold Event Replay Phase I")
        run_cmd([str(verify_bin), "FN_Experiment", specs_arg], "Cold-Start Verify Phase I")
        return 0

    return run_pre_run_code_check()


if __name__ == "__main__":
    sys.exit(main())
