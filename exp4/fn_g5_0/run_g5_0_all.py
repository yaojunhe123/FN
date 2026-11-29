#!/usr/bin/env python3
import concurrent.futures
import hashlib
import json
import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parent
EXP4 = ROOT.parent
BIN = ROOT / "bin"
BIN.mkdir(parents=True, exist_ok=True)
LEAN_BIN = "/home/yaojunhe/.elan/bin/lean"

def run_step(name, cmd, cwd=EXP4):
    print(f"\n=== [{name}] ===")
    res = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    if res.stdout.strip():
        print(res.stdout.strip())
    if res.stderr.strip():
        print(res.stderr.strip())
    if res.returncode != 0:
        raise RuntimeError(f"Step failed ({res.returncode}): {name}")

# 1. Verify Bare Lean 4.36.0 files
for lf in ["dsl_meta_and_fuel_semantics.lean", "kraft_meta_prefix_free_proof.lean"]:
    run_step(f"Bare Lean: {lf}", [LEAN_BIN, "-DwarningAsError=true", str(EXP4 / "constitution" / lf)])

# 2. Parallel compilation: cleanroom worker ELF + S03 + verification/16-RedTeam (Release & ASan+UBSan) + cold_cli + 20-seed pilot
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
    futs = {pool.submit(subprocess.run, cmd, cwd=str(EXP4), capture_output=True, text=True): name for name, cmd in compile_jobs}
    for fut, name in futs.items():
        r = fut.result()
        if r.returncode != 0:
            print(r.stdout)
            print(r.stderr)
            raise RuntimeError(f"Compile failed: {name}")
print("PARALLEL_COMPILE_OK (6/6 targets)")

# 3. Freeze clean S03_initial (O_0 = empty, uniform w_0=10)
run_step("Freeze S03_initial", [str(BIN / "build_g5_0_s03"), "FN_Exp4_G5_0_Experiment/phase0_deliverables/S03_initial"])

# 4. Run full verification & 16-attack Red-Team suite in BOTH ASan+UBSan and -O3
run_step("Verification & 16-RedTeam (ASan+UBSan)", [str(BIN / "run_g5_0_verification_and_redteam_asan"), str(EXP4), str(BIN / "c0_meta_learner_worker")])
run_step("Verification & 16-RedTeam (-O3)", [str(BIN / "run_g5_0_verification_and_redteam"), str(EXP4), str(BIN / "c0_meta_learner_worker")])

# 5. Run 20-Seed x 6-Arm Dev-Power-120 Pilot & 10k MC Statistical Calibration (persists dev_pilot_snapshot!)
run_step("Dev-Power-120 20-Seed Pilot & Calibration", [str(BIN / "run_g5_pilot_and_power"), str(EXP4), str(BIN / "c0_meta_learner_worker")])

