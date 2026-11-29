#!/usr/bin/env python3
"""Phase I Pre-Run Cleanroom Code, Static Worker ELF, Bare Lean, Frozen-Baseline & IP Redaction Audit.
Does NOT mutate FN_Experiment/phase0_deliverables/ and asserts phase1_deliverables/ does NOT exist."""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO_EXP1 = ROOT.parent
GIT_ROOT = REPO_EXP1.parent if (REPO_EXP1.parent / ".git").exists() else REPO_EXP1
EXP_ROOT = REPO_EXP1 / "FN_Experiment"
CONST_DIR = EXP_ROOT / "constitution"
REFEREE_DIR = REPO_EXP1 / "held_out_referee"

# Exact frozen SHA-256 values of Phase 0 deliverables & constitution (commit 2cb471c)
FROZEN_SHA256_CHECKS = {
    "FN_Experiment/phase0_deliverables/S00_initial/manifest.json":
        None,  # checked structurally + by git diff externally
    "FN_Experiment/constitution/primitive_semantics.lean":
        None,
}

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

FORBIDDEN_UNPROVED_CLAIMS = [
    r"turing[-_ ]?complete",
    "\u56fe\u7075\u5b8c\u5907",
]

FORBIDDEN_HARDCODED_HW = [
    r"num_threads\s*=\s*(?:[2-9]|\d{2,})",
    r"blockDim\.x\s*=\s*\d+",
    r"gridDim\.x\s*=\s*\d+",
]

FORBIDDEN_PREBAKED_CONCLUSIONS = [
    r"beats\s+D_Blind",
    r"beats\s+D_Shuffled",
    r"always\s+outperforms",
]

FORBIDDEN_CLEANROOM_CONSTANTS = [
    r"#\s*include.*phase1_oracle_reference",
    r"#\s*include.*tests_quarantined",
    r"\b10007\b",
    r"\b997\b",
    r"\b500\b",
    r"\b120\b",
    r"\b28\b",
]

FORBIDDEN_ELF_CLEANROOM_STRINGS = [
    b"held_out_referee",
    b"phase1_spec_preamble",
    b"phase1_task_specs",
    b"phase1_referee_theorems",
    b"phase1_oracle_reference",
    b"Phase1TrustedProofAuthority",
    b"Phase1ProofRegistry",
    b"TrustedProofAuthority",
    b"TrustedProofRegistry",
    b"specCF01TriSum",
    b"specS04cFullPeriod",
    b"specCF06FibQuot",
    b"specU01QuarticArgmin",
    b"indepSumRec",
    b"totalInvMod",
    b"quartic_convex",
]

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

FORBIDDEN_HOST_PATHS = [b"/mnt/d/", b"d:\\", b"c:\\users\\"]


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


