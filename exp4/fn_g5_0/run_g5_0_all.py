#!/usr/bin/env python3
import concurrent.futures
import pathlib
import subprocess
import sys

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

# 2. Parallel compilation: worker ELF + S03 + verification/redteam (Release & ASan+UBSan) + cold_cli + pilot
compile_jobs = [
    ("worker", ["g++", "-std=c++20", "-O3", "-static", "-Wall", "-Wextra", "-Werror",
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
                   "fn_g5_0/src/run_g5_pilot_and_power.cpp", "-o", "fn_g5_0/bin/run_g5_pilot_and_power"]),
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

# 3. Freeze clean S03_initial (O_0 = empty)
run_step("Freeze S03_initial", [str(BIN / "build_g5_0_s03"), "FN_Exp4_G5_0_Experiment/phase0_deliverables/S03_initial"])

# 4. Run full verification & 12-attack Red-Team suite in BOTH ASan+UBSan and -O3
run_step("Verification & 12-RedTeam (ASan+UBSan)", [str(BIN / "run_g5_0_verification_and_redteam_asan"), str(EXP4), str(BIN / "c0_meta_learner_worker")])
run_step("Verification & 12-RedTeam (-O3)", [str(BIN / "run_g5_0_verification_and_redteam"), str(EXP4), str(BIN / "c0_meta_learner_worker")])

# 5. Run standalone cold disk-only replay CLI on dev_pilot_snapshot
snap_json = (EXP4 / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables" / "dev_pilot_snapshot" / "snapshot.sha256").read_text().split()[0]
run_step("Cold Disk Replay CLI", [
    str(BIN / "replay_exp4_cold_cli"),
    "FN_Exp4_G5_0_Experiment/phase0_deliverables/dev_pilot_snapshot/events/exp4_events.jsonl",
    snap_json,
])

# 6. Run Dev-Power-120 Pilot & Budget/Statistical Calibration (ZERO formal blind run!)
run_step("Dev-Power-120 Pilot & Calibration", [str(BIN / "run_g5_pilot_and_power"), str(EXP4)])


# 6b. Generate Frozen Protocol doc, Deliverables Markdown reports, and Constitution Manifest (before provenance audit)
import hashlib, json

deliv = EXP4 / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables"
rt_j = json.loads((deliv / "G5_0_VERIFICATION_AND_REDTEAM_REPORT.json").read_text(encoding="utf-8"))
pl_j = json.loads((deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.json").read_text(encoding="utf-8"))

(EXP4 / "EXP4_V1_2_1_FROZEN_PROTOCOL.md").write_text(
    "# FN Exp4 v1.2.1 Execution Protocol (Gate G5-0 Prototype)\n\n"
    "- **Branch / Base**: `exp4-g5-0` from `02c4376567116b48adee6383f82335198675fa2b` (isolated from `main`).\n"
    "- **Formal Blind Run Status**: `NOT_STARTED_AWAITING_APPROVAL`.\n"
    "- **Mandate #3 Integration Blocker**: `ACTIVE` (awaiting `exp1..exp3` shared proof `P0` sign-off prior to any merge into `main`).\n"
    "- **Scale**: `24` continual families (600 tasks across `M1..M5`) + `6` sealed families (`150` retrospective tasks) x `20` seeds x `6` arms (`Frozen`, `Library-only`, `Structure-only`, `Full_FN`, `Bandit-L1`, `WakeSleep-LibRec`).\n"
    "- **Closed P0 Contracts**:\n"
    "  1. `(K, A, H)` C0 `memfd_create + fexecve + FD 3/4 + pivot_root` isolation + `WindowReplayReferee` 40-byte little-endian IPC wire + `14:6` deterministic window split.\n"
    "  2. Multi-frame ancestor-bounded `FuelStack`, per-node loop billing (`AstConstruct`, `AstSplice`, `AntiUnifyRaw`), Bare Lean `4.36.0` `OBL-META-01` & nested fuel proofs, plus `Phi_0` unbiased size-ordered enumerator starting from `O_0 = empty`.\n"
    "  3. Strict censored penalty `D_i^(B)` + dual deterministic (`L_alg`) and physical (`L_phys`) ledgers.\n"
    "  4. Five-state causal reconstruction (`S_00, S_10, S_01_Flat, S_01, S_11`), `Clean Transplant (0 K-organs)`, `Parent Ablation` (16 substreams/seed), and `Studentized Bootstrap-t` (`99.5%` / `99.75%` Holm `C2` CIs + separate `99.0%` TOST + zero-variance guards).\n",
    encoding="utf-8",
)

(deliv / "G5_0_REDTEAM_AND_ISOLATION_REPORT.md").write_text(
    "# Exp4 Gate G5-0 Red-Team & Isolation Report\n\n"
    f"- **Formal Blind Run Status**: `{rt_j['formal_blind_run_status']}`\n"
    f"- **Mandate #3 Blocker**: `{rt_j['mandate3_shared_proof_p0_blocker']}`\n"
    f"- **`OBL-META-01` & `.so` Parity**: `{rt_j['obl_meta_01_roundtrip_and_so_parity']}`\n"
    f"- **Nested `FuelStack` Grandchild Cap**: `{rt_j['nested_fuelstack_grandchild_cap']}`\n"
    f"- **Isolated `C0` Worker + 40-Byte Wire**: `{rt_j['c0_isolated_worker_40byte_wire_ipc']}`\n"
    f"- **Billed Baseline Cache (`H_val` Ticks Call1 vs Call2)**: `{rt_j['window_replay_cache_ticks_first_vs_second']}`\n"
    f"- **Max Task Ref Nodes Across 36 Families**: `{rt_j['max_ref_ast_nodes']}` (`<= 48 < 64`)\n"
    f"- **Sealed Non-Pass-Through Audit**: `{rt_j['sealed_direct_hits_out_of_150']}/150` hits (`0` learner runs)\n"
    f"- **Genuine `Phi_0` Dev Window (`O_0 = empty`)**: considered=`{rt_j['phi0_dev_window_considered']}`, commits=`{rt_j['phi0_dev_window_commits']}`, graveyard=`{rt_j['phi0_dev_graveyard_count']}`\n"
    f"- **Red-Team Sabotage Suite**: **`{rt_j['sabotage_12_of_12_caught']}/12 CAUGHT`**\n",
    encoding="utf-8",
)

(deliv / "COLD_START_AND_COW_RECOVERY_REPORT.md").write_text(
    "# Exp4 Cold-Start & POSIX CoW Recovery Report\n\n"
    f"- **POSIX CoW Live Fault-Injection (`F1..F7`)**: `{rt_j['cow_fault_injection_7_of_7']}`\n"
    f"- **Standalone Disk-Only Cold Replay (`replay_exp4_cold_cli`)**: `{rt_j['cold_disk_replay_strict_equals']}`\n"
    f"- **Baseline Snapshot**: `S03_initial` (`learner_organs = 0`) -> `dev_pilot_snapshot`\n",
    encoding="utf-8",
)

mc = pl_j["skewed_mc_calibration_S20_alpha005"]
rows = "\n".join(
    f"| `{g['b_aux_ticks']}` | {g['solve_rate']:.4f} | `{g['aux_ticks_spent']}` | `{g['l3_commits']}` |"
    for g in pl_j["budget_feasibility_grid"]
)
arm_rows = "\n".join(
    f"| `{a['arm']}` | {a['solve_rate']:.4f} | {a['mean_d_b']:.1f} | `{a['actual_ticks']}` | `{a['aux_ticks']}` | {a['cpu_ms']:.3f} |"
    for a in pl_j["dev_6arms_locked_3M"]
)
(deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.md").write_text(
    "# Exp4 Dev-Power-120 Pilot & Skewed Monte Carlo Calibration Report\n\n"
    "## 1. Window Auxiliary Budget Feasibility (`Structure-only`, Dev-Power-120)\n\n"
    "| `B_aux_ticks` | Solve Rate | Aux Ticks Spent | `L3` Commits |\n"
    "| :---: | :---: | :---: | :---: |\n"
    f"{rows}\n\n"
    "## 2. Six-Arm Dual-Ledger Sanity on `Dev-Power-120` (`B_aux = 3,000,000` ticks)\n\n"
    "| Arm | Solve Rate | Mean `D_B` | Actual VM Ticks | Aux Ticks | CPU (ms) |\n"
    "| :--- | :---: | :---: | :---: | :---: | :---: |\n"
    f"{arm_rows}\n\n"
    "## 3. Skewed Bounded Null (`skew = +2.0`, `S=20`, `alpha=0.005`) Monte Carlo Calibration\n\n"
    f"- **MC Trials**: `{mc['mc_trials']}`\n"
    f"- **Empirical Two-Sided Type-I Error**: `{mc['empirical_type1_error_under_skew2']:.4f}`\n"
    f"- **Power vs Zero (`delta=+0.09`)**: `{mc['empirical_power_vs_zero_at_delta09']:.4f}`\n"
    f"- **Power vs SESOI (`delta=+0.05`, `delta_true=+0.09`)**: `{mc['empirical_power_vs_sesoi05_at_delta09']:.4f}`\n",
    encoding="utf-8",
)

# Constitution source manifest & hash
manifest_files = []
for p in sorted(EXP4.rglob("*")):
    if not p.is_file():
        continue
    rel = p.relative_to(EXP4).as_posix()
    if any(seg in rel for seg in ["bin/", "_work_tmp/", "source_manifest.json", "constitution.sha256", "__pycache__"]):
        continue
    if p.suffix in {".hpp", ".cpp", ".lean", ".json", ".py"} and (
        rel.startswith("constitution/") or rel.startswith("fn_g5_0/")
    ):
        digest = hashlib.sha256(p.read_bytes()).hexdigest()
        manifest_files.append({"path": rel, "sha256": digest, "bytes": p.stat().st_size})

man_path = EXP4 / "constitution" / "source_manifest.json"
man_path.write_text(json.dumps({"schema_version": "FN-Exp4-G5-0-Manifest", "files": manifest_files}, indent=2) + "\n", encoding="utf-8")
csha = hashlib.sha256(man_path.read_bytes()).hexdigest()
(EXP4 / "constitution" / "constitution.sha256").write_text(f"{csha}  source_manifest.json\n", encoding="utf-8")

# 7. Run 10-surface & worker-ELF cleanroom audit
run_step("G5-0 Provenance & IP Audit", ["python3", "fn_g5_0/audit_g5_0_provenance.py"])

print("\nEXP4_G5_0_ALL_GATES_PASSED_OK")
