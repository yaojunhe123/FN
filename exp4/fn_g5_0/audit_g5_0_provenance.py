#!/usr/bin/env python3
"""
Stage-1 (R1 Remediation) & Gate G5-0 Unified Provenance, Isolation, Call-Chain,
Report-Assertion, Witness-Verification & Fail-Closed Git Object Auditor.

Enforces:
  1. 4-way non-exp4 Git isolation vs frozen base 02c4376567116b48adee6383f82335198675fa2b.
  2. Fail-closed Git object & pinned manifest verification in default release mode
     (requires FN_REPO/.git, HEAD:exp4/constitution/manifest.sha256.json, declared FN commits,
     and CL_THEORY_LIB/.git HEAD + subtree + blob objects; explicit `--content-hash-only`
     downgrades assurance to CONTENT_HASH_ONLY_NOT_GIT_PINNED and stage1_release_eligible=False).
  3. Pre-build Stage-1 audit decoupled from post-build Worker ELF check (`--require-worker-elf` /
     `--worker-elf-only`), enabling clean `bin/`-less cold checkouts to pass `--stage1-only`
     and reach compilation before ELF verification.
  4. Shared canonical 5-way evaluation outcome enum loaded directly from
     `protocol_change_audit_ledger.json` and enforced via `register_and_validate_practice_outcome`,
     plus instance-bound primal/dual/exhaustive witness verification for T7 optimization records.
  5. Pinpoint field/assertion extraction & fixed-commit verification across all 32 rows of
     `cl_four_track_semantics.tsv`, distinguishing sub-scope verification from full-obligation coverage.
"""

import argparse
import csv
import hashlib
import itertools
import json
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

FROZEN_BASE_COMMIT = "02c4376567116b48adee6383f82335198675fa2b"
EXP4_R1_COMMIT = "149c4324d870475df0bce323341cbb70a4023b91"
EXP4_START_COMMIT = "6010c96976eb14624b9354f7bc12631a5a8a4067"
EXPECTED_CL_THEORY_HEAD = "aba445b86984ff45ea7589ad086be3923741b698"
EXPECTED_CL_THEORY_TREE = "84c717cb5a6cc6ce27c16e9bfb178dcaa97ba144"

PINNED_MANIFEST_SHA256 = "0c182d761aa9189f90b45f70300be006f02dcbb8b3d03edd056b1eb93597edad"

REQUIRED_MANIFEST_KEYS = [
    "EXP4_V1_2_1_FROZEN_PROTOCOL.md",
    "constitution/cl_four_track_semantics.tsv",
    "constitution/cl_ontology_reuse_manifest.json",
    "constitution/dsl_meta_and_fuel_semantics.lean",
    "constitution/innate_epistemic_ledger.json",
    "constitution/kraft_meta_prefix_free_proof.lean",
    "constitution/protocol_change_audit_ledger.json",
    "constitution/protocol_g5_0_locked.json",
    "constitution/single_cell_innate_contract.json",
    "constitution/single_cell_transition_invariants.lean",
    "held_out_sealed_vault/sealed_6families_commitment.json",
]

UNIVERSAL_FORBIDDEN_HOST_BYTES = [
    b"\x64\x6a\x62\x6e\x63\x6e\x6d",                          # djbncnm
    b"\x61\x64\x6d\x69\x6e\x69\x73\x74\x72\x61\x74\x6f\x72",  # administrator
]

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
    r"\bfaullhaber\b",
    r"\bfaulhaber\b",
    r"\bnicomachus\b",
    r"\bkadane\b",
    r"\bprefix_sum\b",
    r"\bbinary_search\b",
    r"\bturing[-_ ]?complete\b",
    r"num_threads\s*=\s*(?:[2-9]|\d{2,})",
]

STAGE1_PROVENANCE_LEDGER_RELPATHS = {
    "constitution/cl_ontology_reuse_manifest.json",
    "constitution/protocol_change_audit_ledger.json",
    "constitution/cl_four_track_semantics.tsv",
}


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha256_file(p: Path) -> str:
    return sha256_bytes(p.read_bytes())


_GIT_BLOB_CACHE: dict[tuple[str, str], bytes | None] = {}
_GIT_TYPE_CACHE: dict[tuple[str, str], str | None] = {}


