#!/usr/bin/env python3
"""FN-PhysX v2.1 (exp3) — Shared-Kernel Tri-Domain Phase 0 Builder, Cold-Start & Sabotage Verifier."""
import concurrent.futures, hashlib, json, shutil, subprocess, sys, time
from pathlib import Path

FN_DIR = Path(__file__).resolve().parent
REPO_ROOT = FN_DIR.parent
GIT_ROOT = REPO_ROOT.parent
EXP_ROOT = REPO_ROOT / "FN_TriDomain_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
DELIV_DIR = EXP_ROOT / "phase0_deliverables"
LEAN_BIN = shutil.which("lean") or str(Path.home() / ".elan" / "bin" / "lean")

def run_cmd(cmd, desc, cwd=REPO_ROOT):
    t0 = time.monotonic()
    print(f"\n=== [{desc}] ===")
    res = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    dt = (time.monotonic() - t0) * 1000.0
    if res.stdout: print(res.stdout.rstrip())
    if res.stderr: print(res.stderr.rstrip(), file=sys.stderr)
    if res.returncode != 0:
        raise RuntimeError(f"Step failed ({desc}) exit={res.returncode}")
    print(f"OK ({dt:.1f} ms)")
    return res.stdout, dt

def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def main() -> int:
    (FN_DIR / "bin").mkdir(parents=True, exist_ok=True)
    DELIV_DIR.mkdir(parents=True, exist_ok=True)

    shared_bin = GIT_ROOT / "shared_kernel" / "bin"
    shared_bin.mkdir(parents=True, exist_ok=True)
    run_cmd([
        "g++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror",
        str(GIT_ROOT / "shared_kernel/src/replay_state_cli.cpp"),
        "-o", str(shared_bin / "replay_state_cli")
    ], "Compile shared_kernel/bin/replay_state_cli")

    lean_logs = {}
    for lf in ["cross_domain_polymorphic_and_quotient.lean", "kraft_tridomain_prefix_free_proof.lean"]:
        out, ms = run_cmd([LEAN_BIN, "-DwarningAsError=true", f"FN_TriDomain_Experiment/constitution/{lf}"], f"Bare Lean: {lf}")
        lean_logs[lf] = {"elapsed_ms": round(ms, 2), "axioms_output": out.strip()}
    out_ref, ms_ref = run_cmd([LEAN_BIN, "-DwarningAsError=true", "held_out_referee/referee_task_specs.lean"], "Bare Lean: held_out_referee/referee_task_specs.lean")
    lean_logs["held_out_referee/referee_task_specs.lean"] = {"elapsed_ms": round(ms_ref, 2), "axioms_output": out_ref.strip()}
    (DELIV_DIR / "lean_proof_verification_log.json").write_text(json.dumps(lean_logs, indent=2), encoding="utf-8")

    src_files = sorted(
        list((GIT_ROOT / "shared_kernel/include/fn_shared").glob("*.hpp")) +
        list((FN_DIR / "include").glob("*.hpp")) +
        list((FN_DIR / "forensics_vault").glob("*.hpp")) +
        list((FN_DIR / "src").glob("*.cpp")) +
        list((FN_DIR / "tests_quarantined").glob("*.cpp")) +
        list((REPO_ROOT / "held_out_referee").glob("*")) +
        [CONST_DIR / "cross_domain_polymorphic_and_quotient.lean", CONST_DIR / "kraft_tridomain_prefix_free_proof.lean", CONST_DIR / "grammar.json", CONST_DIR / "protocol_physx_v2_1_exp3.json"]
    )
    manifest = {
        "schema_version": "FN-PhysX-v2.1-Exp3",
        "phase": "Phase_0_Infrastructure_Gate",
        "files": [{"path": p.relative_to(GIT_ROOT).as_posix(), "sha256": sha256_file(p), "bytes": p.stat().st_size} for p in src_files if p.exists()]
    }
    (CONST_DIR / "source_manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    const_entries = sorted(p for p in CONST_DIR.iterdir() if p.is_file() and p.name != "constitution.sha256")
    (CONST_DIR / "constitution.sha256").write_text("\n".join(f"{sha256_file(p)}  {p.name}" for p in const_entries) + "\n", encoding="utf-8")

    asan_bin = "fn_phase0/bin/run_phase0_fixture_asan"
    compile_jobs = [
        (["g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-Wall", "-Wextra", "-Werror", "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp", "-ldl", "-o", asan_bin], "Compile ASan+UBSan"),
        (["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "fn_phase0/src/run_blind_transfer_learner.cpp", "-o", "fn_phase0/bin/run_blind_transfer_learner"], "Compile Isolated -O3: fn_phase0/bin/run_blind_transfer_learner"),
        (["g++", "-static", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "fn_phase0/src/c0_blind_learner_worker.cpp", "-o", "fn_phase0/bin/c0_blind_learner_worker"], "Compile Static Cleanroom ELF: fn_phase0/bin/c0_blind_learner_worker"),
        (["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "fn_phase0/src/build_phase0_s00.cpp", "-ldl", "-o", "fn_phase0/bin/build_phase0_s00"], "Compile -O3: fn_phase0/bin/build_phase0_s00"),
        (["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp", "-ldl", "-o", "fn_phase0/bin/run_phase0_fixture_test"], "Compile -O3: fn_phase0/bin/run_phase0_fixture_test"),
        (["g++", "-std=c++20", "-O3", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", "fn_phase0/src/verify_phase0_coldstart.cpp", "-ldl", "-o", "fn_phase0/bin/verify_phase0_coldstart"], "Compile -O3: fn_phase0/bin/verify_phase0_coldstart"),
    ]
    with concurrent.futures.ThreadPoolExecutor() as pool:
        futs = [pool.submit(run_cmd, cmd, desc) for cmd, desc in compile_jobs]
        for fut in futs:
            fut.result()

    run_cmd(["./fn_phase0/bin/build_phase0_s00", "FN_TriDomain_Experiment"], "Freeze S00_initial")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_TriDomain_Experiment"], "Run Blind Anti-Unifier, Fair 5-Way Isolated Controls & A/B/C/D")
    run_cmd([f"./{asan_bin}", "FN_TriDomain_Experiment"], "Verify Fixture ASan+UBSan")
    (REPO_ROOT / asan_bin).unlink(missing_ok=True)
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_TriDomain_Experiment"], "Regenerate Release Snapshot")
    run_cmd(["./fn_phase0/bin/verify_phase0_coldstart", "FN_TriDomain_Experiment"], "Cold-Start 10-Gate & 10-Attack Sabotage Suite")
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "9-Surface Provenance & IP Audit")
    print("\nEXP3 ALL PHASE 0 + SABOTAGE GATES PASSED.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
