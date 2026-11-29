#!/usr/bin/env python3
"""
Stage-1 & Gate G5-0 Unified Provenance, Isolation, Call-Chain, Cross-Reference & Evidence Auditor.

Enforces:
  1. 4-way non-exp4 Git isolation vs frozen base 02c4376567116b48adee6383f82335198675fa2b:
       (a) base..HEAD committed diff outside exp4/
       (b) HEAD..index staged diff outside exp4/
       (c) index..worktree unstaged diff outside exp4/
       (d) git ls-files --others (both all and --exclude-standard) outside exp4/
  2. Pinned manifest lock check (constitution/manifest.sha256.json + constitution.sha256 + Git HEAD)
     catching simultaneous tampering of protocol/constitution + local manifest in temporary copies.
  3. Live SHA-256, Git tree, symbol existence, and transitive #include closure verification of
     constitution/cl_ontology_reuse_manifest.json across CL_THEORY_LIB, CL_NATIVE_CPP, CL_CPP_SYNTH, FN_REPO.
  4. Real C++/Python entrypoint -> #include reachability -> enclosing-function call-graph -> namespace/class
     scope & parameter-arity verified callee across all three Stage-1 deliverables (rejecting Lean-only
     claims and uncalled/dead same-name functions or overloads).
  5. Cross-deliverable referential integrity across cl_ontology_reuse_manifest.json,
     protocol_change_audit_ledger.json, and cl_four_track_semantics.tsv.
  6. Evidence registration logic rules (rejecting rank-only as constructive_closure, timeout as
     semantic_counterexample, broken rollback prefix/work invariants, and truncated T7 Optimal claims
     that copy incumbent best_cost into dual_lb without an independent dual packing witness).
  7. S9 cleanroom IP redaction, Worker static ELF cleanliness, Bare Lean 0-import/0-sorry, and
     formal_blind_run_status == NOT_STARTED_AWAITING_APPROVAL.
"""

import argparse
import csv
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

FROZEN_BASE_COMMIT = "02c4376567116b48adee6383f82335198675fa2b"
EXP4_START_COMMIT = "6010c96976eb14624b9354f7bc12631a5a8a4067"
EXPECTED_CL_THEORY_HEAD = "aba445b86984ff45ea7589ad086be3923741b698"
EXPECTED_CL_THEORY_TREE = "84c717cb5a6cc6ce27c16e9bfb178dcaa97ba144"

PINNED_MANIFEST_SHA256 = "9e7b5024c8787e1b039031a34a6fb90ea1b19e3aa00c9b7b3f9aa6d1b1d9f0a8"