def main() -> int:
    worker_elf = None
    for i, a in enumerate(sys.argv[1:]):
        if a == "--worker-elf" and i + 2 <= len(sys.argv[1:]):
            worker_elf = Path(sys.argv[1:][i + 1])

    violations = {}

    # 1. Pre-Run Hold Gate: phase1_deliverables MUST NOT exist
    v_hold = []
    if (EXP_ROOT / "phase1_deliverables").exists():
        v_hold.append("FN_Experiment/phase1_deliverables EXISTS before pre-run review sign-off!")
    violations["G1_pre_run_hold_no_deliverables"] = v_hold

    # 2. Cleanroom source scan across fn_phase1/include and fn_phase1/src
    p1_code = sorted(
        p for d in [ROOT / "include", ROOT / "src"] if d.exists()
        for p in d.rglob("*") if p.suffix in {".h", ".hpp", ".c", ".cpp"}
        and p.name != "phase1_oracle_reference.hpp"
    )
    g2_hits = scan_files(
        p1_code,
        FORBIDDEN_DOMAIN_OR_ALG_TOKENS + FORBIDDEN_UNPROVED_CLAIMS + FORBIDDEN_HARDCODED_HW + FORBIDDEN_PREBAKED_CONCLUSIONS,
        strip_cpp_comments,
    )
    c0_zero_prior_files = [
        p for p in p1_code
        if p.name in {"phase1_cleanroom_search.hpp", "c0_phase1_learner_worker.cpp"}
    ]
    g2_hits.extend(scan_files(c0_zero_prior_files, FORBIDDEN_CLEANROOM_CONSTANTS, strip_cpp_comments))
    violations["G2_fn_phase1_cleanroom_source"] = g2_hits

    # 3. Bare Lean purity on held_out_referee/phase1_* and constitution
    lean_files = sorted(REFEREE_DIR.glob("phase1_*.lean")) + sorted(CONST_DIR.glob("*.lean"))
    v_lean = scan_files(lean_files, [r"^\s*import\s+", r"\bsorry\b", r"\badmit\b"], strip_lean_comments)
    for frag in sorted(REFEREE_DIR.glob("phase1_*.leanfrag")):
        v_lean.extend(scan_files([frag], [r"^\s*import\s+", r"\bsorry\b", r"\badmit\b"], strip_lean_comments))
    violations["G3_bare_lean_purity"] = v_lean

    # 4. Compiled Static C0 Worker ELF cleanroom scan (if supplied)
    v_elf = []
    if worker_elf is not None:
        if not worker_elf.exists():
            v_elf.append(f"Worker ELF missing: {worker_elf}")
        else:
            raw_elf = worker_elf.read_bytes()
            if len(raw_elf) < 64 or raw_elf[:4] != b"\x7fELF":
                v_elf.append(f"Not an ELF executable: {worker_elf}")
            for tok in FORBIDDEN_ELF_CLEANROOM_STRINGS:
                if tok in raw_elf:
                    v_elf.append(f"Worker ELF leaked forbidden symbol/token: {tok!r}")
    violations["G4_static_c0_worker_elf_audit"] = v_elf

    # 5. Zero-Leakage IP + Host-Path + CRLF + Unproved Claims scan across all new Phase 1 & README files
    p1_repo_files = (
        sorted(p for p in ROOT.rglob("*") if p.is_file())
        + sorted(REFEREE_DIR.glob("phase1_*"))
        + ([REPO_EXP1 / "README.md"] if (REPO_EXP1 / "README.md").exists() else [])
    )
    v_ip = []
    v_lf = []
    for p in p1_repo_files:
        if "__pycache__" in p.parts or p.suffix == ".pyc":
            v_ip.append(f"Bytecode cache file present: {p.relative_to(GIT_ROOT).as_posix()}")
            continue
        raw = p.read_bytes()
        if b"\r\n" in raw:
            v_lf.append(f"CRLF line endings found: {p.relative_to(GIT_ROOT).as_posix()}")
        if p.name == "audit_phase1_code_pre_run.py":
            continue
        low = raw.lower()
        for tok in FORBIDDEN_PROPRIETARY_IP_BYTES + FORBIDDEN_HOST_PATHS:
            if tok in low:
                v_ip.append(f"{p.relative_to(GIT_ROOT).as_posix()}: matched forbidden bytes ({len(tok)}B)")
        if p.suffix in {".md", ".py"}:
            for pat in FORBIDDEN_UNPROVED_CLAIMS:
                if re.search(pat, raw.decode("utf-8", errors="replace"), re.IGNORECASE):
                    v_ip.append(f"{p.relative_to(GIT_ROOT).as_posix()}: matched unproved claim /{pat}/")
    violations["G5_zero_leakage_ip_and_paths"] = v_ip
    violations["G6_lf_line_endings"] = v_lf

    # 6. Frozen S00_initial manifest check
    v_s00 = []
    s00_man = EXP_ROOT / "phase0_deliverables" / "S00_initial" / "manifest.json"
    if not s00_man.exists():
        v_s00.append("Missing S00_initial/manifest.json")
    else:
        man = json.loads(s00_man.read_text(encoding="utf-8"))
        if man.get("state_canonical_sha256") != "b0b36b9867af6cdf6a6373b687513c9cd53d7dbbdb603b4cdbf9b304276b7483":
            v_s00.append(f"S00 state SHA drifted: {man.get('state_canonical_sha256')}")
    violations["G7_frozen_s00_sha_invariance"] = v_s00

    total = sum(len(v) for v in violations.values())
    print(f"PHASE1_PRE_RUN_CODE_AUDIT: total_violations={total} phase1_files={len(p1_repo_files)}")
    for k, vs in violations.items():
        print(f"  - {k}: violations={len(vs)}")
        for msg in vs:
            print(f"      * {msg}")
    return 1 if total > 0 else 0


if __name__ == "__main__":
    sys.exit(main())