def preload_git_blobs(repo_root: Path, obj_specs: list[str]) -> None:
    root_key = str(repo_root.resolve())
    to_fetch = [s for s in dict.fromkeys(obj_specs) if (root_key, s) not in _GIT_BLOB_CACHE]
    if not to_fetch:
        return
    proc = subprocess.Popen(
        ["git", "-C", root_key, "cat-file", "--batch"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    payload = ("\n".join(to_fetch) + "\n").encode("utf-8")
    out, _ = proc.communicate(input=payload)
    pos = 0
    n = len(out)
    for spec in to_fetch:
        nl = out.find(b"\n", pos)
        if nl < 0:
            _GIT_BLOB_CACHE[(root_key, spec)] = None
            continue
        hdr = out[pos:nl].decode("utf-8", errors="replace")
        pos = nl + 1
        if hdr.endswith(" missing"):
            _GIT_BLOB_CACHE[(root_key, spec)] = None
        else:
            parts = hdr.split()
            sz = int(parts[2])
            _GIT_BLOB_CACHE[(root_key, spec)] = out[pos : pos + sz]
            pos += sz + 1  # skip trailing LF


def git_read_object_bytes(repo_root: Path, obj_spec: str) -> bytes | None:
    key = (str(repo_root.resolve()), obj_spec)
    if key in _GIT_BLOB_CACHE:
        return _GIT_BLOB_CACHE[key]
    res = subprocess.run(
        ["git", "-C", str(repo_root), "cat-file", "-p", obj_spec],
        capture_output=True,
    )
    val = res.stdout if res.returncode == 0 else None
    _GIT_BLOB_CACHE[key] = val
    return val


def git_object_type(repo_root: Path, obj_spec: str) -> str | None:
    key = (str(repo_root.resolve()), obj_spec)
    if key in _GIT_TYPE_CACHE:
        return _GIT_TYPE_CACHE[key]
    res = subprocess.run(
        ["git", "-C", str(repo_root), "cat-file", "-t", obj_spec],
        capture_output=True,
        text=True,
    )
    val = res.stdout.strip() if res.returncode == 0 else None
    _GIT_TYPE_CACHE[key] = val
    return val


def canonical_t7_instance_sha256(inst: dict) -> str:
    norm = {
        "universe_size": int(inst["universe_size"]),
        "candidates": [
            {
                "clause_id": int(c["clause_id"]),
                "cost": int(c["cost"]),
                "covered_points": sorted(int(x) for x in c["covered_points"]),
            }
            for c in sorted(inst["candidates"], key=lambda z: int(z["clause_id"]))
        ],
    }
    return sha256_bytes(json.dumps(norm, sort_keys=True, separators=(",", ":")).encode("utf-8"))


def strip_comments_preserve_lines(text: str, suffix: str) -> list[str]:
    if suffix in {".lean"}:
        def repl_block(m: re.Match) -> str:
            return "\n" * m.group(0).count("\n")
        s = re.sub(r"/-.*?-/", repl_block, text, flags=re.DOTALL)
        s = re.sub(r"--[^\n]*", "", s)
        return s.splitlines()
    if suffix in {".cpp", ".hpp", ".h", ".c", ".cl"}:
        def repl_nl(m: re.Match) -> str:
            return '""' + ("\n" * m.group(0).count("\n"))
        s = re.sub(r'R"([A-Za-z0-9_]*)\(.*?\)\1"', repl_nl, text, flags=re.DOTALL)
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.DOTALL)
        s = re.sub(r"//[^\n]*", "", s)
        s = re.sub(r'"(?:\\.|[^"\\\n])*"', '""', s)
        s = re.sub(r"'(?:\\.|[^'\\\n])*'", "''", s)
        return s.splitlines()
    if suffix in {".py"}:
        s = re.sub(r"#[^\n]*", "", text)
        return s.splitlines()
    return text.splitlines()


def resolve_cpp_include(cur_file: Path, inc_str: str, search_roots: list[Path]) -> Path | None:
    cand_rel = (cur_file.parent / inc_str).resolve()
    if cand_rel.is_file():
        return cand_rel
    for sr in search_roots:
        cand = (sr / inc_str).resolve()
        if cand.is_file():
            return cand
    return None


def collect_reachable_cpp_files(entry_file: Path, git_root: Path) -> set[Path]:
    search_roots = [
        git_root,
        git_root / "shared_kernel" / "include",
        git_root / "exp1" / "fn_phase0" / "include",
        git_root / "exp2" / "fn_phase0" / "include",
        git_root / "exp3" / "fn_phase0" / "include",
        git_root / "exp4" / "fn_g5_0" / "include",
    ]
    visited: set[Path] = set()
    stack = [entry_file.resolve()]
    while stack:
        cur = stack.pop()
        if cur in visited or not cur.is_file():
            continue
        visited.add(cur)
        txt = cur.read_text(encoding="utf-8", errors="replace")
        for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', txt, flags=re.MULTILINE):
            nxt = resolve_cpp_include(cur, m.group(1), search_roots)
            if nxt is not None and nxt not in visited:
                stack.append(nxt)
    return visited


def trace_cpp_context_at_line(stripped_lines: list[str], target_line_1based: int) -> tuple[str | None, list[str], list[str]]:
    ctrl_keywords = {"if", "for", "while", "switch", "catch", "else", "do", "namespace", "struct", "class", "try"}
    brace_depth = 0
    paren_depth = 0
    scope_stack: list[tuple[int, str, str]] = []
    sig_buf = ""

    for idx0, raw_line in enumerate(stripped_lines):
        line_no = idx0 + 1
        if line_no == target_line_1based:
            fns = [nm for _, k, nm in scope_stack if k == "fn"]
            nss = [nm for _, k, nm in scope_stack if k == "ns"]
            tys = [nm for _, k, nm in scope_stack if k == "type"]
            return (fns[-1] if fns else None), nss, tys

        in_fn = any(k == "fn" for _, k, _ in scope_stack)
        for ch in raw_line:
            if ch == "(":
                paren_depth += 1
                if not in_fn:
                    sig_buf += ch
            elif ch == ")":
                paren_depth = max(0, paren_depth - 1)
                if not in_fn:
                    sig_buf += ch
            elif ch == "{" and paren_depth == 0:
                if not in_fn:
                    cand_hdr = " ".join(sig_buf.split()).strip()
                    m_ns = re.match(r"^(?:inline\s+)?namespace\s+([A-Za-z_][A-Za-z0-9_:]*)", cand_hdr)
                    m_ty = re.search(r"\b(?:struct|class)\s+(?:alignas\([^)]*\)\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*(?::[^{]*)?$", cand_hdr)
                    if m_ns:
                        scope_stack.append((brace_depth, "ns", m_ns.group(1)))
                    elif m_ty and "(" not in cand_hdr[m_ty.end():]:
                        scope_stack.append((brace_depth, "type", m_ty.group(1)))
                    elif "(" in cand_hdr and ")" in cand_hdr and not cand_hdr.startswith("["):
                        hdr_clean = re.sub(r"\balignas\s*\([^)]*\)", "", cand_hdr)
                        m_fn = re.search(r"([A-Za-z_~][A-Za-z0-9_]*)\s*\(", hdr_clean)
                        if m_fn:
                            fn_nm = m_fn.group(1)
                            before = hdr_clean[:m_fn.start()].strip()
                            if fn_nm not in ctrl_keywords and not before.endswith(("=", "return", "throw")):
                                scope_stack.append((brace_depth, "fn", fn_nm))
                                in_fn = True
                sig_buf = ""
                brace_depth += 1
            elif ch == "}" and paren_depth == 0:
                sig_buf = ""
                brace_depth = max(0, brace_depth - 1)
                while scope_stack and scope_stack[-1][0] >= brace_depth:
                    scope_stack.pop()
                in_fn = any(k == "fn" for _, k, _ in scope_stack)
            elif ch == ";" and paren_depth == 0:
                sig_buf = ""
            else:
                if not in_fn:
                    sig_buf += ch
        if not in_fn:
            sig_buf += " "

    return None, [], []


def split_top_level_commas(arg_str: str) -> list[str]:
    s = arg_str.strip()
    if not s or s == "void":
        return []
    parts = []
    cur = []
    depth = 0
    for ch in s:
        if ch in "([{<":
            depth += 1
            cur.append(ch)
        elif ch in ")]}>":
            depth = max(0, depth - 1)
            cur.append(ch)
        elif ch == "," and depth == 0:
            parts.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    if cur:
        parts.append("".join(cur).strip())
    return [p for p in parts if p]


def extract_paren_group(text: str, start_open_paren: int) -> str | None:
    if start_open_paren < 0 or start_open_paren >= len(text) or text[start_open_paren] != "(":
        return None
    depth = 0
    for i in range(start_open_paren, len(text)):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return text[start_open_paren + 1 : i]
    return None


def parse_def_arity_range(stripped_lines: list[str], def_line_1based: int, sym: str) -> tuple[int, int] | None:
    lo = max(0, def_line_1based - 3)
    hi = min(len(stripped_lines), def_line_1based + 12)
    chunk = " ".join(s.strip() for s in stripped_lines[lo:hi])
    if re.search(rf"\b(?:struct|class|enum)\s+{re.escape(sym)}\b", chunk):
        return None
    m = re.search(rf"\b{re.escape(sym)}\s*\(", chunk)
    if not m:
        return None
    open_idx = chunk.find("(", m.start())
    inside = extract_paren_group(chunk, open_idx)
    if inside is None:
        return None
    params = split_top_level_commas(inside)
    max_a = len(params)
    min_a = sum(1 for p in params if "=" not in p)
    return (min_a, max_a)


def parse_call_arg_counts(call_window: str, sym: str) -> list[int]:
    counts = []
    for m in re.finditer(rf"\b{re.escape(sym)}\s*\(", call_window):
        open_idx = call_window.find("(", m.start())
        inside = extract_paren_group(call_window, open_idx)
        if inside is not None:
            counts.append(len(split_top_level_commas(inside)))
    return counts


def verify_call_chain(chain_raw: str, git_root: Path, fallback_syms: list[str] | None = None) -> tuple[bool, str]:
    spec = chain_raw.strip()
    if "|" in spec:
        _, hops_part = [x.strip() for x in spec.split("|", 1)]
    else:
        hops_part = spec

    hops = [h.strip() for h in hops_part.split("->") if h.strip()]
    if len(hops) < 2:
        return False, f"CALLCHAIN_TOO_SHORT:{chain_raw}"

    parsed_hops: list[tuple[Path, str, int, str | None]] = []
    for h in hops:
        sym = None
        if "::" in h:
            loc, sym = h.split("::", 1)
            sym = sym.strip()
        else:
            loc = h
        if ":" not in loc:
            return False, f"CALLCHAIN_MISSING_LINE:{h}"
        rel_f, line_s = loc.rsplit(":", 1)
        rel_f = rel_f.strip()
        try:
            line_no = int(line_s.strip())
        except ValueError:
            return False, f"CALLCHAIN_BAD_LINE:{h}"
        fp = (git_root / rel_f).resolve()
        if not fp.is_file():
            return False, f"CALLCHAIN_FILE_MISSING:{rel_f}"
        parsed_hops.append((fp, rel_f, line_no, sym))

    entry_fp, entry_rel, entry_line, _ = parsed_hops[0]
    if entry_fp.suffix in {".lean", ".cl", ".md", ".json", ".tsv", ".hpp", ".h"}:
        return False, f"ENTRYPOINT_NOT_EXECUTABLE_TU:{entry_rel}"

    entry_lines = strip_comments_preserve_lines(entry_fp.read_text(encoding="utf-8", errors="replace"), entry_fp.suffix)
    if not (1 <= entry_line <= len(entry_lines)):
        return False, f"ENTRYPOINT_LINE_OOB:{entry_rel}:{entry_line}"

    if entry_fp.suffix == ".cpp":
        full_entry = "\n".join(entry_lines)
        if not re.search(r"\bint\s+main\s*\(", full_entry):
            return False, f"CPP_ENTRYPOINT_MISSING_MAIN:{entry_rel}"
        reachable_files = collect_reachable_cpp_files(entry_fp, git_root)
        for fp, rel_f, lno, _ in parsed_hops[1:]:
            if fp.suffix in {".hpp", ".h", ".cpp"} and fp not in reachable_files:
                return False, f"FILE_NOT_INCLUDE_REACHABLE_FROM_ENTRYPOINT:{entry_rel}->{rel_f}"
            flines = strip_comments_preserve_lines(fp.read_text(encoding="utf-8", errors="replace"), fp.suffix)
            if not (1 <= lno <= len(flines)):
                return False, f"HOP_LINE_OOB:{rel_f}:{lno}"

        for h_idx in range(len(parsed_hops) - 1):
            cfp, crel, cline, _ = parsed_hops[h_idx]
            tfp, trel, tline, _ = parsed_hops[h_idx + 1]
            if cfp != tfp:
                caller_reach = collect_reachable_cpp_files(cfp, git_root)
                if tfp not in caller_reach:
                    return False, f"HOP_FILE_NOT_INCLUDE_REACHABLE_FROM_CALLER:{crel}->{trel}"
            if h_idx + 1 < len(parsed_hops) - 1 and not (h_idx == 0 and cfp == tfp):
                tlines_mid = strip_comments_preserve_lines(tfp.read_text(encoding="utf-8", errors="replace"), tfp.suffix)
                mid_fn, _, _ = trace_cpp_context_at_line(tlines_mid, tline)
                if mid_fn and mid_fn != "main":
                    clines_mid = strip_comments_preserve_lines(cfp.read_text(encoding="utf-8", errors="replace"), cfp.suffix)
                    cwin_mid = "\n".join(clines_mid[max(0, cline - 8) : min(len(clines_mid), cline + 8)])
                    if not re.search(rf"\b{re.escape(mid_fn)}\s*\(", cwin_mid):
                        return False, f"INTERMEDIATE_HOP_NOT_CALLED:{crel}:{cline}->{mid_fn}@{trel}:{tline}"

        last_fp, last_rel, last_line, last_sym = parsed_hops[-1]
        cand_syms = [last_sym] if last_sym else (fallback_syms or [])
        if not cand_syms:
            return False, f"MISSING_CALLEE_SYMBOL:{chain_raw}"

        last_lines = strip_comments_preserve_lines(last_fp.read_text(encoding="utf-8", errors="replace"), last_fp.suffix)
        lo_def = max(0, last_line - 6)
        hi_def = min(len(last_lines), last_line + 6)
        def_window = "\n".join(last_lines[lo_def:hi_def])
        matched_sym = None
        for s in cand_syms:
            if s and re.search(rf"\b{re.escape(s)}\b", def_window):
                matched_sym = s
                break
        if matched_sym is None:
            return False, f"CALLEE_DEF_NOT_AT_LINE:{last_rel}:{last_line}:{cand_syms}"

        _, def_nss, def_tys = trace_cpp_context_at_line(last_lines, last_line)

        caller_fp, caller_rel, caller_line, _ = parsed_hops[-2]
        caller_lines = strip_comments_preserve_lines(caller_fp.read_text(encoding="utf-8", errors="replace"), caller_fp.suffix)
        _, caller_nss, caller_tys = trace_cpp_context_at_line(caller_lines, caller_line)

        if caller_fp == last_fp and last_line > caller_line and not def_tys:
            above_caller = "\n".join(caller_lines[:caller_line])
            if not re.search(rf"\b{re.escape(matched_sym)}\s*\(", above_caller):
                return False, f"CALLEE_DEFINED_BELOW_CALLSITE_UNREACHABLE:{last_rel}:{last_line}>{caller_line}"

        lo_call = max(0, caller_line - 8)
        hi_call = min(len(caller_lines), caller_line + 8)
        call_window_lines = [
            caller_lines[idx]
            for idx in range(lo_call, hi_call)
            if not (caller_fp == last_fp and abs((idx + 1) - last_line) <= 1)
        ]
        call_window = "\n".join(call_window_lines)
        if not re.search(rf"\b{re.escape(matched_sym)}\s*[\(<{{:]", call_window):
            return False, f"CALLEE_NOT_INVOKED_AT_CALLSITE:{caller_rel}:{caller_line}->{matched_sym}"

        caller_full_txt = "\n".join(caller_lines)
        for dns in def_nss:
            if dns not in caller_nss:
                if f"{dns}::" not in call_window and f"using namespace {dns}" not in caller_full_txt:
                    return False, f"CALLEE_NAMESPACE_NOT_VISIBLE_AT_CALLSITE:{dns}::{matched_sym}"
        for dty in def_tys:
            if dty != matched_sym and dty not in caller_tys:
                if f"{dty}::" not in call_window and not re.search(rf"[.\->]\s*{re.escape(matched_sym)}\s*\(", call_window):
                    return False, f"CALLEE_CLASS_SCOPE_NOT_USED_AT_CALLSITE:{dty}::{matched_sym}"

        arity_rng = parse_def_arity_range(last_lines, last_line, matched_sym)
        if arity_rng is not None:
            arg_counts = parse_call_arg_counts(call_window, matched_sym)
            if arg_counts and not any(arity_rng[0] <= c <= arity_rng[1] for c in arg_counts):
                return False, f"CALLEE_ARITY_MISMATCH:{matched_sym}:def={arity_rng}:call={arg_counts}"

        reachable_corpus = {
            rf: "\n".join(strip_comments_preserve_lines(rf.read_text(encoding="utf-8", errors="replace"), rf.suffix))
            for rf in reachable_files
        }
        for hop_idx in range(len(parsed_hops) - 1):
            h_fp, h_rel, h_line, _ = parsed_hops[hop_idx]
            h_lines = strip_comments_preserve_lines(h_fp.read_text(encoding="utf-8", errors="replace"), h_fp.suffix)
            enc_fn, _, _ = trace_cpp_context_at_line(h_lines, h_line)
            if enc_fn and enc_fn != "main":
                call_hits = sum(len(re.findall(rf"\b{re.escape(enc_fn)}\s*\(", rtxt)) for rtxt in reachable_corpus.values())
                if call_hits < 2:
                    return False, f"UNCALLED_ENCLOSING_FUNCTION:{h_rel}:{h_line}:{enc_fn}"

    elif entry_fp.suffix == ".py":
        last_fp, last_rel, last_line, _ = parsed_hops[-1]
        last_lines = last_fp.read_text(encoding="utf-8", errors="replace").splitlines()
        if not (1 <= last_line <= max(1, len(last_lines))):
            return False, f"PY_TARGET_LINE_OOB:{last_rel}:{last_line}"

    return True, "OK"


# ============================================================================
# Shared Canonical 5-Way Practice Outcome Registration & Scale-Free T7 Verifier
# ============================================================================
def is_strict_int(v: object) -> bool:
    return isinstance(v, int) and not isinstance(v, bool)


def is_strict_bool(v: object) -> bool:
    return isinstance(v, bool)


def normalize_outcome_token(raw_val: object, canonical_enum: dict) -> str | None:
    if not isinstance(raw_val, str) or not raw_val.strip():
        return None
    s = raw_val.strip()
    if s in canonical_enum:
        return s
    low_s = s.lower()
    for k, spec in canonical_enum.items():
        if low_s == k.lower() or low_s in [a.lower() for a in spec.get("aliases", [])]:
            return k
    return None


def register_and_validate_practice_outcome(rec: dict, canonical_enum: dict) -> list[str]:
    errs: list[str] = []
    aid = rec.get("assertion_id", "UNKNOWN_OUTCOME_RECORD")

    cls_fields = ("outcome_class", "exec_outcome", "verdict", "outcome_verdict")
    present_cls_fields = [fk for fk in cls_fields if fk in rec and rec[fk] is not None]
    if not present_cls_fields:
        errs.append(f"EVIDENCE_RULE_VIOLATION:MISSING_EVALUATION_OUTCOME_CLASS:{aid}")
        return errs

    normalized_by_field: dict[str, str] = {}
    for fk in present_cls_fields:
        norm = normalize_outcome_token(rec[fk], canonical_enum)
        if norm is None:
            errs.append(f"EVIDENCE_RULE_VIOLATION:UNKNOWN_EVALUATION_OUTCOME_CLASS:{aid}:{fk}={rec[fk]!r}")
        else:
            normalized_by_field[fk] = norm

    distinct_classes = set(normalized_by_field.values())
    if len(distinct_classes) > 1:
        ordered_pairs = ",".join(f"{k}={v}" for k, v in normalized_by_field.items())
        errs.append(f"EVIDENCE_RULE_VIOLATION:CONFLICTING_OUTCOME_CLASSIFICATION_FIELDS:{aid}:{ordered_pairs}")

    exec_st = rec.get("exec_status")
    trap_tg = rec.get("trap_tag")
    timeout_statuses = set(canonical_enum.get("ResourceTimeoutOrFuelExhausted", {}).get("allowed_exec_statuses", []))
    exec_indicates_timeout = (
        (isinstance(exec_st, str) and (exec_st.strip() in timeout_statuses or normalize_outcome_token(exec_st, canonical_enum) == "ResourceTimeoutOrFuelExhausted"))
        or (isinstance(trap_tg, str) and (trap_tg.strip() in timeout_statuses or normalize_outcome_token(trap_tg, canonical_enum) == "ResourceTimeoutOrFuelExhausted"))
    )
    involves_timeout = ("ResourceTimeoutOrFuelExhausted" in distinct_classes) or exec_indicates_timeout

    has_explicit_ticks = ("spent_ticks" in rec and is_strict_int(rec["spent_ticks"]) and rec["spent_ticks"] >= 0)
    spent_ticks_val = rec["spent_ticks"] if has_explicit_ticks else -1
    if not has_explicit_ticks:
        errs.append(f"EVIDENCE_RULE_VIOLATION:MISSING_EXPLICIT_SPENT_TICKS:{aid}")

    pos_inc = rec.get("pos_increment", 0)
    neg_inc = rec.get("neg_increment", 0)
    sem_ce = rec.get("semantic_counterexample", False)
    hist_ok = rec.get("history_appended")
    work_ok = rec.get("work_charged_positive")

    if not is_strict_bool(sem_ce):
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_COUNTEREXAMPLE_FLAG_MISMATCH:{aid}:non_bool_semantic_counterexample={sem_ce!r}")

    if has_explicit_ticks:
        if not is_strict_bool(work_ok) or work_ok != (spent_ticks_val > 0):
            errs.append(
                f"EVIDENCE_RULE_VIOLATION:WORK_CHARGE_CONSISTENCY_MISMATCH:{aid}:spent_ticks={spent_ticks_val}:work_charged_positive={work_ok!r}"
            )

    if involves_timeout:
        if (
            (not is_strict_int(neg_inc))
            or neg_inc != 0
            or (not is_strict_int(pos_inc))
            or pos_inc != 0
            or (not is_strict_bool(sem_ce))
            or sem_ce is not False
        ):
            errs.append(f"EVIDENCE_RULE_VIOLATION:TIMEOUT_RECORDED_AS_SEMANTIC_COUNTEREXAMPLE:{aid}")
        if (not is_strict_bool(hist_ok)) or hist_ok is not True or (not is_strict_bool(work_ok)) or work_ok is not True or (not has_explicit_ticks) or spent_ticks_val <= 0:
            errs.append(f"EVIDENCE_RULE_VIOLATION:TIMEOUT_DROPPED_HISTORY_OR_WORK:{aid}")

    if not isinstance(exec_st, str) or not exec_st.strip():
        errs.append(f"EVIDENCE_RULE_VIOLATION:MISSING_EXEC_STATUS:{aid}")

    if len(distinct_classes) != 1:
        return errs

    canonical_name = next(iter(distinct_classes))
    spec = canonical_enum[canonical_name]

    allowed_exec = spec.get("allowed_exec_statuses", [])
    if isinstance(exec_st, str) and exec_st.strip() and allowed_exec and exec_st.strip() not in allowed_exec:
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_EXEC_STATUS_CONFLICT:{aid}:{canonical_name}:exec_status={exec_st!r}")

    if spec.get("forbid_trap_tag") and trap_tg not in (None, ""):
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_FORBIDDEN_TRAP_TAG:{aid}:{canonical_name}:trap_tag={trap_tg!r}")

    if (not is_strict_int(pos_inc)) or (not is_strict_int(neg_inc)) or pos_inc != spec["pos_increment"] or neg_inc != spec["neg_increment"]:
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_POLE_INCREMENT_MISMATCH:{aid}:{canonical_name}:pos={pos_inc!r}:neg={neg_inc!r}")
    if (not is_strict_bool(sem_ce)) or sem_ce != bool(spec["semantic_counterexample"]):
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_COUNTEREXAMPLE_FLAG_MISMATCH:{aid}:{canonical_name}")
    if spec.get("requires_history_append") and ((not is_strict_bool(hist_ok)) or hist_ok is not True):
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_HISTORY_NOT_APPENDED:{aid}:{canonical_name}")
    if spec.get("requires_positive_work_charge") and ((not is_strict_bool(work_ok)) or work_ok is not True or (not has_explicit_ticks) or spent_ticks_val <= 0):
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_POSITIVE_WORK_NOT_CHARGED:{aid}:{canonical_name}")

    if canonical_name == "ResourceTimeoutOrFuelExhausted":
        if trap_tg not in (None, "") and trap_tg not in timeout_statuses:
            errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_EXEC_STATUS_CONFLICT:{aid}:{canonical_name}:trap_tag={trap_tg!r}")
        return errs

    if spec.get("requires_exec_ok") and exec_st != "Ok":
        errs.append(f"EVIDENCE_RULE_VIOLATION:OUTCOME_REQUIRES_EXEC_OK:{aid}:{canonical_name}")
    if spec.get("requires_oracle_verified_match") and rec.get("oracle_verified_match") is not True:
        errs.append(f"EVIDENCE_RULE_VIOLATION:VERIFIED_MATCH_MISSING_ORACLE_CHECK:{aid}")
    if spec.get("requires_comparable_domain") and rec.get("comparable_domain_verified") is not True:
        errs.append(f"EVIDENCE_RULE_VIOLATION:SEMANTIC_MISMATCH_MISSING_COMPARABLE_DOMAIN:{aid}")
    if spec.get("requires_oracle_verified_mismatch") and rec.get("oracle_verified_mismatch") is not True:
        errs.append(f"EVIDENCE_RULE_VIOLATION:SEMANTIC_MISMATCH_MISSING_ORACLE_CHECK:{aid}")
    if "allowed_trap_tags" in spec:
        if trap_tg not in spec["allowed_trap_tags"] or (isinstance(exec_st, str) and exec_st.strip() and trap_tg != exec_st.strip()):
            errs.append(f"EVIDENCE_RULE_VIOLATION:INVALID_EXECUTION_MISSING_TRAP_TAG:{aid}")
    if spec.get("requires_dormant_fiber_retention") and rec.get("retained_in_dormant_fiber") is not True:
        errs.append(f"EVIDENCE_RULE_VIOLATION:INSUFFICIENT_OBS_NOT_RETAINED_IN_FIBER:{aid}")
    if spec.get("forbid_pool_deletion") and rec.get("deleted_from_pool") is not False:
        errs.append(f"EVIDENCE_RULE_VIOLATION:INSUFFICIENT_OBS_DELETED_FROM_POOL:{aid}")

    return errs


def verify_t7_search_tree_witness(
    tree_obj: dict,
    actual_inst_sha: str,
    u_size: int,
    cand_map: dict[int, dict],
    target_lb: int | None,
    prove_infeasible: bool,
) -> tuple[bool, str]:
    if not isinstance(tree_obj, dict) or tree_obj.get("instance_sha256") != actual_inst_sha:
        return False, "TREE_MISSING_OR_INSTANCE_MISMATCH"
    nodes = tree_obj.get("nodes")
    root_id = tree_obj.get("root_id")
    if not isinstance(nodes, list) or not nodes or len(nodes) > 100000 or not is_strict_int(root_id):
        return False, "TREE_INVALID_NODES_OR_ROOT"

    node_map: dict[int, dict] = {}
    for nd in nodes:
        if not isinstance(nd, dict) or not is_strict_int(nd.get("node_id")):
            return False, "TREE_BAD_NODE_ID"
        nid = nd["node_id"]
        if nid in node_map:
            return False, "TREE_DUPLICATE_NODE_ID"
        node_map[nid] = nd
    if root_id not in node_map:
        return False, "TREE_ROOT_NOT_FOUND"

    full_universe = set(range(u_size))

    def verify_subtree(nid: int, included: frozenset[int], excluded: frozenset[int], visiting: frozenset[int]) -> tuple[bool, str]:
        if nid in visiting or nid not in node_map or len(included) + len(excluded) > len(cand_map):
            return False, f"TREE_CYCLE_OR_MISSING_NODE:{nid}"
        nd = node_map[nid]
        kind = nd.get("kind")

        cov_inc: set[int] = set()
        cost_inc = 0
        for cid in included:
            c_obj = cand_map[cid]
            cost_inc += int(c_obj["cost"])
            cov_inc.update(int(p) for p in c_obj["covered_points"])
        rem_u = full_universe - cov_inc

        if kind == "uncovered_leaf":
            up = nd.get("uncovered_point")
            if not is_strict_int(up) or up not in rem_u:
                return False, f"TREE_UNCOVERED_LEAF_POINT_ALREADY_COVERED:{nid}"
            for cid, c_obj in cand_map.items():
                if cid not in included and cid not in excluded:
                    if up in [int(p) for p in c_obj["covered_points"]]:
                        return False, f"TREE_UNCOVERED_LEAF_HAS_AVAILABLE_CANDIDATE:{nid}:clause={cid}"
            return True, "OK"

        if kind == "bound_leaf":
            if prove_infeasible or target_lb is None:
                return False, f"TREE_BOUND_LEAF_CANNOT_PROVE_INFEASIBLE:{nid}"
            if cost_inc >= target_lb:
                return True, "OK"
            if not rem_u:
                return False, f"TREE_FEASIBLE_LEAF_BELOW_TARGET_LB:{nid}:cost={cost_inc}<{target_lb}"
            rd = nd.get("residual_dual")
            if not isinstance(rd, dict):
                return False, f"TREE_BOUND_LEAF_MISSING_RESIDUAL_DUAL:{nid}"
            scale = rd.get("weight_scale")
            weights = rd.get("point_weights")
            if not is_strict_int(scale) or scale < 1 or not isinstance(weights, list) or len(weights) != u_size:
                return False, f"TREE_BOUND_LEAF_BAD_DUAL_SPEC:{nid}"
            if any((not is_strict_int(w)) or w < 0 for w in weights):
                return False, f"TREE_BOUND_LEAF_NEGATIVE_WEIGHT:{nid}"
            if any(weights[p] != 0 for p in cov_inc):
                return False, f"TREE_BOUND_LEAF_NONZERO_WEIGHT_ON_COVERED_POINT:{nid}"
            for cid, c_obj in cand_map.items():
                if cid in included or cid in excluded:
                    continue
                lhs = sum(weights[int(p)] for p in c_obj["covered_points"] if int(p) in rem_u)
                rhs = scale * int(c_obj["cost"])
                if lhs > rhs:
                    return False, f"TREE_BOUND_LEAF_DUAL_VIOLATED:{nid}:clause={cid}:{lhs}>{rhs}"
            res_lb = (sum(weights[p] for p in rem_u) + scale - 1) // scale
            if cost_inc + res_lb < target_lb:
                return False, f"TREE_BOUND_LEAF_INSUFFICIENT:{nid}:{cost_inc}+{res_lb}<{target_lb}"
            return True, "OK"

        if kind == "branch":
            bcid = nd.get("branch_clause_id")
            inc_c = nd.get("include_child")
            exc_c = nd.get("exclude_child")
            if not (is_strict_int(bcid) and bcid in cand_map and bcid not in included and bcid not in excluded):
                return False, f"TREE_BAD_BRANCH_CLAUSE:{nid}:{bcid}"
            if not (is_strict_int(inc_c) and is_strict_int(exc_c)):
                return False, f"TREE_BAD_BRANCH_CHILDREN:{nid}"
            nxt_vis = visiting | {nid}
            ok_l, msg_l = verify_subtree(inc_c, included | {bcid}, excluded, nxt_vis)
            if not ok_l:
                return False, msg_l
            return verify_subtree(exc_c, included, excluded | {bcid}, nxt_vis)

        return False, f"TREE_UNKNOWN_NODE_KIND:{nid}:{kind}"

    return verify_subtree(root_id, frozenset(), frozenset(), frozenset())


def verify_t7_certificate_record(rec: dict) -> list[str]:
    errs: list[str] = []
    aid = rec.get("assertion_id", "UNKNOWN_T7_CERT")
    term = rec.get("termination_reason", "")
    ub = rec.get("feasible_witness_cost")
    lb = rec.get("verified_lb")
    ind_dual = rec.get("independent_dual_packing_value")
    basis = rec.get("lb_basis", "")
    status = rec.get("claimed_status", "")

    if status not in {"Unknown", "Feasible", "Bounded", "Optimal", "Infeasible"}:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UNKNOWN_STATUS_LABEL:{aid}:{status}")
    if ub is not None and not is_strict_int(ub):
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_NON_INT_UB:{aid}")
        ub = None
    if lb is not None and not is_strict_int(lb):
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_NON_INT_LB:{aid}")
        lb = None
    if ub is not None and lb is not None and lb > ub:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_LB_EXCEEDS_UB:{aid}")
    if status in {"Unknown", "Infeasible"} and ub is not None:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UB_PRESENT_ON_UNKNOWN_OR_INFEASIBLE:{aid}")

    if term != "EXHAUSTIVE_DFS_COMPLETED":
        if basis == "copied_from_incumbent_best_cost":
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_COPIED_INCUMBENT_LB_ON_TRUNCATED_SEARCH:{aid}")
        if lb is not None and lb > 0 and (not is_strict_int(ind_dual) or lb > ind_dual) and "search_tree_witness" not in rec:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UNVERIFIED_LB_ON_TRUNCATED_SEARCH:{aid}")

    inst = rec.get("instance")
    inst_sha = rec.get("instance_sha256", "")
    if not isinstance(inst, dict) or not isinstance(inst_sha, str) or not inst_sha:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_MISSING_BOUND_INSTANCE:{aid}")
        if status == "Optimal":
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_OPTIMAL_CLAIM:{aid}")
        if status == "Infeasible":
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INFEASIBLE_WITNESS_INVALID:{aid}")
        return errs

    u_raw = inst.get("universe_size")
    cands_raw = inst.get("candidates")
    if not is_strict_int(u_raw) or u_raw < 1 or not isinstance(cands_raw, list):
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_INSTANCE_SPEC:{aid}")
        return errs

    u_size = int(u_raw)
    full_universe = set(range(u_size))
    cand_map: dict[int, dict] = {}
    for c_obj in cands_raw:
        if not isinstance(c_obj, dict) or not is_strict_int(c_obj.get("clause_id")) or not is_strict_int(c_obj.get("cost")) or c_obj["cost"] <= 0:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_CANDIDATE_SPEC:{aid}")
            return errs
        cid = int(c_obj["clause_id"])
        pts = c_obj.get("covered_points")
        if cid in cand_map or not isinstance(pts, list) or any((not is_strict_int(p)) or p < 0 or p >= u_size for p in pts):
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_CANDIDATE_POINTS_OR_DUP_ID:{aid}")
            return errs
        cand_map[cid] = c_obj

    actual_inst_sha = canonical_t7_instance_sha256(inst)
    if actual_inst_sha != inst_sha:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INSTANCE_SHA256_MISMATCH:{aid}")

    # 1. Primal witness verification
    primal_verified = False
    if ub is not None or status in {"Feasible", "Bounded", "Optimal"}:
        pw = rec.get("primal_witness")
        if not isinstance(pw, dict) or pw.get("instance_sha256") != actual_inst_sha:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_PRIMAL_WITNESS_MISSING_OR_UNBOUND:{aid}")
        else:
            sel_ids = pw.get("selected_clause_ids")
            if (
                not isinstance(sel_ids, list)
                or any((not is_strict_int(cid)) or cid not in cand_map for cid in sel_ids)
                or len(sel_ids) != len(set(sel_ids))
            ):
                errs.append(f"EVIDENCE_RULE_VIOLATION:T7_PRIMAL_WITNESS_BAD_CLAUSE_ID:{aid}")
            else:
                covered = set()
                exact_cost = 0
                for cid in sel_ids:
                    c_obj = cand_map[cid]
                    exact_cost += int(c_obj["cost"])
                    covered.update(int(p) for p in c_obj["covered_points"])
                if covered != full_universe:
                    errs.append(f"EVIDENCE_RULE_VIOLATION:T7_PRIMAL_WITNESS_INCOMPLETE_COVER:{aid}")
                elif exact_cost != ub:
                    errs.append(f"EVIDENCE_RULE_VIOLATION:T7_PRIMAL_WITNESS_COST_MISMATCH:{aid}:witness={exact_cost}:claimed={ub}")
                else:
                    primal_verified = True

    # 2. Dual packing witness verification (valid at ALL candidate counts N)
    dual_verified_lb: int | None = None
    has_dual_field = ("dual_witness" in rec and rec["dual_witness"] is not None)
    if has_dual_field or basis == "independent_dual_packing_witness" or (lb is not None and lb > 0 and term != "EXHAUSTIVE_DFS_COMPLETED" and "search_tree_witness" not in rec):
        dw = rec.get("dual_witness")
        if not isinstance(dw, dict) or dw.get("instance_sha256") != actual_inst_sha:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_DUAL_WITNESS_MISSING_OR_UNBOUND:{aid}")
        else:
            scale = dw.get("weight_scale")
            weights = dw.get("point_weights")
            if (
                not is_strict_int(scale)
                or scale < 1
                or not isinstance(weights, list)
                or len(weights) != u_size
                or any((not is_strict_int(w)) or w < 0 for w in weights)
            ):
                errs.append(f"EVIDENCE_RULE_VIOLATION:T7_DUAL_WITNESS_INVALID_WEIGHTS:{aid}")
            else:
                packing_ok = True
                for c_obj in cands_raw:
                    lhs = sum(weights[int(p)] for p in c_obj["covered_points"])
                    rhs = scale * int(c_obj["cost"])
                    if lhs > rhs:
                        packing_ok = False
                        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_DUAL_PACKING_CONSTRAINT_VIOLATED:{aid}:clause={c_obj['clause_id']}:{lhs}>{rhs}")
                        break
                if packing_ok:
                    computed_lb = (sum(weights) + scale - 1) // scale
                    dual_verified_lb = computed_lb
                    if ind_dual is not None and (not is_strict_int(ind_dual) or computed_lb != ind_dual):
                        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_DUAL_VALUE_MISMATCH:{aid}:computed={computed_lb}:claimed={ind_dual}")
                    if lb is not None and lb > computed_lb and "search_tree_witness" not in rec and not (term == "EXHAUSTIVE_DFS_COMPLETED" and len(cands_raw) <= 16):
                        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UNVERIFIED_LB_ON_TRUNCATED_SEARCH:{aid}")

    # 3. Branch-and-bound search proof tree verification (valid at ALL candidate counts N)
    tree_proved_lb = False
    tree_proved_infeasible = False
    if "search_tree_witness" in rec and rec["search_tree_witness"] is not None:
        ok_t, msg_t = verify_t7_search_tree_witness(
            rec["search_tree_witness"],
            actual_inst_sha,
            u_size,
            cand_map,
            lb,
            prove_infeasible=(status == "Infeasible"),
        )
        if not ok_t:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_SEARCH_TREE_WITNESS:{aid}:{msg_t}")
        else:
            if status == "Infeasible":
                tree_proved_infeasible = True
            elif lb is not None:
                tree_proved_lb = True

    # 4. Direct exact subset enumeration ONLY for |C| <= 16; NEVER auto-trust self-reported exhaustive_receipt for |C| > 16!
    exact_enum_lb: int | None = None
    exact_enum_infeasible = False
    if term == "EXHAUSTIVE_DFS_COMPLETED":
        er = rec.get("exhaustive_receipt")
        if not isinstance(er, dict) or er.get("instance_sha256") != actual_inst_sha or er.get("truncated") is not False:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_EXHAUSTIVE_RECEIPT_MISSING_OR_TRUNCATED:{aid}")
        elif (
            not is_strict_int(er.get("nodes_explored"))
            or not is_strict_int(er.get("node_budget_cap"))
            or er["nodes_explored"] < 0
            or er["nodes_explored"] >= er["node_budget_cap"]
        ):
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_EXHAUSTIVE_HIT_BUDGET_CAP:{aid}")
        elif len(cands_raw) <= 16:
            best_exact = None
            for r_len in range(len(cands_raw) + 1):
                for comb in itertools.combinations(cands_raw, r_len):
                    cov = set()
                    cst = 0
                    for item in comb:
                        cst += int(item["cost"])
                        cov.update(int(p) for p in item["covered_points"])
                    if cov == full_universe:
                        if best_exact is None or cst < best_exact:
                            best_exact = cst
            if status == "Infeasible":
                if best_exact is not None:
                    errs.append(f"EVIDENCE_RULE_VIOLATION:T7_FALSE_INFEASIBLE_CLAIM:{aid}")
                else:
                    exact_enum_infeasible = True
            else:
                if best_exact is None or (lb is not None and lb > best_exact) or (status == "Optimal" and lb != best_exact):
                    errs.append(f"EVIDENCE_RULE_VIOLATION:T7_EXHAUSTIVE_LB_FALSIFIED:{aid}:true_opt={best_exact}:claimed={lb}")
                else:
                    exact_enum_lb = best_exact
        else:
            # |C| > 16: self-reported exhaustive_receipt is NOT sufficient without a verified dual_witness, search_tree_witness, or uncovered_point_witness!
            has_uncovered_pt = False
            if status == "Infeasible" and is_strict_int(rec.get("uncovered_point_witness")):
                up_cand = rec["uncovered_point_witness"]
                union_all_tmp = {int(p) for c_obj in cands_raw for p in c_obj["covered_points"]}
                has_uncovered_pt = (up_cand in full_universe and up_cand not in union_all_tmp)
            lb_backed = (lb is None or lb <= 0) or (dual_verified_lb is not None and lb <= dual_verified_lb) or tree_proved_lb
            infeas_backed = (status != "Infeasible") or has_uncovered_pt or tree_proved_infeasible
            if not (lb_backed and infeas_backed):
                errs.append(f"EVIDENCE_RULE_VIOLATION:T7_EXHAUSTIVE_OVER_16_REQUIRES_VERIFIABLE_CERTIFICATE:{aid}:num_candidates={len(cands_raw)}")

    # 5. Aggregate verified lower bound & status-level proof obligations (identical across ALL N!)
    verified_lb_max = 0
    if dual_verified_lb is not None:
        verified_lb_max = max(verified_lb_max, dual_verified_lb)
    if exact_enum_lb is not None:
        verified_lb_max = max(verified_lb_max, exact_enum_lb)
    if tree_proved_lb and lb is not None:
        verified_lb_max = max(verified_lb_max, lb)

    if lb is not None and lb > verified_lb_max:
        errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UNVERIFIED_LOWER_BOUND:{aid}:claimed_lb={lb}:verified_max={verified_lb_max}")

    if status == "Unknown":
        if term == "EXHAUSTIVE_DFS_COMPLETED":
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_UNKNOWN_FORBIDDEN_AFTER_EXHAUSTIVE:{aid}")
    elif status == "Feasible":
        if not primal_verified or ub is None:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_FEASIBLE_CLAIM:{aid}")
    elif status == "Bounded":
        if not primal_verified or ub is None or lb is None or not (0 < lb < ub) or lb > verified_lb_max:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_BOUNDED_CLAIM:{aid}")
    elif status == "Optimal":
        if basis == "copied_from_incumbent_best_cost":
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_OPTIMAL_CLAIM:{aid}")
        elif not primal_verified or ub is None or lb is None or lb != ub or verified_lb_max < ub:
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_OPTIMAL_CLAIM:{aid}")
    elif status == "Infeasible":
        up = rec.get("uncovered_point_witness")
        union_all = {int(p) for c_obj in cands_raw for p in c_obj["covered_points"]}
        uncovered_verified = is_strict_int(up) and (up in full_universe) and (up not in union_all)
        if not (uncovered_verified or exact_enum_infeasible or tree_proved_infeasible):
            errs.append(f"EVIDENCE_RULE_VIOLATION:T7_INFEASIBLE_WITNESS_INVALID:{aid}")

    return errs


def validate_evidence_assertions(assertions: list[dict], canonical_outcome_enum: dict, violations: list[str], require_fixture_flag: bool = False) -> None:
    outcome_trigger_keys = {"outcome_class", "exec_outcome", "verdict", "outcome_verdict"}
    for rec in assertions:
        aid = rec.get("assertion_id", "UNKNOWN_ASSERTION")
        ck = rec.get("claim_kind", "")
        if require_fixture_flag and rec.get("is_demo_fixture") is not True:
            violations.append(f"LEDGER_ASSERTION_MISSING_DEMO_FIXTURE_LABEL:{aid}")

        if ck == "constructive_closure" or rec.get("obl_unity_01_pass") is True:
            if (
                rec.get("evidence_mode") in {"rank_only", "output_dropped", "sham_only"}
                or rec.get("pre_rank_ast_stream_changed_task") is not True
                or rec.get("pre_rank_ast_stream_changed_learner") is not True
                or rec.get("output_consumed") is not True
                or rec.get("sham_contrast_passed") is not True
            ):
                violations.append(f"EVIDENCE_RULE_VIOLATION:RANK_ONLY_OR_UNCONSUMED_CLAIMED_AS_CLOSURE:{aid}")

        if ck == "evaluation_outcome_record" or bool(outcome_trigger_keys.intersection(rec.keys())):
            violations.extend(register_and_validate_practice_outcome(rec, canonical_outcome_enum))

        if ck == "t7_optimization_certificate":
            violations.extend(verify_t7_certificate_record(rec))

        if ck == "rollback_transition":
            w0 = rec.get("w0")
            w1 = rec.get("w1")
            prefix_ok = (rec.get("h0_is_prefix_of_h1") is True)
            if isinstance(rec.get("h0_events"), list) and isinstance(rec.get("h1_events"), list):
                h0_ev = rec["h0_events"]
                h1_ev = rec["h1_events"]
                if h1_ev[: len(h0_ev)] != h0_ev:
                    prefix_ok = False
            if (
                rec.get("k_restored") is not True
                or rec.get("a_restored") is not True
                or not prefix_ok
                or not is_strict_int(w0)
                or not is_strict_int(w1)
                or w0 < 0
                or w1 < w0
            ):
                violations.append(f"EVIDENCE_RULE_VIOLATION:ROLLBACK_INVARIANT_BROKEN:{aid}")


def evaluate_report_locator(raw_text: str, locator: str) -> str:
    if locator.startswith("json:"):
        expr = locator[len("json:") :]
        cur = json.loads(raw_text)
        for seg in expr.split("."):
            m_flt = re.match(r"^([A-Za-z0-9_]+)\[([A-Za-z0-9_]+)=([^\]]+)\]$", seg)
            if m_flt:
                arr = cur[m_flt.group(1)]
                fk, fv = m_flt.group(2), m_flt.group(3)
                matched = [item for item in arr if str(item.get(fk)) == fv]
                if len(matched) != 1:
                    return f"FILTER_MISS:{seg}"
                cur = matched[0]
            else:
                cur = cur[seg]
        return str(cur)
    if locator == "jsonl:count==11&seq0_vm_ticks==310":
        rows = [json.loads(ln) for ln in raw_text.splitlines() if ln.strip()]
        ok = (len(rows) == 11 and rows[0].get("seq") == 0 and rows[0].get("vm_ticks_spent") == 310)
        return str(ok)
    if locator.startswith("md_table_status:"):
        row_id = locator[len("md_table_status:") :]
        for ln in raw_text.splitlines():
            if f"`{row_id}`" in ln and "|" in ln:
                cols = [c.strip() for c in ln.strip().strip("|").split("|")]
                if len(cols) >= 3:
                    return cols[2]
        return f"MD_ROW_NOT_FOUND:{row_id}"
    if locator.startswith("md_contains:"):
        needle = locator[len("md_contains:") :]
        return str(needle in raw_text)
    return f"UNKNOWN_LOCATOR:{locator}"


def verify_worker_elf_binary(exp4_root: Path) -> list[str]:
    errs: list[str] = []
    worker_bin = exp4_root / "fn_g5_0" / "bin" / "c0_meta_learner_worker"
    if not worker_bin.is_file():
        return ["MISSING_WORKER_ELF"]
    wb = worker_bin.read_bytes()
    if len(wb) < 64 or not wb.startswith(b"\x7fELF\x02\x01"):
        errs.append("WORKER_NOT_ELF64_LE_BINARY")
    else:
        _, _, _, _, e_phoff, _, _, _, e_phentsize, e_phnum = struct.unpack_from("<HHIQQQIHHH", wb, 16)
        for idx in range(e_phnum):
            p_type, = struct.unpack_from("<I", wb, e_phoff + idx * e_phentsize)
            if p_type in (2, 3):  # PT_DYNAMIC=2, PT_INTERP=3
                errs.append(f"WORKER_ELF_NOT_STATIC:found_program_header_type_{p_type}")
                break
    for bad_s in [b"held_out_sealed_vault", b"H-F1", b"H-F6", b"WindowReplayReferee", b"Exp4ProofAuthority"]:
        if bad_s in wb:
            errs.append(f"WORKER_ELF_CONTAMINATED:{bad_s.decode('ascii', 'ignore')}")
    low = wb.lower()
    for htok in UNIVERSAL_FORBIDDEN_HOST_BYTES:
        if htok in low:
            errs.append("WORKER_ELF_HOST_PATH_LEAK")
    return errs


def run_audit(args: argparse.Namespace) -> tuple[int, dict]:
    exp4_root = Path(args.exp4_root).resolve()
    git_root = exp4_root.parent
    const_dir = exp4_root / "constitution"
    deliv_dir = exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables"

    if args.worker_elf_only:
        elf_errs = verify_worker_elf_binary(exp4_root)
        print(f"WORKER_ELF_GATE: violations={len(elf_errs)}")
        for v in elf_errs:
            print("  VIOLATION:", v)
        return (1 if elf_errs else 0), {"worker_elf_only": True, "violations": elf_errs}

    cl_theory_root = Path(args.cl_theory_root).resolve()
    cl_native_root = Path(args.cl_native_root).resolve()
    cl_synth_root = Path(args.cl_synth_root).resolve()
    require_git = not args.content_hash_only

    violations: list[str] = []

    # 1. 4-Way Non-Exp4 Git Isolation & Declared FN Commit Verification
    git_checks = {
        "base_to_head": "",
        "head_to_index": "",
        "index_to_worktree": "",
        "untracked_all": "",
        "untracked_exclude_standard": "",
    }
    has_fn_git = (git_root / ".git").exists()
    if not has_fn_git:
        if require_git:
            violations.append("MISSING_FN_GIT_REPOSITORY")
    else:
        for req_commit in (FROZEN_BASE_COMMIT, EXP4_R1_COMMIT, EXP4_START_COMMIT):
            if git_object_type(git_root, req_commit) != "commit":
                if require_git:
                    violations.append(f"MISSING_DECLARED_FN_GIT_COMMIT:{req_commit}")

        if git_object_type(git_root, FROZEN_BASE_COMMIT) == "commit":
            git_checks["base_to_head"] = subprocess.check_output(
                ["git", "-C", str(git_root), "diff", "--name-status", f"{FROZEN_BASE_COMMIT}..HEAD", "--", ":!exp4"],
                text=True,
            ).strip()
        git_checks["head_to_index"] = subprocess.check_output(
            ["git", "-C", str(git_root), "diff", "--cached", "--name-status", "--", ":!exp4"],
            text=True,
        ).strip()
        git_checks["index_to_worktree"] = subprocess.check_output(
            ["git", "-C", str(git_root), "diff", "--name-status", "--", ":!exp4"],
            text=True,
        ).strip()
        git_checks["untracked_all"] = subprocess.check_output(
            ["git", "-C", str(git_root), "ls-files", "--others", "--", ":!exp4"],
            text=True,
        ).strip()
        git_checks["untracked_exclude_standard"] = subprocess.check_output(
            ["git", "-C", str(git_root), "ls-files", "--others", "--exclude-standard", "--", ":!exp4"],
            text=True,
        ).strip()

        if git_checks["base_to_head"]:
            violations.append(f"NON_EXP4_BASE_TO_HEAD_MODIFIED:{git_checks['base_to_head'][:200]}")
        if git_checks["head_to_index"]:
            violations.append(f"NON_EXP4_STAGED_INDEX_MODIFIED:{git_checks['head_to_index'][:200]}")
        if git_checks["index_to_worktree"]:
            violations.append(f"NON_EXP4_WORKTREE_MODIFIED:{git_checks['index_to_worktree'][:200]}")
        if git_checks["untracked_all"] or git_checks["untracked_exclude_standard"]:
            u_str = git_checks["untracked_all"] or git_checks["untracked_exclude_standard"]
            violations.append(f"NON_EXP4_UNTRACKED_FILES:{u_str[:200]}")

    # 2. Pinned Manifest Lock & Fail-Closed HEAD Object Verification
    manifest_path = const_dir / "manifest.sha256.json"
    const_sha_path = const_dir / "constitution.sha256"
    src_manifest_path = const_dir / "source_manifest.json"
    if not manifest_path.is_file():
        violations.append("MISSING_CONSTITUTION_MANIFEST")
    else:
        actual_m_sha = sha256_file(manifest_path)
        if PINNED_MANIFEST_SHA256 != "__UNPINNED_BOOTSTRAP__" and actual_m_sha != PINNED_MANIFEST_SHA256:
            violations.append(f"MANIFEST_TAMPERED_VS_PINNED_LOCK:expected={PINNED_MANIFEST_SHA256}:actual={actual_m_sha}")

        if require_git:
            if not has_fn_git:
                violations.append("MISSING_COMMITTED_HEAD_MANIFEST_OBJECT:no_git")
            else:
                head_m_bytes = git_read_object_bytes(git_root, "HEAD:exp4/constitution/manifest.sha256.json")
                if head_m_bytes is None:
                    violations.append("MISSING_COMMITTED_HEAD_MANIFEST_OBJECT:HEAD:exp4/constitution/manifest.sha256.json")
                else:
                    head_m_sha = sha256_bytes(head_m_bytes)
                    if head_m_sha != actual_m_sha:
                        violations.append(f"MANIFEST_DIFFERS_FROM_COMMITTED_HEAD:head={head_m_sha}:worktree={actual_m_sha}")

        try:
            m_data = json.loads(manifest_path.read_text(encoding="utf-8"))
        except Exception as exc:
            m_data = {}
            violations.append(f"MANIFEST_JSON_PARSE_ERROR:{exc}")

        for req_k in REQUIRED_MANIFEST_KEYS:
            if req_k not in m_data:
                violations.append(f"MANIFEST_MISSING_REQUIRED_KEY:{req_k}")
            else:
                target_f = exp4_root / req_k
                if not target_f.is_file():
                    violations.append(f"MANIFEST_TARGET_MISSING:{req_k}")
                else:
                    f_sha = sha256_file(target_f)
                    if f_sha != m_data[req_k]:
                        violations.append(f"MANIFEST_FILE_HASH_MISMATCH:{req_k}:expected={m_data[req_k]}:actual={f_sha}")

        if not const_sha_path.is_file() or not src_manifest_path.is_file():
            violations.append("MISSING_CONSTITUTION_SHA256_OR_SOURCE_MANIFEST")
        else:
            expected_const_txt = (
                f"{actual_m_sha}  manifest.sha256.json\n"
                f"{sha256_file(src_manifest_path)}  source_manifest.json\n"
            )
            if const_sha_path.read_text(encoding="utf-8") != expected_const_txt:
                violations.append("CONSTITUTION_SHA256_INDEX_MISMATCH")

    # 3. CL Ontology Reuse Manifest & Fail-Closed CL Theory Git Object Verification
    reuse_path = const_dir / "cl_ontology_reuse_manifest.json"
    active_runtime_relpaths: set[str] = set()
    reuse = {}
    if not reuse_path.is_file():
        violations.append("MISSING_CL_ONTOLOGY_REUSE_MANIFEST")
    else:
        reuse = json.loads(reuse_path.read_text(encoding="utf-8"))
        root_map = {
            "CL_THEORY_LIB": cl_theory_root,
            "CL_NATIVE_CPP": cl_native_root,
            "CL_CPP_SYNTH": cl_synth_root,
            "FN_REPO": git_root,
        }
        cl_repo_root = cl_theory_root.parent
        has_cl_git = (cl_repo_root / ".git").exists()
        if not has_cl_git:
            if require_git:
                violations.append(f"MISSING_CL_THEORY_GIT_REPOSITORY:{cl_repo_root}")
        else:
            th_head_res = subprocess.run(["git", "-C", str(cl_repo_root), "rev-parse", "HEAD"], capture_output=True, text=True)
            th_tree_res = subprocess.run(["git", "-C", str(cl_repo_root), "rev-parse", "HEAD:contradiction_algebra_lib"], capture_output=True, text=True)
            if th_head_res.returncode != 0 or th_tree_res.returncode != 0:
                if require_git:
                    violations.append("MISSING_CL_THEORY_GIT_OBJECT:HEAD_OR_TREE")
            else:
                th_head = th_head_res.stdout.strip()
                th_tree = th_tree_res.stdout.strip()
                if th_head != EXPECTED_CL_THEORY_HEAD:
                    violations.append(f"CL_THEORY_HEAD_MISMATCH:expected={EXPECTED_CL_THEORY_HEAD}:actual={th_head}")
                if th_tree != EXPECTED_CL_THEORY_TREE:
                    violations.append(f"CL_THEORY_TREE_MISMATCH:expected={EXPECTED_CL_THEORY_TREE}:actual={th_tree}")

        entries = reuse.get("entries", [])
        if require_git:
            if has_cl_git:
                cl_specs = [
                    f"{EXPECTED_CL_THEORY_HEAD}:contradiction_algebra_lib/{e['rel_path']}"
                    for e in entries
                    if e.get("source_root_id") == "CL_THEORY_LIB"
                ]
                preload_git_blobs(cl_repo_root, cl_specs)
            if has_fn_git:
                fn_specs = [
                    f"{e['git_commit_or_tree'].split('commit:', 1)[1].strip()}:{e['rel_path']}"
                    for e in entries
                    if e.get("source_root_id") == "FN_REPO" and str(e.get("git_commit_or_tree", "")).startswith("commit:")
                ]
                preload_git_blobs(git_root, fn_specs)
        cats_seen = {e.get("artifact_category") for e in entries}
        for req_cat in ("lean_theorem", "contract_declaration", "native_reference_impl", "active_runtime_impl"):
            if req_cat not in cats_seen:
                violations.append(f"REUSE_MANIFEST_MISSING_CATEGORY:{req_cat}")

        registered_by_root_rel = {(e.get("source_root_id"), e.get("rel_path")): e for e in entries}
        found_t7_defect_notice = False

        for e in entries:
            eid = e.get("entry_id", "UNKNOWN")
            sroot = e.get("source_root_id", "")
            rel_p = e.get("rel_path", "")
            cat = e.get("artifact_category", "")
            if cat == "active_runtime_impl":
                active_runtime_relpaths.add(rel_p)

            if sroot not in root_map:
                violations.append(f"UNKNOWN_SOURCE_ROOT:{eid}:{sroot}")
                continue
            fp = root_map[sroot] / rel_p
            if not fp.is_file():
                violations.append(f"SOURCE_FILE_MISSING:{eid}:{sroot}:{rel_p}")
                continue
            live_sha = sha256_file(fp)
            if live_sha != e.get("sha256"):
                violations.append(f"SOURCE_HASH_MISMATCH:{eid}:{rel_p}:expected={e.get('sha256')}:actual={live_sha}")

            # Dual Git blob object verification in default release mode
            if require_git:
                gref = e.get("git_commit_or_tree", "")
                if sroot == "CL_THEORY_LIB" and has_cl_git:
                    blob = git_read_object_bytes(cl_repo_root, f"{EXPECTED_CL_THEORY_HEAD}:contradiction_algebra_lib/{rel_p}")
                    if blob is None:
                        violations.append(f"MISSING_CL_THEORY_GIT_BLOB:{eid}:{rel_p}")
                    elif sha256_bytes(blob) != e.get("sha256"):
                        violations.append(f"CL_THEORY_GIT_BLOB_HASH_MISMATCH:{eid}:{rel_p}")
                elif sroot == "FN_REPO" and has_fn_git and gref.startswith("commit:"):
                    c_sha = gref.split("commit:", 1)[1].strip()
                    blob = git_read_object_bytes(git_root, f"{c_sha}:{rel_p}")
                    if blob is None:
                        violations.append(f"MISSING_FN_GIT_BLOB:{eid}:{c_sha}:{rel_p}")
                    elif sha256_bytes(blob) != e.get("sha256"):
                        violations.append(f"FN_GIT_BLOB_HASH_MISMATCH:{eid}:{c_sha}:{rel_p}")

            stripped = "\n".join(strip_comments_preserve_lines(fp.read_text(encoding="utf-8", errors="replace"), fp.suffix))
            for sym in e.get("symbols", []):
                if fp.suffix in {".hpp", ".h", ".cpp", ".lean", ".cl"} and sym not in {"M01_to_M26_Index"}:
                    if not re.search(rf"\b{re.escape(sym)}\b", stripped):
                        violations.append(f"DECLARED_SYMBOL_MISSING_IN_SOURCE:{eid}:{rel_p}:{sym}")

            if cat == "native_reference_impl" and fp.suffix in {".hpp", ".h"}:
                raw_txt = fp.read_text(encoding="utf-8", errors="replace")
                inc_search = [root_map[sroot], root_map[sroot] / "include", root_map[sroot] / "build"]
                for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', raw_txt, flags=re.MULTILINE):
                    inc_f = resolve_cpp_include(fp, m.group(1), inc_search)
                    if inc_f is None:
                        violations.append(f"BROKEN_LOCAL_INCLUDE:{eid}:{rel_p}:{m.group(1)}")
                    else:
                        inc_rel = inc_f.relative_to(root_map[sroot].resolve()).as_posix()
                        if (sroot, inc_rel) not in registered_by_root_rel:
                            violations.append(f"UNREGISTERED_TRANSITIVE_INCLUDE:{eid}:{inc_rel}")
                        if inc_rel not in e.get("actual_dependencies", []):
                            violations.append(f"UNLISTED_ACTUAL_DEPENDENCY:{eid}:{inc_rel}")

            if rel_p == "include/cl_cpp_synth_engine.hpp":
                defects_joined = " ".join(e.get("known_defects", []))
                if "4096" in defects_joined and "dual_lb" in defects_joined:
                    found_t7_defect_notice = True

            if cat == "active_runtime_impl":
                usages = e.get("exp4_usage_sites", [])
                if not usages:
                    violations.append(f"ACTIVE_RUNTIME_MISSING_USAGE:{eid}")
                for u in usages:
                    ok, msg = verify_call_chain(u, git_root, e.get("symbols", []))
                    if not ok:
                        violations.append(f"ACTIVE_RUNTIME_BAD_CALLCHAIN:{eid}:{msg}")
            else:
                for u in e.get("exp4_usage_sites", []):
                    if u.startswith("active_gate:"):
                        gate_spec = u.split("active_gate:", 1)[1].strip()
                        if ":" in gate_spec:
                            g_rel, g_ln_s = gate_spec.rsplit(":", 1)
                            g_fp = (git_root / g_rel.strip()).resolve()
                            if not g_fp.is_file():
                                violations.append(f"ACTIVE_GATE_FILE_MISSING:{eid}:{g_rel}")
                            else:
                                g_lines = g_fp.read_text(encoding="utf-8", errors="replace").splitlines()
                                g_ln = int(g_ln_s)
                                if not (1 <= g_ln <= len(g_lines)):
                                    violations.append(f"ACTIVE_GATE_LINE_OOB:{eid}:{gate_spec}")
                                else:
                                    g_win = "\n".join(g_lines[max(0, g_ln - 3) : min(len(g_lines), g_ln + 3)])
                                    if fp.name not in g_win:
                                        violations.append(f"ACTIVE_GATE_TARGET_NOT_AT_LINE:{eid}:{gate_spec}:{fp.name}")

        if not found_t7_defect_notice:
            violations.append("MISSING_T7_TRUNCATED_CERTIFICATE_DEFECT_REGISTRATION")

    # 4. Protocol Change Audit Ledger, Shared Canonical Outcome Enum & Witness Verification
    ledger_path = const_dir / "protocol_change_audit_ledger.json"
    ledger = {}
    canonical_outcome_enum = {}
    if not ledger_path.is_file():
        violations.append("MISSING_PROTOCOL_CHANGE_AUDIT_LEDGER")
    else:
        ledger = json.loads(ledger_path.read_text(encoding="utf-8"))
        for req_sec in (
            "obl_unity_01_four_role_contract",
            "rollback_and_outcome_invariants",
            "t7_and_general_certificate_contract",
            "f16_clarified_task_contract",
            "statistical_and_blind_freeze_contract",
            "entries",
            "validated_evidence_assertions",
        ):
            if req_sec not in ledger:
                violations.append(f"LEDGER_MISSING_SECTION:{req_sec}")

        roi = ledger.get("rollback_and_outcome_invariants", {})
        five_split = roi.get("evaluation_outcome_five_way_split", {})
        canonical_outcome_enum = roi.get("canonical_evaluation_outcome_enum", {})
        expected_5_keys = {
            "VerifiedMatch",
            "VerifiedSemanticMismatch",
            "ResourceTimeoutOrFuelExhausted",
            "InvalidOrTrapExecution",
            "InsufficientObservation",
        }
        if set(five_split.keys()) != expected_5_keys or set(canonical_outcome_enum.keys()) != expected_5_keys:
            violations.append("LEDGER_OUTCOME_ENUM_MISMATCH_WITH_FIVE_WAY_SPLIT")

        # Verify exact b == kI128Min && r < 0 modulo exclusion is locked in SEM-CERT-01 / vm_machine_semantics_audit
        vm_aud = ledger.get("t7_and_general_certificate_contract", {}).get("vm_machine_semantics_audit", {})
        ovf_txt = str(vm_aud.get("overflow_and_domain_traps", ""))
        if "b == kI128Min && r < 0" not in ovf_txt or "r == kI128Min" in ovf_txt:
            violations.append("LEDGER_MODULO_EXCLUSION_DOMAIN_DEFECTIVE")

        if reuse:
            bp = reuse.get("baseline_pins", {})
            bc = ledger.get("baseline_commits", {})
            if bp.get("frozen_non_exp4_comparison_commit") != bc.get("frozen_non_exp4_base"):
                violations.append("CROSS_REF_MISMATCH:FROZEN_BASE_COMMIT")
            if bp.get("exp4_round2_start_commit") != bc.get("round2_review_base"):
                violations.append("CROSS_REF_MISMATCH:EXP4_START_COMMIT")

        for ce in ledger.get("entries", []):
            cid = ce.get("change_id", "UNKNOWN")
            app_st = ce.get("approval_status", "")
            imp_st = ce.get("implementation_status", "")
            ep = ce.get("actual_entrypoint", "")
            if not app_st or not imp_st:
                violations.append(f"LEDGER_MISSING_SPLIT_STATUS:{cid}")
            if imp_st in {
                "implemented_and_verified_in_6010c969",
                "implemented_in_stage1",
                "implemented_in_single_cell_stage",
                "partially_implemented_with_defects_in_6010c969",
            }:
                if ep.startswith("NONE") or "->" not in ep:
                    violations.append(f"IMPLEMENTED_ENTRY_MISSING_CALLCHAIN:{cid}:{ep}")
                else:
                    first_hop_file = ep.split("->", 1)[0].split(":", 1)[0].strip()
                    last_hop_file = ep.split("->")[-1].split("::")[0].rsplit(":", 1)[0].strip()
                    if first_hop_file.endswith((".lean", ".cl", ".md", ".json")) or last_hop_file.endswith((".lean", ".cl")):
                        violations.append(f"LEAN_OR_DOC_CLAIMED_AS_RUNTIME_IMPLEMENTED:{cid}:{ep}")
                    elif first_hop_file.endswith(".cpp"):
                        ok, msg = verify_call_chain(ep, git_root)
                        if not ok:
                            violations.append(f"LEDGER_BAD_CALLCHAIN:{cid}:{msg}")
                        if last_hop_file.endswith(".hpp") and active_runtime_relpaths and last_hop_file not in active_runtime_relpaths:
                            violations.append(f"CROSS_REF_MISSING_IN_REUSE_MANIFEST:{cid}:{last_hop_file}")
                    elif first_hop_file.endswith(".py"):
                        ok, msg = verify_call_chain(ep, git_root)
                        if not ok:
                            violations.append(f"LEDGER_BAD_PY_CALLCHAIN:{cid}:{msg}")

        validate_evidence_assertions(
            ledger.get("validated_evidence_assertions", []),
            canonical_outcome_enum,
            violations,
            require_fixture_flag=True,
        )

    if args.extra_evidence_json:
        extra_assertions = json.loads(Path(args.extra_evidence_json).read_text(encoding="utf-8"))
        validate_evidence_assertions(extra_assertions, canonical_outcome_enum, violations, require_fixture_flag=False)

    # 5. Four-Track Semantics TSV Check (32 rows; historical evidence read from fixed Git object, live worktree reports preserved)
    tsv_path = const_dir / "cl_four_track_semantics.tsv"
    live_exp4_updated_reports: set[str] = set()
    if not tsv_path.is_file():
        violations.append("MISSING_FOUR_TRACK_SEMANTICS_TSV")
    else:
        with tsv_path.open("r", encoding="utf-8", newline="") as f:
            rows = list(csv.DictReader(f, delimiter="\t"))
        if require_git and has_fn_git:
            tsv_git_specs = [
                f"{r.get('fixed_commit', '')}:{r.get('public_execution_evidence', '')}"
                for r in rows
                if r.get("public_execution_evidence") and not str(r.get("public_execution_evidence")).startswith("NONE")
            ]
            preload_git_blobs(git_root, tsv_git_specs)
        if len(rows) < 32:
            violations.append(f"FOUR_TRACK_TSV_INCOMPLETE_ROWS:{len(rows)}")
        by_obl: dict[str, set[str]] = {}
        allowed_full_verdicts = {
            "ExecutionVerified",
            "PartialCoverage",
            "FixturePathVerified",
            "PartialWithKnownDefect",
            "SourceReachable",
            "UnimplementedGap",
        }
        allowed_subscope_verdicts = {
            "ExecutionVerified",
            "SubscopeExecutionVerified",
            "FixturePathVerified",
            "ExternalHostVerified",
            "SourceReachable",
            "Unimplemented",
        }
        ledger_stages = {ce.get("target_stage") for ce in ledger.get("entries", [])} if ledger else set()

        for r_idx, row in enumerate(rows, start=2):
            oid = row.get("obligation_id", "")
            trk = row.get("track", "")
            sub_v = row.get("subscope_verdict", "")
            vst = row.get("verdict_status", "")
            chain = row.get("build_target_and_callchain", "")
            ev_path = row.get("public_execution_evidence", "")
            locator = row.get("evidence_assertion_locator", "")
            exp_val = row.get("expected_value", "")
            obs_val = row.get("observed_value", "")
            fcommit = row.get("fixed_commit", "")
            gap_txt = row.get("gap_and_search_scope", "")
            by_obl.setdefault(oid, set()).add(trk)

            if vst not in allowed_full_verdicts:
                violations.append(f"TSV_INVALID_VERDICT:row{r_idx}:{oid}:{trk}:{vst}")
            if sub_v not in allowed_subscope_verdicts:
                violations.append(f"TSV_INVALID_SUBSCOPE_VERDICT:row{r_idx}:{oid}:{trk}:{sub_v}")
            if trk in {"Exp1", "Exp2", "Exp3"} and fcommit != FROZEN_BASE_COMMIT:
                violations.append(f"TSV_WRONG_FROZEN_COMMIT:row{r_idx}:{oid}:{trk}:{fcommit}")
            if trk == "Exp4" and fcommit != EXP4_START_COMMIT:
                violations.append(f"TSV_WRONG_EXP4_COMMIT:row{r_idx}:{oid}:{trk}:{fcommit}")

            # Prevent overclaiming sub-scope verification as full-obligation ExecutionVerified when online/core part is absent
            if vst == "ExecutionVerified" and sub_v != "ExecutionVerified":
                violations.append(f"TSV_SUBSCOPE_OVERCLAIMED_AS_FULL_OBLIGATION:row{r_idx}:{oid}:{trk}")

            if vst in {"ExecutionVerified", "PartialCoverage", "FixturePathVerified", "PartialWithKnownDefect", "SourceReachable"}:
                ok, msg = verify_call_chain(chain, git_root)
                if not ok:
                    violations.append(f"TSV_BAD_CALLCHAIN:row{r_idx}:{oid}:{trk}:{msg}")
                if trk == "Exp4" and active_runtime_relpaths:
                    last_f = chain.split("->")[-1].split("::")[0].rsplit(":", 1)[0].strip()
                    if last_f.endswith(".hpp") and last_f not in active_runtime_relpaths:
                        violations.append(f"TSV_EXP4_CALLEE_UNREGISTERED_IN_MANIFEST:row{r_idx}:{last_f}")

            if sub_v in {"ExecutionVerified", "SubscopeExecutionVerified", "FixturePathVerified", "ExternalHostVerified"}:
                if not ev_path or ev_path.startswith("NONE") or not locator or locator == "NONE":
                    violations.append(f"TSV_VERIFIED_MISSING_EVIDENCE_LOCATOR:row{r_idx}:{oid}:{trk}")
                else:
                    disk_f = git_root / ev_path
                    if require_git and has_fn_git:
                        git_bytes = git_read_object_bytes(git_root, f"{fcommit}:{ev_path}")
                        if git_bytes is None:
                            violations.append(f"TSV_EVIDENCE_MISSING_IN_FIXED_COMMIT:row{r_idx}:{fcommit}:{ev_path}")
                        else:
                            hist_txt = git_bytes.decode("utf-8", errors="replace")
                            try:
                                hist_val = evaluate_report_locator(hist_txt, locator)
                            except Exception as exc:
                                hist_val = f"LOCATOR_ERROR:{exc}"
                            if exp_val != obs_val or hist_val != exp_val:
                                violations.append(
                                    f"TSV_EVIDENCE_ASSERTION_MISMATCH:row{r_idx}:{oid}:{trk}:locator={locator}:expected={exp_val}:observed={obs_val}:hist={hist_val}"
                                )
                            # For Exp4, allow live runs to update worktree report timing/metrics without clobbering historical 6010c969 verification
                            if trk == "Exp4" and disk_f.is_file():
                                if disk_f.suffix == ".json":
                                    try:
                                        json.loads(disk_f.read_text(encoding="utf-8"))
                                    except Exception as exc:
                                        violations.append(f"LIVE_EXP4_REPORT_INVALID_JSON:{ev_path}:{exc}")
                                if sha256_bytes(git_bytes) != sha256_file(disk_f):
                                    live_exp4_updated_reports.add(ev_path)
                            elif trk in {"Exp1", "Exp2", "Exp3"} and not disk_f.is_file():
                                violations.append(f"TSV_EXECUTION_ARTIFACT_NOT_FOUND:row{r_idx}:{oid}:{trk}:{ev_path}")
                    else:
                        if not disk_f.is_file():
                            violations.append(f"TSV_EXECUTION_ARTIFACT_NOT_FOUND:row{r_idx}:{oid}:{trk}:{ev_path}")
                        else:
                            disk_txt = disk_f.read_text(encoding="utf-8", errors="replace")
                            try:
                                live_val = evaluate_report_locator(disk_txt, locator)
                            except Exception as exc:
                                live_val = f"LOCATOR_ERROR:{exc}"
                            if exp_val != obs_val or live_val != exp_val:
                                violations.append(
                                    f"TSV_EVIDENCE_ASSERTION_MISMATCH:row{r_idx}:{oid}:{trk}:locator={locator}:expected={exp_val}:observed={obs_val}:live={live_val}"
                                )

            if "tests_quarantined/" in chain and vst in {"ExecutionVerified", "PartialCoverage"}:
                violations.append(f"TSV_FIXTURE_OVERCLAIMED_AS_EXECUTION_VERIFIED:row{r_idx}:{oid}:{trk}")

            if vst == "UnimplementedGap" and "Searched" not in gap_txt:
                violations.append(f"TSV_GAP_MISSING_SEARCH_SCOPE:row{r_idx}:{oid}:{trk}")

            if trk == "Exp4" and vst == "PartialWithKnownDefect":
                for stg in ("Stage 2", "Stage 3", "Stage 4", "Stage 5"):
                    if stg in gap_txt and stg.replace(" ", "") not in ledger_stages:
                        violations.append(f"TSV_STAGE_NOT_IN_PROTOCOL_LEDGER:row{r_idx}:{stg}")

        for oid, trks in by_obl.items():
            if trks != {"Exp1", "Exp2", "Exp3", "Exp4"}:
                violations.append(f"TSV_OBLIGATION_MISSING_TRACKS:{oid}:{sorted(trks)}")

    # 6. S9 Cleanroom IP Scan, Optional Worker ELF Gate, Bare Lean, and Blind Run Status
    files_scanned = 0
    for p in sorted(exp4_root.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(exp4_root).as_posix()
        if "_work_tmp/" in rel or "_sabotage_tmp/" in rel or "/__pycache__/" in f"/{rel}" or rel.startswith("fn_g5_0/bin/"):
            continue
        if p.name == "audit_g5_0_provenance.py":
            continue
        files_scanned += 1
        raw = p.read_bytes()
        low = raw.lower()

        for htok in UNIVERSAL_FORBIDDEN_HOST_BYTES:
            if htok in low:
                violations.append(f"HOST_PATH_LEAK:{rel}")

        if rel not in STAGE1_PROVENANCE_LEDGER_RELPATHS:
            for tok in FORBIDDEN_PROPRIETARY_IP_BYTES:
                if tok in low:
                    violations.append(f"IP_TOKEN:{rel}")

        if p.suffix in {".hpp", ".cpp", ".lean", ".json", ".md", ".tsv"}:
            txt = raw.decode("utf-8", errors="replace")
            for pat in FORBIDDEN_DOMAIN_ALGS:
                if re.search(pat, txt, re.IGNORECASE):
                    violations.append(f"FORBIDDEN_PAT:{rel}:{pat}")

    worker_elf_status = "DEFERRED_TO_POST_BUILD_GATE"
    if args.require_worker_elf:
        elf_errs = verify_worker_elf_binary(exp4_root)
        violations.extend(elf_errs)
        worker_elf_status = "VERIFIED_STATIC_CLEAN" if not elf_errs else "FAILED"

    for lp in sorted(const_dir.glob("*.lean")):
        ltxt = lp.read_text(encoding="utf-8")
        ltxt = re.sub(r"/-.*?-/", "", ltxt, flags=re.DOTALL)
        ltxt = re.sub(r"--[^\n]*", "", ltxt)
        if re.search(r"^\s*import\s+", ltxt, re.MULTILINE) or re.search(r"\bsorry\b", ltxt):
            violations.append(f"LEAN_IMPURITY:{lp.name}")

    proto = json.loads((const_dir / "protocol_g5_0_locked.json").read_text(encoding="utf-8"))
    if proto.get("formal_blind_run_status") != "NOT_STARTED_AWAITING_APPROVAL":
        violations.append("PROTOCOL_BLIND_RUN_STATUS_ALTERED")

    assurance_level = "DUAL_GIT_OBJECT_AND_SHA256_PINNED" if require_git else "CONTENT_HASH_ONLY_NOT_GIT_PINNED"
    release_eligible = bool(require_git and len(violations) == 0)
    non_exp4_clean = (not any(git_checks.values())) and has_fn_git

    rep = {
        "schema_version": "FN-Exp4-G5-0-Stage1-Audit-v4",
        "verification_assurance_level": assurance_level,
        "stage1_release_eligible": release_eligible,
        "historical_tsv_evidence_source": "FIXED_GIT_COMMIT_OBJECTS" if (require_git and has_fn_git) else "WORKTREE_FILES_CONTENT_ONLY",
        "exp4_live_worktree_reports_updated_vs_6010c969": sorted(live_exp4_updated_reports),
        "worker_elf_status": worker_elf_status,
        "files_scanned": files_scanned,
        "non_exp4_diff_empty": non_exp4_clean,
        "non_exp4_four_way_checks": {k: (v == "") for k, v in git_checks.items()},
        "pinned_manifest_sha256": PINNED_MANIFEST_SHA256,
        "stage1_deliverables_verified": {
            "cl_ontology_reuse_manifest": reuse_path.is_file(),
            "protocol_change_audit_ledger": ledger_path.is_file(),
            "cl_four_track_semantics_tsv": tsv_path.is_file(),
        },
        "formal_blind_run_status": proto.get("formal_blind_run_status"),
        "mandate3_blocker": proto.get("integration_blocker"),
        "total_violations": len(violations),
        "violations": violations,
    }

    if args.write_audit_json and deliv_dir.is_dir():
        (deliv_dir / "G5_0_PROVENANCE_AND_IP_AUDIT.json").write_text(
            json.dumps(rep, indent=2) + "\n", encoding="utf-8"
        )

    if not require_git:
        print("ASSURANCE_NOTICE: CONTENT_HASH_ONLY_NOT_GIT_PINNED (proves file content match only; NOT Stage-1 release-eligible)")

    print(
        f"PROVENANCE_AUDIT: assurance={assurance_level} release_eligible={release_eligible} "
        f"scanned={files_scanned} non_exp4_clean={non_exp4_clean} violations={len(violations)}"
    )
    if violations:
        for v in violations[:25]:
            print("  VIOLATION:", v)
        return 1, rep
    return 0, rep


def main() -> int:
    ap = argparse.ArgumentParser(description="Exp4 Gate G5-0 & Stage-1 Provenance Auditor")
    ap.add_argument("--exp4-root", default=str(Path(__file__).resolve().parent.parent))
    ap.add_argument(
        "--cl-theory-root",
        default=os.environ.get(
            "FN_STAGE1_CL_THEORY_ROOT",
            "/mnt/d/djbncnm/calculus_l_project/contradiction_algebra_lib",
        ),
    )
    ap.add_argument(
        "--cl-native-root",
        default=os.environ.get(
            "FN_STAGE1_CL_NATIVE_ROOT",
            "/mnt/d/djbncnm/calculus_l_project/clnet_native",
        ),
    )
    ap.add_argument(
        "--cl-synth-root",
        default=os.environ.get(
            "FN_STAGE1_CL_SYNTH_ROOT",
            "/mnt/d/djbncnm/cl_cpp_playground",
        ),
    )
    ap.add_argument("--extra-evidence-json", default="")
    ap.add_argument("--content-hash-only", action="store_true", help="Degraded content-only check without Git object verification (sets stage1_release_eligible=False)")
    ap.add_argument("--require-worker-elf", action="store_true", help="Require compiled static Worker ELF to exist and pass cleanroom ELF gate")
    ap.add_argument("--worker-elf-only", action="store_true", help="Run post-build Worker ELF cleanroom verification only")
    ap.add_argument("--write-audit-json", action="store_true")
    args = ap.parse_args()
    rc, _ = run_audit(args)
    return rc


if __name__ == "__main__":
    sys.exit(main())
