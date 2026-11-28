#!/usr/bin/env python3
import hashlib, json, shutil, subprocess, sys, time
from pathlib import Path

FN_DIR = Path(__file__).resolve().parent
REPO_ROOT = FN_DIR.parent
EXP_ROOT = REPO_ROOT / "FN_TriDomain_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
DELIV_DIR = EXP_ROOT / "phase0_deliverables"
LEAN_BIN = shutil.which("lean") or str(Path.home() / ".elan" / "bin" / "lean")

def run_cmd(cmd, desc):
    t0 = time.monotonic()
    print(f"\n=== [{desc}] ===")
    res = subprocess.run(cmd, cwd=str(REPO_ROOT), capture_output=True, text=True)
    if res.stdout: print(res.stdout.rstrip())
    if res.stderr: print(res.stderr.rstrip(), file=sys.stderr)
    if res.returncode != 0: raise RuntimeError(f"Step failed ({desc}) rc={res.returncode}")
    print(f"OK ({(time.monotonic()-t0)*1000.0:.1f} ms)")
    return res.stdout

def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""): h.update(chunk)
    return h.hexdigest()

def main() -> int:
    (FN_DIR / "bin").mkdir(parents=True, exist_ok=True)
    DELIV_DIR.mkdir(parents=True, exist_ok=True)
    lean_logs = {}
    for lf in ["cross_domain_polymorphic_and_quotient.lean", "kraft_tridomain_prefix_free_proof.lean"]:
        out = run_cmd([LEAN_BIN, "-DwarningAsError=true", str(Path("FN_TriDomain_Experiment") / "constitution" / lf)], f"Bare Lean 4.36: {lf}")
        lean_logs[lf] = {"axioms_output": out.strip()}
    (DELIV_DIR / "lean_proof_verification_log.json").write_text(json.dumps(lean_logs, indent=2), encoding="utf-8")

    src_files = sorted(p for p in [*(FN_DIR/"include").glob("*.hpp"), *(FN_DIR/"src").glob("*.cpp"), *(FN_DIR/"tests_quarantined").glob("*.cpp"),
                                   CONST_DIR/"cross_domain_polymorphic_and_quotient.lean", CONST_DIR/"kraft_tridomain_prefix_free_proof.lean",
                                   CONST_DIR/"grammar.json", CONST_DIR/"protocol_physx_v2_1_exp3.json"] if p.exists())
    manifest = {"schema_version": "FN-PhysX-v2.1-Exp3", "files": [{"path": p.relative_to(REPO_ROOT).as_posix(), "sha256": sha256_file(p), "bytes": p.stat().st_size} for p in src_files]}
    (CONST_DIR / "source_manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    const_entries = sorted(p for p in CONST_DIR.iterdir() if p.is_file() and p.name != "constitution.sha256")
    (CONST_DIR / "constitution.sha256").write_text("\n".join(f"{sha256_file(p)}  {p.name}" for p in const_entries) + "\n", encoding="utf-8")

    run_cmd(["g++", "-std=c++20", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-Wall", "-Wextra", "-Werror",
             "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp", "-ldl", "-o", "fn_phase0/bin/run_phase0_fixture_asan"], "Compile ASan+UBSan Fixture")
    for b, s in [("fn_phase0/bin/build_phase0_s00", "fn_phase0/src/build_phase0_s00.cpp"),
                 ("fn_phase0/bin/run_phase0_fixture_test", "fn_phase0/tests_quarantined/run_phase0_fixture_test.cpp"),
                 ("fn_phase0/bin/verify_phase0_coldstart", "fn_phase0/src/verify_phase0_coldstart.cpp")]:
        run_cmd(["g++", "-std=c++20", "-O3", "-g0", "-mavx2", "-mfma", "-Wall", "-Wextra", "-Werror", s, "-ldl", "-o", b], f"Compile -O3: {b}")

    run_cmd(["./fn_phase0/bin/build_phase0_s00", "FN_TriDomain_Experiment"], "Freeze S00_initial")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_TriDomain_Experiment"], "Run Exp3 Blind Bank + Snapshot A->B->C->D")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_asan", "FN_TriDomain_Experiment"], "Verify under ASan+UBSan")
    run_cmd(["./fn_phase0/bin/run_phase0_fixture_test", "FN_TriDomain_Experiment"], "Regenerate Release Snapshot")
    run_cmd(["./fn_phase0/bin/verify_phase0_coldstart", "FN_TriDomain_Experiment"], "10-Gate Cold-Start Verifier")
    run_cmd(["python3", "fn_phase0/audit_phase0_provenance.py"], "9-Surface Provenance & IP-Redaction Audit")
    print("\nEXP3 PHASE 0 + CROSS-DOMAIN GATES PASSED.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