# 6. Run standalone cold disk-only replay CLI on real Pilot dev_pilot_snapshot (requiring non-empty graveyard!)
snap_json = (EXP4 / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables" / "dev_pilot_snapshot" / "snapshot.sha256").read_text().split()[0]
run_step("Cold Disk Replay CLI (Real Pilot Snapshot)", [
    str(BIN / "replay_exp4_cold_cli"),
    "FN_Exp4_G5_0_Experiment/phase0_deliverables/dev_pilot_snapshot/events/exp4_events.jsonl",
    snap_json,
    "--require-nonempty-graveyard",
])

# 7. Generate Frozen Protocol doc, Deliverables Markdown reports, and Constitution Manifest
deliv = EXP4 / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables"
rt_j = json.loads((deliv / "G5_0_VERIFICATION_AND_REDTEAM_REPORT.json").read_text(encoding="utf-8"))
pl_j = json.loads((deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.json").read_text(encoding="utf-8"))

(EXP4 / "EXP4_V1_2_1_FROZEN_PROTOCOL.md").write_text(
    "# FN Exp4 v1.2.1 Execution Protocol (Gate G5-0 Prototype)\n\n"
    "- **Branch / Base**: `exp4-g5-0` from `02c4376567116b48adee6383f82335198675fa2b` (isolated from `main`).\n"
    "- **Formal Blind Run Status**: `NOT_STARTED_AWAITING_APPROVAL`.\n"
    "- **Mandate #3 Shared-Proof Integration Blocker**: `ACTIVE` (Exp4 remains quarantined from `main`).\n"
    "- **C0 Kernel Boundary**: Standalone `-static` ELF inside `CLONE_NEWUSER|CLONE_NEWNS` + `pivot_root`, `/h_syn` RO (`TaskPracticeTrace` only), `/h_val` `ENOENT`, 40-byte `ReplaySummaryWire40` IPC.\n"
    "- **Co-Primary Statistical Design**: Paired-seed (`S=20`) Hall-calibrated Studentized Bootstrap-t (`R=100,000`), FWER `0.01`, co-primary alpha `0.005`, Gate C2 4-hypothesis Holm step-down, SESOI `Delta_Y >= +0.05` & cost ratio `<= 0.85`.\n",
    encoding="utf-8",
)

(deliv / "COLD_START_AND_COW_RECOVERY_REPORT.md").write_text(
    "# Exp4 Cold-Start & POSIX CoW Recovery Report\n\n"
    f"- **POSIX CoW Live Fault-Injection (`F1..F7`)**: `{rt_j['cow_fault_injection_7_of_7']}`\n"
    f"- **Standalone Disk-Only Cold Replay (`replay_exp4_cold_cli`)**: `{rt_j['cold_disk_replay_strict_equals']}`\n"
    f"- **Real Pilot Events / Graveyard Persisted**: `{pl_j['pilot_s0_full_fn_events']}` events / `{pl_j['pilot_s0_full_fn_graveyard']}` graveyard candidates\n"
    f"- **Baseline Snapshot**: `S03_initial` (`learner_organs = 0`) -> `dev_pilot_snapshot`\n",
    encoding="utf-8",
)

mc = pl_j["mc_10k_type1_calibration_S20_alpha005"]
rows = "\n".join(
    f"| `{g['b_aux_ticks']}` | {g['solve_rate']:.4f} | `{g['aux_ticks_spent']}` | `{g['l3_commits']}` | `{g['graveyard_count']}` |"
    for g in pl_j["budget_feasibility_grid"]
)
arm_rows = "\n".join(
    f"| `{a['arm']}` | {a['mean_solve_rate']:.4f} +/- {a['sd_solve_rate']:.4f} | `{a['mean_d_b']:.1f}` | `{a['total_l3_commits_20seeds']}` | `{a['total_graveyard_20seeds']}` |"
    for a in pl_j["dev_20seeds_6arms_locked_3M"]
)
(deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.md").write_text(
    "# Dev-Power-120 Feasibility & 20-Seed Statistical Calibration Report\n\n"
    f"- **Dataset**: `{pl_j['dataset']}` ({pl_j['seeds_executed']} seeds x {pl_j['arms_executed']} arms)\n\n"
    "## Auxiliary Budget Grid (`Structure-only`, Seed 0)\n\n"
    "| `B_aux_ticks` | SolveRate | Aux Ticks Spent | L3 Commits | Graveyard |\n"
    "| --- | --- | --- | --- | --- |\n"
    f"{rows}\n\n"
    "## 20-Seed x 6-Arm Summary (`B_aux = 3,000,000`)\n\n"
    "| Arm | SolveRate (Mean +/- SD) | Mean D_B | L3 Commits (20 seeds) | Graveyard (20 seeds) |\n"
    "| --- | --- | --- | --- | --- |\n"
    f"{arm_rows}\n\n"
    "## 10,000-Trial Finite-Sample Calibration (`S=20`, `alpha=0.005`)\n\n"
    f"- Skewed (`+2.0`) Empirical Type-I Error: `{mc['type1_skewed_plus2']}`\n"
    f"- Normal Empirical Type-I Error: `{mc['type1_normal']}`\n"
    f"- Laplace Empirical Type-I Error: `{mc['type1_laplace']}`\n",
    encoding="utf-8",
)

(deliv / "G5_0_VERIFICATION_AND_REDTEAM_REPORT.md").write_text(
    "# Gate G5-0 Round-2 Verification & 16-Case Red-Team Report\n\n"
    f"- **Formal Blind Run Status**: `{rt_j['formal_blind_run_status']}`\n"
    f"- **OBL-META-01 + Kraft Codec + Native .so Parity**: `{rt_j['obl_meta_01_roundtrip_kraft_and_so_parity']}`\n"
    f"- **C0 40-Byte Wire + Billed Cache (`t1 -> t2`)**: `{rt_j['window_replay_cache_ticks_first_vs_second']}`\n"
    f"- **Bare Lean 4.36.0 5-AST Universal Semiconjugacy**: `{rt_j['bare_lean_5ast_universal_semiconjugacy']}`\n"
    f"- **5-State Execution Causal Surgery**: `{rt_j['causal_5state_execution_divergence']}`\n"
    f"- **POSIX CoW 7/7 + Cold Replay**: `{rt_j['cow_fault_injection_7_of_7']}` / `{rt_j['cold_disk_replay_strict_equals']}`\n"
    f"- **Red-Team Sabotage Suite Caught**: `{rt_j['sabotage_16_of_16_caught']} / 16`\n",
    encoding="utf-8",
)

manifest = {}
for name in [
    "dsl_meta_and_fuel_semantics.lean",
    "kraft_meta_prefix_free_proof.lean",
    "innate_epistemic_ledger.json",
    "protocol_g5_0_locked.json",
]:
    p = EXP4 / "constitution" / name
    manifest[name] = hashlib.sha256(p.read_bytes()).hexdigest()
(EXP4 / "constitution" / "manifest.sha256.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

# 8. Provenance, Cleanroom ELF, Non-Exp4 Diff & IP Audit
run_step("Provenance & IP Audit", ["python3", "fn_g5_0/audit_g5_0_provenance.py"])
print("\nALL G5-0 ROUND-2 GATES PASSED!")
