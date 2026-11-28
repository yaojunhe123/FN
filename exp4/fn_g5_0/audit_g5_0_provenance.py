#!/usr/bin/env python3
import json
import re
import subprocess
import sys
from pathlib import Path

EXP4_ROOT = Path(__file__).resolve().parent.parent
GIT_ROOT = EXP4_ROOT.parent
DELIV = EXP4_ROOT / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables"

FORBIDDEN_PROPRIETARY_IP_BYTES = [
    b"\x63\x6c\x5f\x75\x6e\x69\x74\x79",
    b"\x63\x6c\x2d\x75\x6e\x69\x74\x79",
    b"\x63\x6c\x75\x6e\x69\x74\x79",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x5f\x6c",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x2d\x6c",
    b"\x63\x61\x6c\x63\x75\x6c\x75\x73\x20\x6c",
    b"\x62\x69\x70\x6f\x6c\x61\x72",
    b"\x62\x65\x6c\x6e\x61\x70",
    b"\x70\x68\x5f\x73\x74\x65\x70",
    b"\x74\x72\x6f\x70\x69\x63\x61\x6c\x5f",
    b"\x64\x6a\x62\x6e\x63\x6e\x6d",
    "\u4e94\u539f\u8bed".encode("utf-8"),
    "\u77db\u76fe\u4ee3\u6570".encode("utf-8"),
    b"\x61\x64\x6d\x69\x6e\x69\x73\x74\x72\x61\x74\x6f\x72",
]

FORBIDDEN_DOMAIN_ALGS = [
    r"\bfaullhaber\b", r"\bfaulhaber\b", r"\bnicomachus\b", r"\bkadane\b",
    r"\bprefix_sum\b", r"\bbinary_search\b", r"\bturing[-_ ]?complete\b",
    r"num_threads\s*=\s*(?:[2-9]|\d{2,})",
]

violations = []

# 1. Non-exp4 diff vs base commit 02c4376567116b48adee6383f82335198675fa2b MUST be empty
diff_non_exp4 = subprocess.check_output(
    ["git", "-C", str(GIT_ROOT), "diff", "02c4376567116b48adee6383f82335198675fa2b", "--", ":!exp4"],
    text=True,
).strip()
if diff_non_exp4:
    violations.append(f"NON_EXP4_MODIFIED: {diff_non_exp4[:300]}")

# 2. Scan all files under exp4/ for proprietary IP & forbidden alg/hardware patterns
files_scanned = 0
for p in sorted(EXP4_ROOT.rglob("*")):
    if not p.is_file():
        continue
    rel = p.relative_to(EXP4_ROOT).as_posix()
    if "_work_tmp/" in rel or "/__pycache__/" in f"/{rel}":
        continue
    if p.name == "audit_g5_0_provenance.py":
        continue
    files_scanned += 1
    raw = p.read_bytes()
    low = raw.lower()
    for tok in FORBIDDEN_PROPRIETARY_IP_BYTES:
        if tok in low:
            violations.append(f"IP_TOKEN:{rel}")
    if p.suffix in {".hpp", ".cpp", ".lean", ".json", ".md"}:
        txt = raw.decode("utf-8", errors="replace")
        for pat in FORBIDDEN_DOMAIN_ALGS:
            if re.search(pat, txt, re.IGNORECASE):
                violations.append(f"FORBIDDEN_PAT:{rel}:{pat}")

# 3. Worker ELF cleanroom byte check (must NOT contain sealed/referee strings!)
worker_bin = EXP4_ROOT / "fn_g5_0" / "bin" / "c0_meta_learner_worker"
if worker_bin.exists():
    wb = worker_bin.read_bytes()
    for bad_s in [b"held_out_sealed_vault", b"H-F1", b"H-F6", b"WindowReplayReferee", b"Exp4ProofAuthority"]:
        if bad_s in wb:
            violations.append(f"WORKER_ELF_CONTAMINATED:{bad_s.decode('ascii', 'ignore')}")
else:
    violations.append("MISSING_WORKER_ELF")

# 4. Bare Lean 0 import / 0 sorry check (after stripping /- -/ and -- comments)
for lp in sorted((EXP4_ROOT / "constitution").glob("*.lean")):
    ltxt = lp.read_text(encoding="utf-8")
    ltxt = re.sub(r"/-.*?-/", "", ltxt, flags=re.DOTALL)
    ltxt = re.sub(r"--[^\n]*", "", ltxt)
    if re.search(r"^\s*import\s+", ltxt, re.MULTILINE) or re.search(r"\bsorry\b", ltxt):
        violations.append(f"LEAN_IMPURITY:{lp.name}")

# 5. Formal blind run must NOT have started
proto = json.loads((EXP4_ROOT / "constitution" / "protocol_g5_0_locked.json").read_text(encoding="utf-8"))
if proto.get("formal_blind_run_status") != "NOT_STARTED_AWAITING_APPROVAL":
    violations.append("PROTOCOL_BLIND_RUN_STATUS_ALTERED")

rep = {
    "schema_version": "FN-Exp4-G5-0-Audit",
    "files_scanned": files_scanned,
    "non_exp4_diff_empty": (diff_non_exp4 == ""),
    "formal_blind_run_status": proto.get("formal_blind_run_status"),
    "mandate3_blocker": proto.get("integration_blocker"),
    "total_violations": len(violations),
    "violations": violations,
}
DELIV.mkdir(parents=True, exist_ok=True)
(DELIV / "G5_0_PROVENANCE_AND_IP_AUDIT.json").write_text(json.dumps(rep, indent=2) + "\n", encoding="utf-8")
print(f"EXP4_G5_0_AUDIT: files={files_scanned} non_exp4_diff_empty={rep['non_exp4_diff_empty']} total_violations={len(violations)}")
if violations:
    for v in violations:
        print("  VIOLATION:", v)
    sys.exit(1)
