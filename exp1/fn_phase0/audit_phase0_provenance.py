#!/usr/bin/env python3
"""10-Surface Provenance, Cleanroom Isolation, Held-Out Referee Separation, CoW Fault, Round-2 Regression & IP Audit."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO_ROOT = ROOT.parent
GIT_ROOT = REPO_ROOT.parent if (REPO_ROOT.parent / ".git").exists() else REPO_ROOT
EXP_ROOT = REPO_ROOT / "FN_Experiment"
REFEREE_DIR = REPO_ROOT / "held_out_referee"

SCAN_CODE_DIRS = [ROOT / "include", ROOT / "src"]
CONSTITUTION_DIR = EXP_ROOT / "constitution"

FORBIDDEN_DOMAIN_OR_ALG_TOKENS = [
    r"\bwatermelon\b", r"\bkadane\b", r"\beuclid\b", r"\bquicksort\b",
    r"\bmergesort\b", r"\bbinary_search\b", r"\blower_bound\b", r"\bupper_bound\b",
    r"\bderangement\b", r"\bnim\b", r"\bmax_subarray\b", r"\bprefix_sum\b",
    r"\bfaulhaber\b", r"\bnicomachus\b",
    r"\bbuild_bisect_ast\b", r"\bbuild_floor_block_ast\b", r"\bbuild_mat_pow_ast\b",
    r"166666668", r"500000004", r"333333336", r"250000002", r"750000005",
    r"totalInvMod", r"SingularityCheck", r"quartic_convex", r"held_out_referee",
    r"probe_finite_diff_monotone",
]

FORBIDDEN_IN_CONSTITUTION = [
    r"s04",
    r"totalInvMod",
    r"SingularityCheck",
    r"quartic_convex",
    r"quartic_safe_domain",
    r"held_out_referee",
    r"166666668",
    r"500000004",
    r"turing[-_ ]?complete",
    "\u56fe\u7075\u5b8c\u5907",
]

FORBIDDEN_UNPROVED_CLAIMS = [
    r"turing[-_ ]?complete",
    "\u56fe\u7075\u5b8c\u5907",
]

FORBIDDEN_HARDCODED_HW = [
    r"num_threads\s*=\s*(?:[2-9]|\d{2,})",
    r"blockDim\.x\s*=\s*\d+",
    r"gridDim\.x\s*=\s*\d+",
]

# Hex-escaped so zero proprietary substrings exist inside this file itself
FORBIDDEN_PROPRIETARY_IP_BYTES = [
    b"\x63\x6c\x5f\x75\x6e\x69\x74\x79",
    b"\x63\x6c\x2d\x75\x6e\x69\x74\x79",
    b"\x63\x6c\x75\x6e\x69\x74\x79",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x5f\x6c",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x2d\x6c",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x20\x6c",
    b"\x63\x6c\x5f\x73\x70\x69\x72\x61\x6c",
    b"\x63\x6c\x63\x6f\x6e\x73\x74\x69\x74\x75\x74\x69\x6f\x6e\x61\x6c",
    b"\x63\x6c\x6b\x72\x61\x66\x74\x63\x6f\x64\x65\x63",
    b"\x63\x6c\x66\x69\x78\x74\x75\x72\x65",
    b"\x63\x6c\x5f\x65\x76\x61\x6c\x5f",
    b"\x62\x69\x70\x6f\x6c\x61\x72",
    b"\x62\x65\x6c\x6e\x61\x70",
    b"\x70\x68\x5f\x73\x74\x65\x70",
    b"\x74\x72\x6f\x70\x69\x63\x61\x6c\x5f\x61\x6e\x64",
    b"\x74\x72\x6f\x70\x69\x63\x61\x6c\x5f\x6f\x72",
    b"\x63\x32\x5f\x6e\x65\x67",
    b"\x75\x6e\x69\x74\x79\x70\x61\x67\x65",
    b"\x75\x6e\x69\x74\x79\x72\x65\x66",
    b"\x75\x6e\x69\x74\x79\x6d\x61\x70\x70\x65\x64\x73\x74\x6f\x72\x65",
    b"\x6f\x72\x67\x61\x6e\x6f\x6d\x65\x63\x6f\x77",
    b"\x63\x65\x72\x74\x64\x65\x73\x63\x65\x6e\x74\x72\x79",
    b"\x63\x73\x72\x72\x6f\x77\x64\x65\x73\x63",
    b"\x75\x6e\x72\x65\x73\x6f\x6c\x76\x65\x64\x6f\x62\x73\x74\x72\x75\x63\x74\x69\x6f\x6e\x73",
    b"\x64\x6a\x62\x6e\x63\x6e\x6d",
    "\u4e94\u539f\u8bed".encode("utf-8"),
    "\u77db\u76fe\u4ee3\u6570".encode("utf-8"),
]


def strip_cpp_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def strip_lean_comments(text: str) -> str:
    text = re.sub(r"/-.*?-/", "", text, flags=re.DOTALL)
    text = re.sub(r"--[^\n]*", "", text)
    return text


def scan_files(paths, patterns, stripper=None):
    hits = []
    for p in paths:
        raw = p.read_text(encoding="utf-8", errors="replace")
        text = stripper(raw) if stripper else raw
        for pat in patterns:
            for m in re.finditer(pat, text, re.IGNORECASE | re.MULTILINE):
                line_no = text[: m.start()].count("\n") + 1
                hits.append(f"{p.relative_to(GIT_ROOT).as_posix()}:{line_no}: matched /{pat}/ -> {m.group(0)!r}")
    return hits


def scan_ip_redaction(repo_root: Path):
    hits = []
    checked = 0
    targets = list(repo_root.rglob("*"))
    if GIT_ROOT != repo_root:
        targets.extend(p for p in GIT_ROOT.iterdir() if p.is_file())
    for p in sorted(set(targets)):
        if not p.is_file():
            continue
        rel = p.relative_to(GIT_ROOT).as_posix()
        if (
            rel.startswith(".git/")
            or rel.startswith("fn_phase0/bin/")
            or rel.startswith("exp1/fn_phase0/bin/")
            or p.name in {"verify_coldstart", "replay_cold", "round2_regressions", "learner_sandbox_probe", "c0_kernel_jail_probe", "c0_isolated_learner_worker", "libfn_learner_guard.so"}
        ):
            continue
        if p.name in {"source_and_provenance_audit.json", "SOURCE_AUDIT_REPORT.md"}:
            continue
        checked += 1
        raw_lower = p.read_bytes().lower()
        for tok in FORBIDDEN_PROPRIETARY_IP_BYTES:
            if tok in raw_lower:
                hits.append(f"{rel}: contains forbidden IP token bytes ({len(tok)}B)")
    return checked, hits


def main() -> int:
    code_files = []
    for d in SCAN_CODE_DIRS:
        if d.exists():
            code_files.extend(sorted(p for p in d.rglob("*") if p.suffix in {".h", ".hpp", ".c", ".cpp"}))

    const_files = sorted(
        p for p in CONSTITUTION_DIR.rglob("*")
        if p.is_file() and p.suffix in {".lean", ".json"}
    ) if CONSTITUTION_DIR.exists() else []

    s00_dir = EXP_ROOT / "phase0_deliverables" / "S00_initial"

    surfaces = {}
    s1_hits = scan_files(const_files, FORBIDDEN_IN_CONSTITUTION)
    surfaces["S1_cleanroom_constitution_no_answer_leak"] = {
        "files": len(const_files),
        "violations": s1_hits,
    }

    verifier_names = {
        "verify_phase0_coldstart.cpp",
        "replay_events_cold.cpp",
        "run_round2_counterexample_regressions.cpp",
        "learner_sandbox_probe.cpp",
        "c0_kernel_jail_probe.cpp",
    }
    prod_no_verifier = [p for p in code_files if p.name not in verifier_names]
    surfaces["S2_production_source_code"] = {
        "files": len(prod_no_verifier),
        "violations": scan_files(
            prod_no_verifier,
            FORBIDDEN_DOMAIN_OR_ALG_TOKENS + FORBIDDEN_UNPROVED_CLAIMS + FORBIDDEN_HARDCODED_HW,
            strip_cpp_comments,
        ),
    }

    s3_hits = []
    if (s00_dir / "manifest.json").exists():
        man = json.loads((s00_dir / "manifest.json").read_text(encoding="utf-8"))
        if (man.get("num_organs", -1) != 0 or man.get("num_learner_organs", -1) != 0 or
                man.get("num_laws", -1) != 0 or man.get("num_routes", -1) != 0):
            s3_hits.append(f"S00 manifest non-empty: {man}")
        prov = (s00_dir / "provenance.jsonl").read_text(encoding="utf-8")
        if "quarantined_fixture" in prov or prov.strip() != "":
            s3_hits.append("S00 provenance.jsonl contaminated")
    else:
        s3_hits.append("S00_initial/manifest.json missing")
    surfaces["S3_initial_seed_S00"] = {"files": 2, "violations": s3_hits}

    s4_hits = scan_files(code_files, [r"#\s*include\s*[\"<].*tests_quarantined"], strip_cpp_comments)
    s4_hits += scan_files(prod_no_verifier, [r"quarantined_fixture"], strip_cpp_comments)
    surfaces["S4_fixture_quarantine"] = {"files": len(code_files), "violations": s4_hits}

    lean_files = sorted(CONSTITUTION_DIR.glob("*.lean")) if CONSTITUTION_DIR.exists() else []
    if REFEREE_DIR.exists():
        lean_files.extend(sorted(REFEREE_DIR.glob("*.lean")))
    s5_hits = scan_files(lean_files, [r"^\s*import\s+", r"\bsorry\b", r"\badmit\b"], strip_lean_comments)
    lean_log_path = EXP_ROOT / "phase0_deliverables" / "lean_proof_verification_log.json"
    if lean_log_path.exists():
        if "sorryAx" in lean_log_path.read_text(encoding="utf-8"):
            s5_hits.append("lean_proof_verification_log.json contains sorryAx")
    else:
        s5_hits.append("lean_proof_verification_log.json missing")
    surfaces["S5_bare_lean_purity"] = {"files": len(lean_files), "violations": s5_hits}

    doc_files = list(ROOT.glob("*.py")) + ([REPO_ROOT / "README.md"] if (REPO_ROOT / "README.md").exists() else [])
    if GIT_ROOT != REPO_ROOT and (GIT_ROOT / "README.md").exists():
        doc_files.append(GIT_ROOT / "README.md")
    if (EXP_ROOT / "phase0_deliverables").exists():
        doc_files += list((EXP_ROOT / "phase0_deliverables").glob("*.md"))
    doc_files = [p for p in doc_files if p.name != "audit_phase0_provenance.py"]
    surfaces["S6_unproved_claim_hygiene"] = {
        "files": len(doc_files),
        "violations": scan_files(doc_files, FORBIDDEN_UNPROVED_CLAIMS),
    }

    surfaces["S7_hardware_abstraction"] = {
        "files": len(code_files),
        "violations": scan_files(code_files, FORBIDDEN_HARDCODED_HW, strip_cpp_comments),
    }

    s8_hits = []
    cs_json = EXP_ROOT / "phase0_deliverables" / "cold_start_recovery_report.json"
    er_json = EXP_ROOT / "phase0_deliverables" / "event_replay_report.json"
    if cs_json.exists():
        cs = json.loads(cs_json.read_text(encoding="utf-8"))
        if not cs.get("overall_pass", False):
            s8_hits.append("cold_start_recovery_report overall_pass is False")
    else:
        s8_hits.append("cold_start_recovery_report.json missing")
    if er_json.exists():
        er = json.loads(er_json.read_text(encoding="utf-8"))
        if not er.get("independent_cold_process_disk_only", False) or not er.get("all_events_replayed", False):
            s8_hits.append("event_replay_report not cold disk-only pass")
    else:
        s8_hits.append("event_replay_report.json missing")
    surfaces["S8_cold_replay_and_writeonce"] = {"files": 2, "violations": s8_hits}

    s9_count, s9_hits = scan_ip_redaction(REPO_ROOT)
    surfaces["S9_proprietary_ip_redaction"] = {"files": s9_count, "violations": s9_hits}

    s10_hits = []
    cf_json = EXP_ROOT / "phase0_deliverables" / "cow_fault_injection_report.json"
    ce_json = EXP_ROOT / "phase0_deliverables" / "round2_counterexample_regression_report.json"
    env_json = CONSTITUTION_DIR / "environment_manifest.json"
    ref_man = REFEREE_DIR / "referee_manifest.json"
    if cf_json.exists():
        cf = json.loads(cf_json.read_text(encoding="utf-8"))
        if not cf.get("overall_pass", False) or len(cf.get("tests", [])) < 7:
            s10_hits.append("cow_fault_injection_report failed or < 7 tests")
    else:
        s10_hits.append("cow_fault_injection_report.json missing")
    if ce_json.exists():
        ce = json.loads(ce_json.read_text(encoding="utf-8"))
        if not ce.get("all_counterexamples_passed", False) or len(ce.get("regressions", [])) < 19:
            s10_hits.append("round2_counterexample_regression_report failed or < 19 tests")
    else:
        s10_hits.append("round2_counterexample_regression_report.json missing")
    if not (REFEREE_DIR / "referee_task_theorems.lean").exists() or not (REFEREE_DIR / "task_domain_specs.json").exists():
        s10_hits.append("held_out_referee isolation files missing")
    if not env_json.exists() or not ref_man.exists():
        s10_hits.append("environment_manifest.json or referee_manifest.json missing")
    surfaces["S10_held_out_referee_cow_faults_and_r2_regressions"] = {"files": 6, "violations": s10_hits}

    total_violations = sum(len(v["violations"]) for v in surfaces.values())
    out = {
        "schema_version": "FN-v2.3-Final-Phase0-Round2-Remediated",
        "total_violations": total_violations,
        "surfaces": surfaces,
    }
    out_dir = EXP_ROOT / "phase0_deliverables"
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "source_and_provenance_audit.json").write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")

    md_lines = [
        "# Phase 0 Ten-Surface Provenance, Cleanroom Isolation, CoW Fault, Round-2 Regression & IP Audit Report\n",
        f"- **Total Violations**: `{total_violations}`\n",
        "| Surface | Status | Files Checked | Violations |",
        "| :--- | :---: | :---: | :---: |",
    ]
    for name, info in surfaces.items():
        st = "PASS" if len(info["violations"]) == 0 else "FAIL"
        md_lines.append(f"| `{name}` | **{st}** | {info['files']} | {len(info['violations'])} |")
    if total_violations > 0:
        md_lines.append("\n## Violations Detail")
        for name, info in surfaces.items():
            for v in info["violations"]:
                md_lines.append(f"- `{name}`: {v}")
    (out_dir / "SOURCE_AUDIT_REPORT.md").write_text("\n".join(md_lines) + "\n", encoding="utf-8")

    print(f"TEN_SURFACE_PROVENANCE_AND_IP_AUDIT: total_violations={total_violations}")
    for k, v in surfaces.items():
        print(f"  - {k}: files={v['files']} violations={len(v['violations'])}")
    return 1 if total_violations > 0 else 0


if __name__ == "__main__":
    sys.exit(main())