REQUIRED_MANIFEST_KEYS = [
    "EXP4_V1_2_1_FROZEN_PROTOCOL.md",
    "constitution/cl_four_track_semantics.tsv",
    "constitution/cl_ontology_reuse_manifest.json",
    "constitution/dsl_meta_and_fuel_semantics.lean",
    "constitution/innate_epistemic_ledger.json",
    "constitution/kraft_meta_prefix_free_proof.lean",
    "constitution/protocol_change_audit_ledger.json",
    "constitution/protocol_g5_0_locked.json",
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
    """
    Returns (enclosing_function_name, enclosing_namespaces, enclosing_types) at target_line_1based.
    Tracks multi-line C++ function headers cleanly and never mistakes inner `if (!x.empty()) {`
    blocks for nested function definitions.
    """
    ctrl_keywords = {"if", "for", "while", "switch", "catch", "else", "do", "namespace", "struct", "class", "try"}
    brace_depth = 0
    paren_depth = 0
    scope_stack: list[tuple[int, str, str]] = []  # (depth, kind: fn|ns|type, name)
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
                        # Match identifier immediately preceding the FIRST top-level '(' (after optional alignas/attributes)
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
    # Skip struct/class definitions (not function parameter lists)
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

        # Per-hop caller->target #include reachability AND intermediate function call linkage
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

        # Same-file forward visibility check for free functions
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

        # Scope compatibility check (prevents swapping to dead_ns::same_name or DeadStruct::same_name!)
        caller_full_txt = "\n".join(caller_lines)
        for dns in def_nss:
            if dns not in caller_nss:
                if f"{dns}::" not in call_window and f"using namespace {dns}" not in caller_full_txt:
                    return False, f"CALLEE_NAMESPACE_NOT_VISIBLE_AT_CALLSITE:{dns}::{matched_sym}"
        for dty in def_tys:
            if dty != matched_sym and dty not in caller_tys:
                # Either qualified as Type::sym or invoked as obj.sym / ptr->sym
                if f"{dty}::" not in call_window and not re.search(rf"[.\->]\s*{re.escape(matched_sym)}\s*\(", call_window):
                    return False, f"CALLEE_CLASS_SCOPE_NOT_USED_AT_CALLSITE:{dty}::{matched_sym}"

        # Parameter arity check (prevents swapping to a dead 0-arg same-name function!)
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


def validate_evidence_assertions(assertions: list[dict], violations: list[str]) -> None:
    for rec in assertions:
        aid = rec.get("assertion_id", "UNKNOWN_ASSERTION")
        ck = rec.get("claim_kind", "")

        # Rule 1: Rank-only vs constructive closure (OBL-UNITY-01)
        if ck == "constructive_closure" or rec.get("obl_unity_01_pass") is True:
            if (
                rec.get("evidence_mode") == "rank_only"
                or rec.get("pre_rank_ast_stream_changed_task") is not True
                or rec.get("pre_rank_ast_stream_changed_learner") is not True
                or rec.get("output_consumed") is not True
                or rec.get("sham_contrast_passed") is not True
            ):
                violations.append(f"EVIDENCE_RULE_VIOLATION:RANK_ONLY_OR_UNCONSUMED_CLAIMED_AS_CLOSURE:{aid}")

        # Rule 2: Timeout / resource limit MUST NOT be recorded as semantic counterexample (neg > 0)
        if ck == "evaluation_outcome_record" or "exec_outcome" in rec:
            eo = str(rec.get("exec_outcome", "")).lower()
            if eo in {"timeout", "fuel_exhausted", "cpu_limit", "wall_limit", "budget_limit"}:
                if rec.get("neg_increment", 0) != 0 or rec.get("semantic_counterexample") is True:
                    violations.append(f"EVIDENCE_RULE_VIOLATION:TIMEOUT_RECORDED_AS_SEMANTIC_COUNTEREXAMPLE:{aid}")
                if rec.get("history_appended") is False or rec.get("work_charged_positive") is False:
                    violations.append(f"EVIDENCE_RULE_VIOLATION:TIMEOUT_DROPPED_HISTORY_OR_WORK:{aid}")

        # Rule 3: T7 optimization certificate & Optimal basis check
        if ck == "t7_optimization_certificate":
            term = rec.get("termination_reason", "")
            ub = rec.get("feasible_witness_cost")
            lb = rec.get("verified_lb")
            ind_dual = rec.get("independent_dual_packing_value")
            basis = rec.get("lb_basis", "")
            status = rec.get("claimed_status", "")

            if ub is not None and lb is not None and lb > ub:
                violations.append(f"EVIDENCE_RULE_VIOLATION:T7_LB_EXCEEDS_UB:{aid}")
            if term != "EXHAUSTIVE_DFS_COMPLETED":
                if basis == "copied_from_incumbent_best_cost":
                    violations.append(f"EVIDENCE_RULE_VIOLATION:T7_COPIED_INCUMBENT_LB_ON_TRUNCATED_SEARCH:{aid}")
                if lb is not None and (ind_dual is None or lb > ind_dual):
                    violations.append(f"EVIDENCE_RULE_VIOLATION:T7_UNVERIFIED_LB_ON_TRUNCATED_SEARCH:{aid}")
            if status == "Optimal":
                valid_exhaust = (term == "EXHAUSTIVE_DFS_COMPLETED" and basis == "exhaustive_search_completed")
                valid_dual = (basis == "independent_dual_packing_witness" and ind_dual is not None and ub is not None and ind_dual == ub)
                if ub is None or lb != ub or not (valid_exhaust or valid_dual):
                    violations.append(f"EVIDENCE_RULE_VIOLATION:T7_INVALID_OPTIMAL_CLAIM:{aid}")

        # Rule 4: Rollback invariant (K0, A0, H0 prefix of H1, W1 >= W0)
        if ck == "rollback_transition":
            if (
                rec.get("k_restored") is not True
                or rec.get("a_restored") is not True
                or rec.get("h0_is_prefix_of_h1") is not True
                or rec.get("w1", -1) < rec.get("w0", 0)
            ):
                violations.append(f"EVIDENCE_RULE_VIOLATION:ROLLBACK_INVARIANT_BROKEN:{aid}")


def run_audit(args: argparse.Namespace) -> tuple[int, dict]:
    exp4_root = Path(args.exp4_root).resolve()
    git_root = exp4_root.parent
    const_dir = exp4_root / "constitution"
    deliv_dir = exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables"

    cl_theory_root = Path(args.cl_theory_root).resolve()
    cl_native_root = Path(args.cl_native_root).resolve()
    cl_synth_root = Path(args.cl_synth_root).resolve()

    violations: list[str] = []

    # 1. 4-Way Non-Exp4 Git Isolation Check vs 02c4376567116b48adee6383f82335198675fa2b
    git_checks = {
        "base_to_head": "",
        "head_to_index": "",
        "index_to_worktree": "",
        "untracked_all": "",
        "untracked_exclude_standard": "",
    }
    if not (git_root / ".git").exists():
        violations.append("MISSING_GIT_REPOSITORY_METADATA")
    else:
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

    # 2. Pinned Manifest Lock Verification
    manifest_path = const_dir / "manifest.sha256.json"
    const_sha_path = const_dir / "constitution.sha256"
    src_manifest_path = const_dir / "source_manifest.json"
    if not manifest_path.is_file():
        violations.append("MISSING_CONSTITUTION_MANIFEST")
    else:
        actual_m_sha = sha256_file(manifest_path)
        if PINNED_MANIFEST_SHA256 != "__UNPINNED_BOOTSTRAP__" and actual_m_sha != PINNED_MANIFEST_SHA256:
            violations.append(f"MANIFEST_TAMPERED_VS_PINNED_LOCK:expected={PINNED_MANIFEST_SHA256}:actual={actual_m_sha}")

        if not args.skip_git_head_manifest_check and (git_root / ".git").exists():
            chk_head = subprocess.run(
                ["git", "-C", str(git_root), "cat-file", "-e", "HEAD:exp4/constitution/manifest.sha256.json"],
                capture_output=True,
            )
            if chk_head.returncode == 0:
                head_m_bytes = subprocess.check_output(
                    ["git", "-C", str(git_root), "show", "HEAD:exp4/constitution/manifest.sha256.json"]
                )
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

    # 3. CL Ontology Reuse Manifest Verification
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
        cl_git_dir = cl_theory_root.parent / ".git"
        if cl_git_dir.exists():
            th_head = subprocess.check_output(["git", "-C", str(cl_theory_root.parent), "rev-parse", "HEAD"], text=True).strip()
            th_tree = subprocess.check_output(["git", "-C", str(cl_theory_root.parent), "rev-parse", "HEAD:contradiction_algebra_lib"], text=True).strip()
            if th_head != EXPECTED_CL_THEORY_HEAD:
                violations.append(f"CL_THEORY_HEAD_MISMATCH:expected={EXPECTED_CL_THEORY_HEAD}:actual={th_head}")
            if th_tree != EXPECTED_CL_THEORY_TREE:
                violations.append(f"CL_THEORY_TREE_MISMATCH:expected={EXPECTED_CL_THEORY_TREE}:actual={th_tree}")

        entries = reuse.get("entries", [])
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

    # 4. Protocol Change Audit Ledger & Cross-Reference Check
    ledger_path = const_dir / "protocol_change_audit_ledger.json"
    ledger = {}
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

        # Cross-check baseline pins against reuse manifest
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
            if imp_st in {"implemented_and_verified_in_6010c969", "implemented_in_stage1", "partially_implemented_with_defects_in_6010c969"}:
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

        validate_evidence_assertions(ledger.get("validated_evidence_assertions", []), violations)

    if args.extra_evidence_json:
        extra_assertions = json.loads(Path(args.extra_evidence_json).read_text(encoding="utf-8"))
        validate_evidence_assertions(extra_assertions, violations)

    # 5. Four-Track Semantics TSV Check (32 rows, SourceReachable vs ExecutionVerified, Cross-Reference)
    tsv_path = const_dir / "cl_four_track_semantics.tsv"
    if not tsv_path.is_file():
        violations.append("MISSING_FOUR_TRACK_SEMANTICS_TSV")
    else:
        with tsv_path.open("r", encoding="utf-8", newline="") as f:
            rows = list(csv.DictReader(f, delimiter="\t"))
        if len(rows) < 32:
            violations.append(f"FOUR_TRACK_TSV_INCOMPLETE_ROWS:{len(rows)}")
        by_obl: dict[str, set[str]] = {}
        allowed_verdicts = {
            "ExecutionVerified",
            "FixturePathVerified",
            "ExternalHostVerified",
            "PartialWithKnownDefect",
            "SourceReachable",
            "UnimplementedGap",
        }
        ledger_stages = {ce.get("target_stage") for ce in ledger.get("entries", [])} if ledger else set()

        for r_idx, row in enumerate(rows, start=2):
            oid = row.get("obligation_id", "")
            trk = row.get("track", "")
            vst = row.get("verdict_status", "")
            chain = row.get("build_target_and_callchain", "")
            ev_path = row.get("public_execution_evidence", "")
            fcommit = row.get("fixed_commit", "")
            by_obl.setdefault(oid, set()).add(trk)

            if vst not in allowed_verdicts:
                violations.append(f"TSV_INVALID_VERDICT:row{r_idx}:{oid}:{trk}:{vst}")
            if trk in {"Exp1", "Exp2", "Exp3"} and fcommit != FROZEN_BASE_COMMIT:
                violations.append(f"TSV_WRONG_FROZEN_COMMIT:row{r_idx}:{oid}:{trk}:{fcommit}")
            if trk == "Exp4" and fcommit != EXP4_START_COMMIT:
                violations.append(f"TSV_WRONG_EXP4_COMMIT:row{r_idx}:{oid}:{trk}:{fcommit}")

            if vst in {"ExecutionVerified", "FixturePathVerified", "ExternalHostVerified", "PartialWithKnownDefect", "SourceReachable"}:
                ok, msg = verify_call_chain(chain, git_root)
                if not ok:
                    violations.append(f"TSV_BAD_CALLCHAIN:row{r_idx}:{oid}:{trk}:{msg}")
                if trk == "Exp4" and active_runtime_relpaths:
                    last_f = chain.split("->")[-1].split("::")[0].rsplit(":", 1)[0].strip()
                    if last_f.endswith(".hpp") and last_f not in active_runtime_relpaths:
                        violations.append(f"TSV_EXP4_CALLEE_UNREGISTERED_IN_MANIFEST:row{r_idx}:{last_f}")

            if vst in {"ExecutionVerified", "FixturePathVerified", "ExternalHostVerified", "PartialWithKnownDefect"}:
                if not ev_path or ev_path.startswith("NONE"):
                    violations.append(f"TSV_VERIFIED_MISSING_EXECUTION_ARTIFACT:row{r_idx}:{oid}:{trk}")
                elif not (git_root / ev_path).is_file():
                    violations.append(f"TSV_EXECUTION_ARTIFACT_NOT_FOUND:row{r_idx}:{oid}:{trk}:{ev_path}")

            if "tests_quarantined/" in chain and vst == "ExecutionVerified":
                violations.append(f"TSV_FIXTURE_OVERCLAIMED_AS_EXECUTION_VERIFIED:row{r_idx}:{oid}:{trk}")

            if vst == "UnimplementedGap":
                if "Searched" not in row.get("gap_and_search_scope", ""):
                    violations.append(f"TSV_GAP_MISSING_SEARCH_SCOPE:row{r_idx}:{oid}:{trk}")

            if trk == "Exp4" and vst == "PartialWithKnownDefect":
                gap_txt = row.get("gap_and_search_scope", "")
                for stg in ("Stage 2", "Stage 3", "Stage 4", "Stage 5"):
                    if stg in gap_txt and stg.replace(" ", "") not in ledger_stages:
                        violations.append(f"TSV_STAGE_NOT_IN_PROTOCOL_LEDGER:row{r_idx}:{stg}")

        for oid, trks in by_obl.items():
            if trks != {"Exp1", "Exp2", "Exp3", "Exp4"}:
                violations.append(f"TSV_OBLIGATION_MISSING_TRACKS:{oid}:{sorted(trks)}")

    # 6. S9 Cleanroom IP Scan, Worker ELF, Bare Lean, and Blind Run Status
    files_scanned = 0
    for p in sorted(exp4_root.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(exp4_root).as_posix()
        if "_work_tmp/" in rel or "_sabotage_tmp/" in rel or "/__pycache__/" in f"/{rel}":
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

    worker_bin = exp4_root / "fn_g5_0" / "bin" / "c0_meta_learner_worker"
    if worker_bin.exists():
        wb = worker_bin.read_bytes()
        for bad_s in [b"held_out_sealed_vault", b"H-F1", b"H-F6", b"WindowReplayReferee", b"Exp4ProofAuthority"]:
            if bad_s in wb:
                violations.append(f"WORKER_ELF_CONTAMINATED:{bad_s.decode('ascii', 'ignore')}")
    else:
        violations.append("MISSING_WORKER_ELF")

    for lp in sorted(const_dir.glob("*.lean")):
        ltxt = lp.read_text(encoding="utf-8")
        ltxt = re.sub(r"/-.*?-/", "", ltxt, flags=re.DOTALL)
        ltxt = re.sub(r"--[^\n]*", "", ltxt)
        if re.search(r"^\s*import\s+", ltxt, re.MULTILINE) or re.search(r"\bsorry\b", ltxt):
            violations.append(f"LEAN_IMPURITY:{lp.name}")

    proto = json.loads((const_dir / "protocol_g5_0_locked.json").read_text(encoding="utf-8"))
    if proto.get("formal_blind_run_status") != "NOT_STARTED_AWAITING_APPROVAL":
        violations.append("PROTOCOL_BLIND_RUN_STATUS_ALTERED")

    non_exp4_clean = not any(git_checks.values()) and (git_root / ".git").exists()
    rep = {
        "schema_version": "FN-Exp4-G5-0-Stage1-Audit-v2",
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

    print(
        f"PROVENANCE_AUDIT: scanned={files_scanned} non_exp4_clean={rep['non_exp4_diff_empty']} "
        f"violations={len(violations)}"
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
    ap.add_argument("--skip-git-head-manifest-check", action="store_true")
    ap.add_argument("--write-audit-json", action="store_true")
    args = ap.parse_args()
    rc, _ = run_audit(args)
    return rc


if __name__ == "__main__":
    sys.exit(main())
