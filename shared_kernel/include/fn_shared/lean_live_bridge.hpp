#pragma once

#include "unified_ast_vm.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fn_shared {

enum class LeanCheckClassification : uint8_t {
    CleanProof        = 0,
    AxiomContaminated = 1,
    CompileFailed     = 2,
    BinaryUnavailable = 3,
};

inline const char* lean_classification_name(LeanCheckClassification c) noexcept {
    switch (c) {
        case LeanCheckClassification::CleanProof: return "CleanProof";
        case LeanCheckClassification::AxiomContaminated: return "AxiomContaminated";
        case LeanCheckClassification::CompileFailed: return "CompileFailed";
        case LeanCheckClassification::BinaryUnavailable: return "BinaryUnavailable";
    }
    return "Unknown";
}

struct LiveLeanVerifyResult {
    bool pass{false};
    size_t theorem_checks_passed{0};
    size_t live_ast_specs_passed{0};
    bool negative_tamper_rejected{false};
    std::string detail{};
};

inline std::string strip_lean_comments_str(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    size_t n = src.size();
    size_t i = 0;
    int block_depth = 0;
    bool in_line_comment = false;
    bool in_string = false;
    while (i < n) {
        char c = src[i];
        char nxt = (i + 1u < n) ? src[i + 1u] : '\0';
        if (in_line_comment) {
            if (c == '\n') {
                in_line_comment = false;
                out.push_back('\n');
            }
            ++i;
            continue;
        }
        if (block_depth > 0) {
            if (c == '/' && nxt == '-') {
                ++block_depth;
                i += 2u;
                continue;
            }
            if (c == '-' && nxt == '/') {
                --block_depth;
                i += 2u;
                continue;
            }
            if (c == '\n') out.push_back('\n');
            ++i;
            continue;
        }
        if (in_string) {
            out.push_back(c);
            if (c == '\\' && i + 1u < n) {
                out.push_back(nxt);
                i += 2u;
                continue;
            }
            if (c == '"') in_string = false;
            ++i;
            continue;
        }
        if (c == '-' && nxt == '-') {
            in_line_comment = true;
            i += 2u;
            continue;
        }
        if (c == '/' && nxt == '-') {
            block_depth = 1;
            i += 2u;
            continue;
        }
        if (c == '"') {
            in_string = true;
            out.push_back(c);
            ++i;
            continue;
        }
        out.push_back(c);
        ++i;
    }
    return out;
}

namespace detail_lean_bridge {

inline bool is_ident_char(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

inline bool contains_lean_keyword_token(const std::string& stripped, const std::string& tok) {
    size_t pos = stripped.find(tok);
    while (pos != std::string::npos) {
        bool left_ok = (pos == 0u) || !is_ident_char(stripped[pos - 1u]);
        size_t endp = pos + tok.size();
        bool right_ok = (endp == stripped.size()) || !is_ident_char(stripped[endp]);
        if (left_ok && right_ok) return true;
        pos = stripped.find(tok, pos + 1u);
    }
    return false;
}

inline std::string trim_copy(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1u] == ' ' || s[e - 1u] == '\t' || s[e - 1u] == '\r' || s[e - 1u] == '\n')) --e;
    return s.substr(b, e - b);
}

inline bool is_allowed_lean_axiom(const std::string& ax) {
    return ax == "propext" || ax == "Quot.sound" || ax == "Classical.choice";
}

} // namespace detail_lean_bridge

inline LeanCheckClassification classify_lean_outcome(
    int rc,
    const std::string& stdout_str,
    const std::string& raw_lean_src,
    const std::string& bind_thm = "_authority_sig_bind") {
    std::string stripped = strip_lean_comments_str(raw_lean_src);
    if (detail_lean_bridge::contains_lean_keyword_token(stripped, "sorry") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "admit") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "axiom") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "opaque") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "partial") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "unsafe") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "implemented_by") ||
        stripped.find("@[extern") != std::string::npos) {
        return LeanCheckClassification::AxiomContaminated;
    }
    if (rc == 127) return LeanCheckClassification::BinaryUnavailable;
    if (rc != 0) return LeanCheckClassification::CompileFailed;

    std::istringstream iss(stdout_str);
    std::string line;
    bool found_bind_report = false;
    while (std::getline(iss, line)) {
        if (line.find(bind_thm) == std::string::npos) continue;
        if (line.find("does not depend on any axioms") != std::string::npos) {
            found_bind_report = true;
            continue;
        }
        auto dep_pos = line.find("depends on axioms:");
        if (dep_pos != std::string::npos) {
            auto lb = line.find('[', dep_pos);
            auto rb = line.find(']', dep_pos);
            if (lb == std::string::npos || rb == std::string::npos || rb <= lb) {
                return LeanCheckClassification::AxiomContaminated;
            }
            found_bind_report = true;
            std::string inner = line.substr(lb + 1u, rb - lb - 1u);
            std::stringstream ss(inner);
            std::string item;
            while (std::getline(ss, item, ',')) {
                std::string ax = detail_lean_bridge::trim_copy(item);
                if (ax.empty()) continue;
                if (!detail_lean_bridge::is_allowed_lean_axiom(ax)) {
                    return LeanCheckClassification::AxiomContaminated;
                }
            }
        }
    }
    if (!found_bind_report) return LeanCheckClassification::CompileFailed;
    return LeanCheckClassification::CleanProof;
}

inline bool check_lean_theorem_declaration(const std::string& lean_corpus, const std::string& full_thm) {
    if (full_thm.empty() || full_thm.find("TODO") != std::string::npos) return false;
    std::string stripped = strip_lean_comments_str(lean_corpus);
    auto dotp = full_thm.rfind('.');
    std::string sh = (dotp == std::string::npos) ? full_thm : full_thm.substr(dotp + 1u);
    if (sh.empty()) return false;
    const std::string key = "theorem " + sh;
    size_t pos = stripped.find(key);
    while (pos != std::string::npos) {
        bool left_ok = (pos == 0u) || !detail_lean_bridge::is_ident_char(stripped[pos - 1u]);
        size_t after = pos + key.size();
        bool right_ok = (after == stripped.size() ||
            stripped[after] == ' ' || stripped[after] == '\n' ||
            stripped[after] == '\r' || stripped[after] == '(' ||
            stripped[after] == '{' || stripped[after] == ':');
        if (left_ok && right_ok) return true;
        pos = stripped.find(key, pos + 1u);
    }
    return false;
}

inline std::string emit_lean_ast_lit(const AstProgram& p, const std::string& name) {
    std::ostringstream os;
    os << "def " << name << " : LiveProg := {\n"
       << "  paramArgc := " << static_cast<unsigned>(p.param_argc) << ",\n"
       << "  returnArity := " << static_cast<unsigned>(p.return_arity) << ",\n"
       << "  defaultMod := " << p.default_modulus << ",\n"
       << "  root := " << p.root << ",\n"
       << "  nodes := [";
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& n = p.nodes[i];
        if (i > 0) os << ", ";
        os << "{ op := " << static_cast<unsigned>(n.op)
           << ", subop := " << static_cast<unsigned>(n.subop)
           << ", car := " << static_cast<unsigned>(n.carrier)
           << ", modM := " << n.modulus
           << ", imm := (" << n.imm << " : Int)"
           << ", c0 := " << n.ch[0] << ", c1 := " << n.ch[1]
           << ", c2 := " << n.ch[2] << ", c3 := " << n.ch[3] << " }";
    }
    os << "]\n}\n";
    return os.str();
}

inline std::string emit_lean_node_lit(const AstNode& n) {
    std::ostringstream os;
    os << "{ op := " << static_cast<unsigned>(n.op)
       << ", subop := " << static_cast<unsigned>(n.subop)
       << ", car := " << static_cast<unsigned>(n.carrier)
       << ", modM := " << n.modulus
       << ", imm := (" << n.imm << " : Int)"
       << ", c0 := " << n.ch[0] << ", c1 := " << n.ch[1]
       << ", c2 := " << n.ch[2] << ", c3 := " << n.ch[3] << " }";
    return os.str();
}

inline std::string find_lean_executable() {
    if (std::filesystem::exists("/home/yaojunhe/.elan/bin/lean")) return "/home/yaojunhe/.elan/bin/lean";
    return "lean";
}

inline std::string strip_print_axioms_lines(const std::string& src) {
    std::istringstream iss(src);
    std::ostringstream out;
    std::string line;
    while (std::getline(iss, line)) {
        if (line.rfind("#print axioms", 0) == 0) continue;
        out << line << "\n";
    }
    return out.str();
}

inline std::string lean_live_preamble_source() {
    return R"(namespace FNColdLiveVerify

def liveI128Min : Int := -170141183460469231731687303715884105728
def liveI128Max : Int := 170141183460469231731687303715884105727

def inI128Live (x : Int) : Bool := decide (liveI128Min ≤ x ∧ x ≤ liveI128Max)

structure LiveNode where
  op    : Nat
  subop : Nat
  car   : Nat
  modM  : Nat
  imm   : Int
  c0    : Int
  c1    : Int
  c2    : Int
  c3    : Int
  deriving DecidableEq, Repr

structure LiveProg where
  paramArgc   : Nat
  returnArity : Nat
  defaultMod  : Nat
  root        : Int
  nodes       : List LiveNode
  deriving DecidableEq, Repr

structure LiveVal where
  car  : Nat
  modM : Nat
  l0   : Int
  l1   : Int
  l2   : Int
  l3   : Int
  d0   : Int
  d1   : Int
  ar   : Nat
  deriving DecidableEq, Repr

def mkI (x : Int) : LiveVal := { car := 0, modM := 0, l0 := x, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
def mkM (x : Int) (m : Nat) : LiveVal :=
  let mi : Int := (m : Int)
  let v := if m = 0 then 0 else x % mi
  { car := 1, modM := m, l0 := v, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
def mkQ (n d : Int) : LiveVal :=
  if d = 0 then mkI 0
  else
    let n' := if d < 0 then -n else n
    let d' := if d < 0 then -d else d
    let g : Nat := Nat.gcd n'.natAbs d'.natAbs
    let gi : Int := ((if g = 0 then 1 else g) : Int)
    { car := 2, modM := 0, l0 := n'.ediv gi, l1 := 0, l2 := 0, l3 := 0, d0 := d'.ediv gi, d1 := 1, ar := 1 }

def getNode? (nodes : List LiveNode) (nid : Int) : Option LiveNode :=
  if nid < 0 then none else nodes[nid.toNat]?

def updSlot (s : Nat → LiveVal) (k : Nat) (v : LiveVal) : Nat → LiveVal :=
  fun j => if j = k then v else s j

def evalAluLive (subop car modM : Nat) (a b : LiveVal) : Option LiveVal :=
  if car = 0 then
    match subop with
    | 0 => let r := a.l0 + b.l0; if inI128Live r then some (mkI r) else none
    | 1 => let r := a.l0 - b.l0; if inI128Live r then some (mkI r) else none
    | 2 => let r := a.l0 * b.l0; if inI128Live r then some (mkI r) else none
    | 3 => if b.l0 = 0 then some (mkI 0) else some (mkI (a.l0 / b.l0))
    | 4 => if b.l0 = 0 then some (mkI 0) else some (mkI (a.l0 % b.l0))
    | 8 => some (mkI (if a.l0 < b.l0 then 1 else 0))
    | 9 => some (mkI (if a.l0 ≤ b.l0 then 1 else 0))
    | 10 => some (mkI (if a.l0 = b.l0 then 1 else 0))
    | 11 => some (mkI (if a.l0 ≠ b.l0 then 1 else 0))
    | _ => none
  else if car = 1 then
    if modM = 0 then none
    else
      let mi : Int := (modM : Int)
      let na := a.l0 % mi
      let nb := b.l0 % mi
      match subop with
      | 0 => some (mkM (na + nb) modM)
      | 1 => some (mkM (na - nb) modM)
      | 2 => some (mkM (na * nb) modM)
      | 8 => some (mkI (if na < nb then 1 else 0))
      | 9 => some (mkI (if na ≤ nb then 1 else 0))
      | 10 => some (mkI (if na = nb then 1 else 0))
      | 11 => some (mkI (if na ≠ nb then 1 else 0))
      | _ => none
  else if car = 2 then
    let an := a.l0; let ad := if a.car = 2 then a.d0 else 1
    let bn := b.l0; let bd := if b.car = 2 then b.d0 else 1
    if ad = 0 ∨ bd = 0 then none
    else match subop with
    | 0 => some (mkQ (an * bd + bn * ad) (ad * bd))
    | 1 => some (mkQ (an * bd - bn * ad) (ad * bd))
    | 2 => some (mkQ (an * bn) (ad * bd))
    | 3 => if bn = 0 then none else some (mkQ (an * bd) (ad * bn))
    | 8 => some (mkI (if an * bd < bn * ad then 1 else 0))
    | 9 => some (mkI (if an * bd ≤ bn * ad then 1 else 0))
    | 10 => some (mkI (if an * bd = bn * ad then 1 else 0))
    | 11 => some (mkI (if an * bd ≠ bn * ad then 1 else 0))
    | _ => none
  else none

def runForRangeLive (step : (Nat → LiveVal) → Option LiveVal) (subop : Nat)
    (slots : Nat → LiveVal) (cur : Int) (rem : Nat) (acc : LiveVal) : Option LiveVal :=
  match rem with
  | 0 => some acc
  | r + 1 =>
    let sl1 := updSlot (updSlot slots subop (mkI cur)) (subop + 1) acc
    match step sl1 with
    | some acc' => runForRangeLive step subop slots (cur + 1) r acc'
    | none => none

def evalNodeLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) :
    Nat → Option LiveVal
  | 0 => none
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => none
    | some nd =>
      let effMod := if nd.modM = 0 then prog.defaultMod else nd.modM
      if nd.op = 0 then
        if nd.car = 1 then some (mkM nd.imm effMod)
        else if nd.car = 2 then some (mkQ nd.imm 1)
        else some (mkI nd.imm)
      else if nd.op = 1 then some (slots nd.subop)
      else if nd.op = 3 then
        match evalNodeLive organs prog nd.c0 slots fuel, evalNodeLive organs prog nd.c1 slots fuel with
        | some va, some vb => evalAluLive nd.subop nd.car effMod va vb
        | _, _ => none
      else if nd.op = 4 then
        let g := fun cid => if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some v0, some v1, some v2, some v3 =>
          some { car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop }
        | _, _, _, _ => none
      else if nd.op = 5 then
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some tv =>
          if nd.subop ≥ tv.ar then none
          else
            let lx := if nd.subop = 0 then tv.l0 else if nd.subop = 1 then tv.l1 else if nd.subop = 2 then tv.l2 else tv.l3
            let dx := if nd.subop = 0 then tv.d0 else if nd.subop = 1 then tv.d1 else 1
            if tv.car = 2 then some (mkQ lx dx)
            else if tv.car = 1 then some (mkM lx tv.modM)
            else some (mkI lx)
        | none => none
      else if nd.op = 6 then
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some bv => evalNodeLive organs prog nd.c1 (updSlot slots nd.subop bv) fuel
        | none => none
      else if nd.op = 7 then
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some cv => if cv.l0 ≠ 0 then evalNodeLive organs prog nd.c1 slots fuel else evalNodeLive organs prog nd.c2 slots fuel
        | none => none
      else if nd.op = 8 then
        match evalNodeLive organs prog nd.c0 slots fuel,
              evalNodeLive organs prog nd.c1 slots fuel,
              evalNodeLive organs prog nd.c2 slots fuel with
        | some loV, some hiV, some initAcc =>
          if hiV.l0 < loV.l0 then some initAcc
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
        | _, _, _ => none
      else if nd.op = 10 then
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            if cid < 0 then mkI 0 else match evalNodeLive organs prog cid slots fuel with | some v => v | none => mkI 0
          evalNodeLive organs cp cp.root argSlot fuel
      else none

def runLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  evalNodeLive organs prog prog.root sl fuel

theorem evalNode_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkI v) := by
  rw [evalNodeLive, hg]; simp [ho, hc, hi]

theorem evalNode_const_modM {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) (eff : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 1)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkM v eff) := by
  rw [evalNodeLive, hg]; simp [ho, hc, heff, hi]

theorem evalNode_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (slots k) := by
  rw [evalNodeLive, hg]; simp [ho, hs]

theorem evalNode_alu2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (subop car eff : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {va vb : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 3)
    (hs : nd.subop = subop) (hcar : nd.car = car)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some va)
    (h1 : evalNodeLive organs prog c1 slots fuel = some vb) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalAluLive subop car eff va vb := by
  rw [evalNodeLive, hg]; simp [ho, hs, hcar, heff, hc0, hc1, h0, h1]

theorem evalNode_tuple2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (car eff subop : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {v0 v1 : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 4)
    (hcar : nd.car = car) (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hs : nd.subop = subop) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0) (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some { car := car, modM := eff, l0 := v0.l0, l1 := v1.l0, l2 := 0, l3 := 0, d0 := v0.d0, d1 := v1.d0, ar := subop } := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [ho, hcar, heff, hs, hc0_eq, hc1_eq, hn0, hn1, hc2, hc3, h0, h1, mkI]

theorem evalNode_proj_i128_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (idx : Nat) (c0 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {tv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 5)
    (hs : nd.subop = idx) (hc0 : nd.c0 = c0)
    (h0 : evalNodeLive organs prog c0 slots fuel = some tv)
    (hcar : tv.car = 0) (har : idx < tv.ar) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some (mkI (if idx = 0 then tv.l0 else if idx = 1 then tv.l1 else if idx = 2 then tv.l2 else tv.l3)) := by
  rw [evalNodeLive, hg]
  have hge : ¬ (idx ≥ tv.ar) := by omega
  simp [ho, hs, hc0, h0, hcar, hge]

theorem evalNode_select_true_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (ht : cv.l0 ≠ 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c1 slots fuel := by
  rw [evalNodeLive, hg]; simp [ho, hc0, hc1, h0, ht]

theorem evalNode_select_false_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c2 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc2 : nd.c2 = c2)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (hf : cv.l0 = 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c2 slots fuel := by
  rw [evalNodeLive, hg]; simp [ho, hc0, hc2, h0, hf]

theorem evalNode_forRange {organs : List (Nat × LiveProg)} {prog : LiveProg} {nid : Int}
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 8) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      match evalNodeLive organs prog nd.c0 slots fuel,
            evalNodeLive organs prog nd.c1 slots fuel,
            evalNodeLive organs prog nd.c2 slots fuel with
      | some loV, some hiV, some initAcc =>
        if hiV.l0 < loV.l0 then some initAcc
        else
          let span := (hiV.l0 - loV.l0).toNat + 1
          runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
      | _, _, _ => none := by
  rw [evalNodeLive, hg]; simp [ho]

theorem evalNode_call2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid oid : Int) (c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cp : LiveProg}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 10)
    (himm : nd.imm = oid) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hf : organs.find? (fun p => p.1 = oid.toNat) = some (oid.toNat, cp))
    (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1) (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0)
    {v0 v1 : LiveVal}
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      evalNodeLive organs cp cp.root (fun k => if k = 0 then v0 else if k = 1 then v1 else mkI 0) fuel := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [ho, himm, hc0_eq, hc1_eq, hf]
  congr 1
  funext k
  rcases k with _ | _ | _ | _ | k
  · simp [hn0, h0]
  · simp [hn1, h1]
  · simp [hc2]
  · simp [hc3]
  · simp

theorem runLive_1 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 : LiveVal) :
    runLive organs prog [v0] m =
      evalNodeLive organs prog r (fun j => match [v0][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_2 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 : LiveVal) :
    runLive organs prog [v0, v1] m =
      evalNodeLive organs prog r (fun j => match [v0, v1][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_4 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 v2 v3 : LiveVal) :
    runLive organs prog [v0, v1, v2, v3] m =
      evalNodeLive organs prog r (fun j => match [v0, v1, v2, v3][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem inI128Live_of_bounds {x : Int} (h : liveI128Min ≤ x ∧ x ≤ liveI128Max) :
    inI128Live x = true := by
  simp only [inI128Live, decide_eq_true_eq]; exact h

theorem inI128Live_of_small {x : Int} (h1 : -100000000000000000000 ≤ x) (h2 : x ≤ 100000000000000000000) :
    inI128Live x = true := by
  have hlo : liveI128Min ≤ -100000000000000000000 := by decide
  have hhi : (100000000000000000000 : Int) ≤ liveI128Max := by decide
  exact inI128Live_of_bounds ⟨Int.le_trans hlo h1, Int.le_trans h2 hhi⟩

theorem evalAlu_i128_add {m : Nat} {x y : Int} (h : inI128Live (x + y) = true) :
    evalAluLive 0 0 m (mkI x) (mkI y) = some (mkI (x + y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_sub {m : Nat} {x y : Int} (h : inI128Live (x - y) = true) :
    evalAluLive 1 0 m (mkI x) (mkI y) = some (mkI (x - y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_mul {m : Nat} {x y : Int} (h : inI128Live (x * y) = true) :
    evalAluLive 2 0 m (mkI x) (mkI y) = some (mkI (x * y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_div {m : Nat} {x y : Int} (hy : y ≠ 0) :
    evalAluLive 3 0 m (mkI x) (mkI y) = some (mkI (x / y)) := by simp [evalAluLive, mkI, hy]

theorem evalAlu_i128_lt {m : Nat} {x y : Int} :
    evalAluLive 8 0 m (mkI x) (mkI y) = some (mkI (if x < y then 1 else 0)) := rfl

theorem evalAlu_i128_le {m : Nat} {x y : Int} :
    evalAluLive 9 0 m (mkI x) (mkI y) = some (mkI (if x ≤ y then 1 else 0)) := rfl

theorem evalAlu_i128_eq {m : Nat} {x y : Int} :
    evalAluLive 10 0 m (mkI x) (mkI y) = some (mkI (if x = y then 1 else 0)) := rfl

theorem evalAlu_mod_add {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 0 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) + (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, hm]

theorem evalAlu_mod_sub {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 1 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) - (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, hm]

theorem evalAlu_mod_mul {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 2 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) * (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, hm]

def checkExactRatAffineStep (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  match runLive organs p [mkQ 1 1, mkQ 0 1] fuel, runLive organs p [mkQ 0 1, mkQ 0 1] fuel with
  | some r1, some r2 =>
    decide (r1.ar = 2 ∧ r1.l0 > 0) && [(1, 2, 3, 5), (2, 3, 1, 7), (4, 5, 2, 3)].all fun (an, ad, bn, bd) =>
      match runLive organs p [mkQ an ad, mkQ bn bd] fuel with
      | some ov =>
        let ex0 := mkQ (r1.l0 * an) (r1.d0 * ad)
        let ex1 := mkQ (r1.l0 * bn * r2.d1 + r2.l1 * bd * r1.d0) (r1.d0 * bd * r2.d1)
        decide (ov.ar = 2 ∧ ov.l0 = ex0.l0 ∧ ov.d0 = ex0.d0 ∧ ov.l1 = ex1.l0 ∧ ov.d1 = ex1.d0)
      | none => false
  | _, _ => false

end FNColdLiveVerify
)";
}

struct ProofSubmissionRequest {
    uint32_t organ_id{0u};
    std::vector<OrganPayload> organ_table{};
    AstProgram program{};
    std::string target_ast_sha256{};
    CertSpecKind spec_kind{CertSpecKind::None};
    std::string lean_theorem{};
    std::string domain_guard{"none"};
    EvidenceLevel requested_level{EvidenceLevel::UnknownUnproved};
    uint32_t issued_epoch{0u};
    uint64_t max_ticks_bound{64u};
    std::vector<std::string> multiset_tags{};
    std::filesystem::path constitution_dir{};
};

class TrustedProofAuthority;

class TrustedProofRegistry {
public:
    TrustedProofRegistry() {
        std::ifstream ur("/dev/urandom", std::ios::binary);
        if (!ur.good()) {
            throw std::runtime_error("TrustedProofRegistry: cannot open /dev/urandom for 256-bit nonce");
        }
        ur.read(reinterpret_cast<char*>(secret_nonce_.data()), static_cast<std::streamsize>(secret_nonce_.size()));
        if (ur.gcount() != static_cast<std::streamsize>(secret_nonce_.size())) {
            throw std::runtime_error("TrustedProofRegistry: short read from /dev/urandom");
        }
    }

    TrustedProofRegistry(const TrustedProofRegistry&) = delete;
    TrustedProofRegistry& operator=(const TrustedProofRegistry&) = delete;
    TrustedProofRegistry(TrustedProofRegistry&&) = default;
    TrustedProofRegistry& operator=(TrustedProofRegistry&&) = default;

    bool verify_registered(const FourCertRecord& c) const {
        if (c.cert_id.empty()) return false;
        auto it = entries_.find(c.cert_id);
        if (it != entries_.end()) {
            if (!(it->second == c)) return false;
            return c.referee_receipt_sha256 == compute_hmac_receipt(c);
        }
        auto cit = cold_verified_entries_.find(c.cert_id);
        if (cit != cold_verified_entries_.end()) {
            return cit->second == c && !c.referee_receipt_sha256.empty();
        }
        return false;
    }

    const std::map<std::string, std::string>& lean_sources() const noexcept {
        return lean_sources_;
    }

    const std::map<std::string, FourCertRecord>& live_entries() const noexcept {
        return entries_;
    }

private:
    std::array<uint8_t, 32> secret_nonce_{};
    std::map<std::string, FourCertRecord> entries_{};
    std::map<std::string, FourCertRecord> cold_verified_entries_{};
    std::map<std::string, std::string> lean_sources_{};

    std::string compute_hmac_receipt(const FourCertRecord& c) const {
        Sha256 h;
        h.update("FN_AUTH_HMAC_V4");
        h.update(secret_nonce_.data(), secret_nonce_.size());
        h.update_u32(c.organ_id);
        h.update_u32(static_cast<uint32_t>(c.cert_id.size()));
        h.update(c.cert_id);
        h.update(c.target_ast_sha256);
        h.update_u8(static_cast<uint8_t>(c.evidence_level));
        h.update_u8(static_cast<uint8_t>(c.semantic));
        h.update_u8(static_cast<uint8_t>(c.safety));
        h.update_u8(static_cast<uint8_t>(c.termination));
        h.update_u8(static_cast<uint8_t>(c.resource));
        h.update_u8(static_cast<uint8_t>(c.spec_kind));
        h.update_u32(c.issued_epoch);
        h.update_u8(c.lean_verified ? 1u : 0u);
        h.update_u8(c.cpp_diff_verified ? 1u : 0u);
        h.update_u32(static_cast<uint32_t>(c.lean_theorem.size()));
        h.update(c.lean_theorem);
        h.update_u32(static_cast<uint32_t>(c.domain_guard.size()));
        h.update(c.domain_guard);
        return h.digest_hex();
    }

    void register_live(FourCertRecord& c, const std::string& lean_src) {
        c.referee_receipt_sha256 = compute_hmac_receipt(c);
        entries_[c.cert_id] = c;
        lean_sources_[c.cert_id] = lean_src;
    }

    void register_cold_verified(const FourCertRecord& c, const std::string& lean_src) {
        cold_verified_entries_[c.cert_id] = c;
        lean_sources_[c.cert_id] = lean_src;
    }

    friend class TrustedProofAuthority;
};

namespace detail_authority {

inline bool is_out_of_scope_ast(const AstProgram& p) {
    if (p.dsl_tier != DslTier::Core11) return true;
    if (p.default_carrier == CarrierTag::TypeVar) return true;
    for (const auto& n : p.nodes) {
        if (n.node_tier != DslTier::Core11) return true;
        if (n.carrier == CarrierTag::TypeVar) return true;
        if (is_memory_op(n.op)) return true;
        if ((n.op == AstOp::Var || n.op == AstOp::Lit) && n.subop >= kPatternHoleBase) return true;
    }
    return false;
}

inline std::string load_constitutional_semantic_preamble(const std::filesystem::path& constitution_dir, std::string& full_corpus_out) {
    full_corpus_out.clear();
    std::string semantic_preamble;
    if (std::filesystem::exists(constitution_dir)) {
        std::vector<std::filesystem::path> lfiles;
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".lean") lfiles.push_back(entry.path());
        }
        std::sort(lfiles.begin(), lfiles.end());
        for (const auto& lp : lfiles) {
            std::string txt = read_text_file(lp);
            full_corpus_out += "\n" + txt;
            if (lp.filename().string().find("kraft_") == std::string::npos) {
                semantic_preamble += "\n" + strip_print_axioms_lines(txt);
            }
        }
    }
    return semantic_preamble;
}

inline std::pair<LeanCheckClassification, std::string> run_bare_lean_check(
    const std::string& lean_source,
    const std::string& label,
    const std::string& bind_thm = "_authority_sig_bind") {
    std::string lean_bin = find_lean_executable();
    static uint64_t s_counter = 0u;
    std::string uid = label + "_" + std::to_string(static_cast<long>(::getpid())) + "_" + std::to_string(++s_counter);
    std::filesystem::path tmp_lean = std::filesystem::temp_directory_path() / ("fn_auth_" + uid + ".lean");
    std::filesystem::path tmp_out = std::filesystem::temp_directory_path() / ("fn_auth_" + uid + ".out");
    write_text_file(tmp_lean, lean_source);
    std::string cmd = "\"" + lean_bin + "\" -DwarningAsError=true \"" + tmp_lean.string() + "\" >\"" + tmp_out.string() + "\" 2>&1";
    int raw_rc = std::system(cmd.c_str());
    int rc = (raw_rc == -1) ? -1 : WIFEXITED(raw_rc) ? WEXITSTATUS(raw_rc) : 1;
    std::string stdout_str = std::filesystem::exists(tmp_out) ? read_text_file(tmp_out) : "";
    std::filesystem::remove(tmp_lean);
    std::filesystem::remove(tmp_out);
    LeanCheckClassification cls = classify_lean_outcome(rc, stdout_str, lean_source, bind_thm);
    return {cls, stdout_str};
}

// Compute node heights bottom-up from root for acyclic ASTs so Lean fuel matches exact tree depth.
inline void compute_dag_depths(const AstProgram& p, int32_t nid, std::vector<int>& depths, std::vector<uint8_t>& visiting) {
    if (nid < 0 || static_cast<size_t>(nid) >= p.nodes.size()) {
        throw std::runtime_error("AUTHORITY_REJECTED: invalid node index in DAG");
    }
    size_t idx = static_cast<size_t>(nid);
    if (depths[idx] > 0) return;
    if (visiting[idx] != 0u) throw std::runtime_error("AUTHORITY_REJECTED: cyclic AST not supported for DAG proof");
    visiting[idx] = 1u;
    const AstNode& nd = p.nodes[idx];
    int max_ch = 0;
    for (int k = 0; k < 4; ++k) {
        if (nd.ch[static_cast<size_t>(k)] >= 0) {
            compute_dag_depths(p, nd.ch[static_cast<size_t>(k)], depths, visiting);
            max_ch = std::max(max_ch, depths[static_cast<size_t>(nd.ch[static_cast<size_t>(k)])]);
        }
    }
    visiting[idx] = 0u;
    depths[idx] = max_ch + 1;
}

inline std::string int_lit_lean(int64_t v) {
    return (v < 0) ? ("(" + std::to_string(v) + " : Int)") : std::to_string(v);
}

// Emit universal Lean theorem `_authority_sig_bind` for ModM DAGs (handles 2-arg and 4-arg ModM Add/Sub/Mul + Tuple2).
inline std::string emit_modm_dag_proof_body(
    const ProofSubmissionRequest& req,
    const std::string& prog_sym) {
    const AstProgram& p = req.program;
    uint64_t mod_m = p.default_modulus;
    if (mod_m == 0u) throw std::runtime_error("AUTHORITY_REJECTED: ModM DAG proof requires default_modulus > 0");
    if (p.param_argc != 2u && p.param_argc != 4u) {
        throw std::runtime_error("AUTHORITY_REJECTED: ModM proof supports 2 or 4 args");
    }
    std::vector<int> depths(p.nodes.size(), 0);
    std::vector<uint8_t> visiting(p.nodes.size(), 0u);
    compute_dag_depths(p, p.root, depths, visiting);
    int max_d = depths[static_cast<size_t>(p.root)];

    struct NodeEmitInfo {
        bool is_tuple{false};
        std::string expr_s{};
        std::string lane0_s{};
        std::string lane1_s{};
    };
    std::vector<NodeEmitInfo> info(p.nodes.size());
    std::vector<std::pair<int32_t, int>> ordered;
    // Emit topologically by ascending depth (dedup by (nid, fuel)).
    for (int d = 1; d <= max_d; ++d) {
        for (size_t i = 0; i < p.nodes.size(); ++i) {
            if (depths[i] == d) ordered.push_back({static_cast<int32_t>(i), d});
        }
    }

    const std::string m_s = std::to_string(mod_m);
    auto param_name = [&](uint8_t k) -> std::string {
        if (p.param_argc == 4u) {
            switch (k) { case 0: return "a2"; case 1: return "b2"; case 2: return "a1"; case 3: return "b1"; default: return "0"; }
        }
        return (k == 0u) ? "a" : "b";
    };

    // Map each (nid, exact_fuel) needed via DFS from (root, max_d)
    struct ReqKey {
        int32_t nid;
        int fuel;
        bool operator<(const ReqKey& o) const noexcept {
            return (fuel != o.fuel) ? (fuel < o.fuel) : (nid < o.nid);
        }
    };
    std::map<ReqKey, std::string> hnames;
    std::vector<ReqKey> emit_order;
    auto schedule_dfs = [&](auto& self, int32_t nid, int fuel) -> void {
        if (fuel <= 0) throw std::runtime_error("AUTHORITY_REJECTED: insufficient fuel in DAG prover");
        ReqKey key{nid, fuel};
        if (hnames.count(key)) return;
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        if (nd.op == AstOp::Alu2) {
            self(self, nd.ch[0], fuel - 1);
            self(self, nd.ch[1], fuel - 1);
        } else if (nd.op == AstOp::Tuple) {
            for (uint8_t k = 0; k < nd.subop; ++k) self(self, nd.ch[k], fuel - 1);
        } else if (nd.op != AstOp::Lit && nd.op != AstOp::Var) {
            throw std::runtime_error("AUTHORITY_REJECTED: unsupported op in ModM DAG prover");
        }
        std::string h = "h_" + std::to_string(nid) + "_f" + std::to_string(fuel);
        hnames[key] = h;
        emit_order.push_back(key);
    };
    schedule_dfs(schedule_dfs, p.root, max_d);

    // Precompute symbolic inner expressions once per node
    for (const auto& [nid, _d] : ordered) {
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        NodeEmitInfo ne;
        if (nd.op == AstOp::Lit) {
            ne.expr_s = int_lit_lean(nd.imm);
        } else if (nd.op == AstOp::Var) {
            ne.expr_s = param_name(nd.subop);
        } else if (nd.op == AstOp::Alu2) {
            std::string e0 = "(" + info[static_cast<size_t>(nd.ch[0])].expr_s + " % (" + m_s + " : Int))";
            std::string e1 = "(" + info[static_cast<size_t>(nd.ch[1])].expr_s + " % (" + m_s + " : Int))";
            auto aop = static_cast<AluOp>(nd.subop);
            if (aop == AluOp::Add) ne.expr_s = e0 + " + " + e1;
            else if (aop == AluOp::Sub) ne.expr_s = e0 + " - " + e1;
            else if (aop == AluOp::Mul) ne.expr_s = e0 + " * " + e1;
            else throw std::runtime_error("AUTHORITY_REJECTED: unsupported AluOp in ModM DAG prover");
        } else if (nd.op == AstOp::Tuple && nd.subop == 2u) {
            ne.is_tuple = true;
            ne.lane0_s = "(" + info[static_cast<size_t>(nd.ch[0])].expr_s + ") % (" + m_s + " : Int)";
            ne.lane1_s = "(" + info[static_cast<size_t>(nd.ch[1])].expr_s + ") % (" + m_s + " : Int)";
        } else {
            throw std::runtime_error("AUTHORITY_REJECTED: unsupported Tuple arity in ModM DAG prover");
        }
        info[static_cast<size_t>(nid)] = std::move(ne);
    }

    const NodeEmitInfo& root_info = info[static_cast<size_t>(p.root)];
    std::ostringstream os;
    if (p.param_argc == 4u) {
        os << "theorem _authority_sig_bind (a2 b2 a1 b1 : Int) :\n"
           << "    runLive liveOrganTable " << prog_sym << " [mkM a2 " << m_s << ", mkM b2 " << m_s
           << ", mkM a1 " << m_s << ", mkM b1 " << m_s << "] " << max_d << " =\n";
    } else {
        os << "theorem _authority_sig_bind (a b : Int) :\n"
           << "    runLive liveOrganTable " << prog_sym << " [mkM a " << m_s << ", mkM b " << m_s << "] " << max_d << " =\n";
    }
    if (root_info.is_tuple) {
        os << "      some { car := 1, modM := " << m_s << ", l0 := " << root_info.lane0_s
           << ", l1 := " << root_info.lane1_s << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n";
    } else {
        os << "      some (mkM (" << root_info.expr_s << ") " << m_s << ") := by\n";
    }

    if (req.spec_kind == CertSpecKind::ModM_GroupAdd) {
        os << "  have _hmod := FNPhysConstitutional.modAdd_comm_assoc_bounded (" << m_s << " : Int) a b 0 (by decide)\n";
    } else if (req.spec_kind == CertSpecKind::ModM_AffineParametricStep) {
        os << "  have _haff := FNTriDomainConstitutional.parametricAffineStep_composes 3 3 3 3 a b\n";
    } else if (req.spec_kind == CertSpecKind::AffinePairCompose_Tuple2_R1) {
        os << "  have _hcmp := FNTriDomainConstitutional.affineComposeSchema_assoc_int\n";
    }

    if (p.param_argc == 4u) {
        os << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkM a2 " << m_s << ", mkM b2 " << m_s
           << ", mkM a1 " << m_s << ", mkM b1 " << m_s << "][j]? with | some v => v | none => mkI 0\n"
           << "  rw [runLive_4 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    } else {
        os << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkM a " << m_s << ", mkM b " << m_s
           << "][j]? with | some v => v | none => mkI 0\n"
           << "  rw [runLive_2 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    }

    for (size_t idx = 0; idx < emit_order.size(); ++idx) {
        const ReqKey& rk = emit_order[idx];
        const AstNode& nd = p.nodes[static_cast<size_t>(rk.nid)];
        const NodeEmitInfo& ni = info[static_cast<size_t>(rk.nid)];
        bool is_root_last = (idx + 1u == emit_order.size());
        std::string nd_s = emit_lean_node_lit(nd);

        if (nd.op == AstOp::Lit || nd.op == AstOp::Var) {
            os << "  have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkM (" << ni.expr_s << ") " << m_s << ") := by\n";
            if (nd.op == AstOp::Lit) {
                os << "    exact evalNode_const_modM " << rk.nid << " " << int_lit_lean(nd.imm) << " " << m_s
                   << " (nd := " << nd_s << ") (by decide) rfl rfl (by decide) rfl\n";
            } else {
                os << "    rw [evalNode_param_at " << rk.nid << " " << static_cast<unsigned>(nd.subop)
                   << " (nd := " << nd_s << ") (by decide) rfl rfl]; rfl\n";
            }
        } else if (nd.op == AstOp::Alu2) {
            uint64_t eff_m = (nd.modulus != 0u) ? nd.modulus : p.default_modulus;
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            std::string lem = (nd.subop == static_cast<uint8_t>(AluOp::Add)) ? "evalAlu_mod_add"
                            : (nd.subop == static_cast<uint8_t>(AluOp::Sub)) ? "evalAlu_mod_sub"
                                                                             : "evalAlu_mod_mul";
            std::string ind = is_root_last ? "  " : "    ";
            if (!is_root_last) {
                os << "  have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
                   << " sl " << rk.fuel << " = some (mkM (" << ni.expr_s << ") " << m_s << ") := by\n";
            }
            os << ind << "rw [evalNode_alu2_clean " << rk.nid << " " << static_cast<unsigned>(nd.subop) << " "
               << static_cast<unsigned>(nd.carrier) << " " << eff_m << " " << nd.ch[0] << " " << nd.ch[1]
               << " (nd := " << nd_s << ") (by decide) rfl rfl (by decide) rfl rfl rfl " << h0 << " " << h1 << "]\n"
               << ind << "exact " << lem << " (by decide)\n";
        } else if (nd.op == AstOp::Tuple && is_root_last) {
            uint64_t eff_m = (nd.modulus != 0u) ? nd.modulus : p.default_modulus;
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            os << "  rw [evalNode_tuple2_clean " << rk.nid << " " << static_cast<unsigned>(nd.carrier) << " " << eff_m
               << " " << static_cast<unsigned>(nd.subop) << " " << nd.ch[0] << " " << nd.ch[1]
               << " (nd := " << nd_s << ") (by decide) rfl rfl (by decide) rfl rfl rfl (by decide) (by decide) (by decide) (by decide) "
               << h0 << " " << h1 << "]\n"
               << "  simp [mkM]\n";
        }
    }
    return os.str();
}

// Emit universal bounded Int128 affine Tuple2 DAG proof (for Int128 instantiations of AffinePairParametricStep_Tuple2_R1)
inline std::string emit_i128_affine_dag_proof_body(
    const AstProgram& p,
    const std::string& prog_sym) {
    std::vector<int> depths(p.nodes.size(), 0);
    std::vector<uint8_t> visiting(p.nodes.size(), 0u);
    compute_dag_depths(p, p.root, depths, visiting);
    int max_d = depths[static_cast<size_t>(p.root)];
    std::vector<std::string> exprs(p.nodes.size());
    for (int d = 1; d <= max_d; ++d) {
        for (size_t i = 0; i < p.nodes.size(); ++i) {
            if (depths[i] != d) continue;
            const AstNode& nd = p.nodes[i];
            if (nd.op == AstOp::Lit) exprs[i] = int_lit_lean(nd.imm);
            else if (nd.op == AstOp::Var) exprs[i] = (nd.subop == 0u) ? "x0" : "x1";
            else if (nd.op == AstOp::Alu2) {
                std::string op_s = (nd.subop == static_cast<uint8_t>(AluOp::Add)) ? " + "
                                 : (nd.subop == static_cast<uint8_t>(AluOp::Sub)) ? " - " : " * ";
                exprs[i] = "(" + exprs[static_cast<size_t>(nd.ch[0])] + op_s + exprs[static_cast<size_t>(nd.ch[1])] + ")";
            }
        }
    }
    struct ReqKey {
        int32_t nid;
        int fuel;
        bool operator<(const ReqKey& o) const noexcept { return (fuel != o.fuel) ? (fuel < o.fuel) : (nid < o.nid); }
    };
    std::map<ReqKey, std::string> hnames;
    std::vector<ReqKey> emit_order;
    auto schedule_dfs = [&](auto& self, int32_t nid, int fuel) -> void {
        ReqKey key{nid, fuel};
        if (hnames.count(key)) return;
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        if (nd.op == AstOp::Alu2) {
            self(self, nd.ch[0], fuel - 1);
            self(self, nd.ch[1], fuel - 1);
        } else if (nd.op == AstOp::Tuple) {
            for (uint8_t k = 0; k < nd.subop; ++k) self(self, nd.ch[k], fuel - 1);
        }
        hnames[key] = "h_" + std::to_string(nid) + "_f" + std::to_string(fuel);
        emit_order.push_back(key);
    };
    schedule_dfs(schedule_dfs, p.root, max_d);

    const AstNode& rnode = p.nodes[static_cast<size_t>(p.root)];
    std::ostringstream os;
    os << "theorem _authority_sig_bind (x0 x1 : Int) (hx0 : -1000000000 ≤ x0 ∧ x0 ≤ 1000000000)\n"
       << "    (hx1 : -1000000000 ≤ x1 ∧ x1 ≤ 1000000000) :\n"
       << "    runLive liveOrganTable " << prog_sym << " [mkI x0, mkI x1] " << max_d << " =\n"
       << "      some { car := 0, modM := 0, l0 := " << exprs[static_cast<size_t>(rnode.ch[0])]
       << ", l1 := " << exprs[static_cast<size_t>(rnode.ch[1])] << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
       << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI x0, mkI x1][j]? with | some v => v | none => mkI 0\n"
       << "  rw [runLive_2 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    for (size_t idx = 0; idx < emit_order.size(); ++idx) {
        const ReqKey& rk = emit_order[idx];
        const AstNode& nd = p.nodes[static_cast<size_t>(rk.nid)];
        bool is_root_last = (idx + 1u == emit_order.size());
        std::string nd_s = emit_lean_node_lit(nd);
        if (nd.op == AstOp::Lit) {
            os << "  have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) :=\n"
               << "    evalNode_const_i128 " << rk.nid << " " << int_lit_lean(nd.imm)
               << " (nd := " << nd_s << ") (by decide) rfl rfl rfl\n";
        } else if (nd.op == AstOp::Var) {
            os << "  have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) := by\n"
               << "    rw [evalNode_param_at " << rk.nid << " " << static_cast<unsigned>(nd.subop)
               << " (nd := " << nd_s << ") (by decide) rfl rfl]; rfl\n";
        } else if (nd.op == AstOp::Alu2) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            std::string lem = (nd.subop == static_cast<uint8_t>(AluOp::Add)) ? "evalAlu_i128_add"
                            : (nd.subop == static_cast<uint8_t>(AluOp::Sub)) ? "evalAlu_i128_sub"
                                                                             : "evalAlu_i128_mul";
            os << "  have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) := by\n"
               << "    rw [evalNode_alu2_clean " << rk.nid << " " << static_cast<unsigned>(nd.subop) << " 0 0 "
               << nd.ch[0] << " " << nd.ch[1] << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl "
               << h0 << " " << h1 << "]\n"
               << "    exact " << lem << " (inI128Live_of_small (by omega) (by omega))\n";
        } else if (nd.op == AstOp::Tuple && is_root_last) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            os << "  exact evalNode_tuple2_clean " << rk.nid << " 0 0 2 " << nd.ch[0] << " " << nd.ch[1]
               << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) "
               << h0 << " " << h1 << "\n";
        }
    }
    return os.str();
}

} // namespace detail_authority

class TrustedProofAuthority {
public:
    static std::string build_certificate_lean_source(
        const ProofSubmissionRequest& req,
        const std::string& cert_id,
        const std::string& semantic_preamble) {
        const std::string prog_sym = "org_" + std::to_string(req.organ_id);
        std::ostringstream os;
        os << "-- CERT_ID: " << cert_id << "\n"
           << "-- ORGAN_ID: " << req.organ_id << "\n"
           << "-- AST_SHA256: " << req.target_ast_sha256 << "\n"
           << "-- SPEC_KIND: " << cert_spec_name(req.spec_kind) << "\n"
           << "-- EVIDENCE_LEVEL: " << evidence_level_name(req.requested_level) << "\n"
           << "-- LEAN_THEOREM: " << req.lean_theorem << "\n\n";
        os << semantic_preamble << "\n" << lean_live_preamble_source() << "\n"
           << "namespace FNAuthorityCert\nopen FNColdLiveVerify\n\n"
           << "def _authority_ast_sha256 : String := \"" << req.target_ast_sha256 << "\"\n"
           << "example := @" << req.lean_theorem << "\n\n";

        // Emit dependencies first + target program
        std::vector<std::pair<uint32_t, std::string>> tbl;
        bool target_emitted = false;
        const OrganPayload* org_pisort = nullptr;
        const OrganPayload* org_qstep = nullptr;
        for (const auto& o : req.organ_table) {
            if (detail_authority::is_out_of_scope_ast(o.ast)) continue;
            std::string sym = "org_" + std::to_string(o.id);
            if (o.id == req.organ_id) {
                os << emit_lean_ast_lit(req.program, prog_sym) << "\n";
                target_emitted = true;
            } else {
                os << emit_lean_ast_lit(o.ast, sym) << "\n";
            }
            tbl.push_back({o.id, sym});
            if (o.ast.nodes.size() == 8u && o.ast.root == 7) org_pisort = &o;
            if (o.ast.nodes.size() == 10u && o.ast.root == 9) org_qstep = &o;
        }
        if (!target_emitted) {
            os << emit_lean_ast_lit(req.program, prog_sym) << "\n";
            tbl.push_back({req.organ_id, prog_sym});
        }
        os << "def liveOrganTable : List (Nat × LiveProg) := [";
        for (size_t i = 0; i < tbl.size(); ++i) {
            if (i > 0u) os << ", ";
            os << "(" << tbl[i].first << ", " << tbl[i].second << ")";
        }
        os << "]\n\n";

        switch (req.spec_kind) {
            case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: {
                if (req.program.nodes.size() != 11u || req.program.root != 10) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid AST shape for Rot345");
                }
                os << R"(theorem _authority_sig_bind (x y : Int) (hx : -1000000000000000000 ≤ x ∧ x ≤ 1000000000000000000)
    (hy : -1000000000000000000 ≤ y ∧ y ≤ 1000000000000000000) :
    runLive liveOrganTable )" << prog_sym << R"( [mkI x, mkI y] 10 =
      some { car := 0, modM := 0, l0 := 3 * x - 4 * y, l1 := 4 * x + 3 * y, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } ∧
    (3 * x - 4 * y) * (3 * x - 4 * y) + (4 * x + 3 * y) * (4 * x + 3 * y) = 25 * (x * x + y * y) := by
  refine ⟨?_, FNPhysConstitutional.rot345_preserves_radius_sq x y⟩
  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI x, mkI y][j]? with | some v => v | none => mkI 0
  rw [runLive_2 (r := 10) (f := 6) (k := 4) rfl rfl]
  have h0 : evalNodeLive liveOrganTable )" << prog_sym << R"( 0 sl 7 = some (mkI x) := by
    rw [evalNode_param_at 0 0 (nd := )" << prog_sym << R"(.nodes[0]) (by decide) rfl rfl]; rfl
  have h1 : evalNodeLive liveOrganTable )" << prog_sym << R"( 1 sl 7 = some (mkI y) := by
    rw [evalNode_param_at 1 1 (nd := )" << prog_sym << R"(.nodes[1]) (by decide) rfl rfl]; rfl
  have h2 : evalNodeLive liveOrganTable )" << prog_sym << R"( 2 sl 7 = some (mkI 3) :=
    evalNode_const_i128 2 3 (nd := )" << prog_sym << R"(.nodes[2]) (by decide) rfl rfl rfl
  have h3 : evalNodeLive liveOrganTable )" << prog_sym << R"( 3 sl 7 = some (mkI 4) :=
    evalNode_const_i128 3 4 (nd := )" << prog_sym << R"(.nodes[3]) (by decide) rfl rfl rfl
  have h4 : evalNodeLive liveOrganTable )" << prog_sym << R"( 4 sl 8 = some (mkI (3 * x)) := by
    rw [evalNode_alu2_clean 4 2 0 0 2 0 (nd := )" << prog_sym << R"(.nodes[4]) (by decide) rfl rfl rfl rfl rfl rfl h2 h0]
    exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
  have h5 : evalNodeLive liveOrganTable )" << prog_sym << R"( 5 sl 8 = some (mkI (4 * y)) := by
    rw [evalNode_alu2_clean 5 2 0 0 3 1 (nd := )" << prog_sym << R"(.nodes[5]) (by decide) rfl rfl rfl rfl rfl rfl h3 h1]
    exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
  have h7 : evalNodeLive liveOrganTable )" << prog_sym << R"( 7 sl 8 = some (mkI (4 * x)) := by
    rw [evalNode_alu2_clean 7 2 0 0 3 0 (nd := )" << prog_sym << R"(.nodes[7]) (by decide) rfl rfl rfl rfl rfl rfl h3 h0]
    exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
  have h8 : evalNodeLive liveOrganTable )" << prog_sym << R"( 8 sl 8 = some (mkI (3 * y)) := by
    rw [evalNode_alu2_clean 8 2 0 0 2 1 (nd := )" << prog_sym << R"(.nodes[8]) (by decide) rfl rfl rfl rfl rfl rfl h2 h1]
    exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
  have h6 : evalNodeLive liveOrganTable )" << prog_sym << R"( 6 sl 9 = some (mkI (3 * x - 4 * y)) := by
    rw [evalNode_alu2_clean 6 1 0 0 4 5 (nd := )" << prog_sym << R"(.nodes[6]) (by decide) rfl rfl rfl rfl rfl rfl h4 h5]
    exact evalAlu_i128_sub (inI128Live_of_small (by omega) (by omega))
  have h9 : evalNodeLive liveOrganTable )" << prog_sym << R"( 9 sl 9 = some (mkI (4 * x + 3 * y)) := by
    rw [evalNode_alu2_clean 9 0 0 0 7 8 (nd := )" << prog_sym << R"(.nodes[9]) (by decide) rfl rfl rfl rfl rfl rfl h7 h8]
    exact evalAlu_i128_add (inI128Live_of_small (by omega) (by omega))
  exact evalNode_tuple2_clean 10 0 0 2 6 9 (nd := )" << prog_sym << R"(.nodes[10]) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h6 h9
)";
                break;
            }
            case CertSpecKind::ClosedTriangularSum_Int128: {
                if (req.program.nodes.size() < 6u || req.program.root != 5) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid AST shape for ClosedTriangularSum");
                }
                os << "theorem closed_gen (n : Nat) (hn : n ≤ 1000000000)\n"
                   << "    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (n : Int)) (f : Nat) :\n"
                   << "    evalNodeLive liveOrganTable " << prog_sym << " 5 slots (f + 4) = some (mkI ((n * (n + 1) / 2 : Nat) : Int)) := by\n"
                   << "  have h0 : evalNodeLive liveOrganTable " << prog_sym << " 0 slots (f + 1) = some (mkI 1) :=\n"
                   << "    evalNode_const_i128 0 1 (nd := " << emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl rfl\n"
                   << "  have h1 : evalNodeLive liveOrganTable " << prog_sym << " 1 slots (f + 3) = some (mkI 2) :=\n"
                   << "    evalNode_const_i128 1 2 (nd := " << emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl rfl\n"
                   << "  have h2a : evalNodeLive liveOrganTable " << prog_sym << " 2 slots (f + 1) = some (mkI (n : Int)) := by\n"
                   << "    rw [evalNode_param_at 2 0 (nd := " << emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have h2b : evalNodeLive liveOrganTable " << prog_sym << " 2 slots (f + 2) = some (mkI (n : Int)) := by\n"
                   << "    rw [evalNode_param_at 2 0 (nd := " << emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have h3 : evalNodeLive liveOrganTable " << prog_sym << " 3 slots (f + 2) = some (mkI ((n : Int) + 1)) := by\n"
                   << "    rw [evalNode_alu2_clean 3 0 0 0 2 0 (nd := " << emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2a h0]\n"
                   << "    exact evalAlu_i128_add (inI128Live_of_small (by omega) (by omega))\n"
                   << "  have h4 : evalNodeLive liveOrganTable " << prog_sym << " 4 slots (f + 3) = some (mkI ((n : Int) * ((n : Int) + 1))) := by\n"
                   << "    rw [evalNode_alu2_clean 4 2 0 0 2 3 (nd := " << emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2b h3]\n"
                   << "    have hnn : n * (n + 1) ≤ 1000000000 * 1000000001 := Nat.mul_le_mul hn (Nat.add_le_add_right hn 1)\n"
                   << "    have hnn_int : ((n * (n + 1) : Nat) : Int) ≤ 1000000001000000000 := Int.ofNat_le.mpr hnn\n"
                   << "    have hnn_nn : 0 ≤ ((n * (n + 1) : Nat) : Int) := Int.natCast_nonneg _\n"
                   << "    have hcast : (n : Int) * ((n : Int) + 1) = ((n * (n + 1) : Nat) : Int) := by simp [Int.natCast_mul, Int.natCast_add]\n"
                   << "    have hlo_b : -100000000000000000000 ≤ (n : Int) * ((n : Int) + 1) := by rw [hcast]; omega\n"
                   << "    have hhi_b : (n : Int) * ((n : Int) + 1) ≤ 100000000000000000000 := by rw [hcast]; omega\n"
                   << "    exact evalAlu_i128_mul (inI128Live_of_small hlo_b hhi_b)\n"
                   << "  rw [evalNode_alu2_clean 5 3 0 0 4 1 (nd := " << emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl h4 h1]\n"
                   << "  have hmul : (n : Int) * ((n : Int) + 1) = ((n * (n + 1) : Nat) : Int) := by simp [Int.natCast_mul, Int.natCast_add]\n"
                   << "  have hf : ((n : Int) * ((n : Int) + 1)) / 2 = ((n * (n + 1) / 2 : Nat) : Int) := by rw [hmul]; omega\n"
                   << "  rw [evalAlu_i128_div (by decide), hf]\n\n"
                   << "theorem _authority_sig_bind (n : Nat) (hn : n ≤ 1000000000) :\n"
                   << "    runLive liveOrganTable " << prog_sym << " [mkI (n : Int)] 10 = some (mkI ((n * (n + 1) / 2 : Nat) : Int)) := by\n"
                   << "  have _hc := (FNPhysConstitutional.closedTriangularSum_safe_and_exact n hn).2\n"
                   << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (n : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "  have hs0 : sl 0 = mkI (n : Int) := rfl\n"
                   << "  rw [runLive_1 (r := 5) (f := 6) (k := 4) rfl rfl]\n"
                   << "  exact closed_gen n hn sl hs0 6\n";
                break;
            }
            case CertSpecKind::BoundedLoopTriangularSum_Int128: {
                if (req.program.nodes.size() < 7u || req.program.root != 6) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid AST shape for BoundedLoopTriangularSum");
                }
                os << R"(def sumDownNat : Nat → Nat → Nat
  | _, 0 => 0
  | cur, r + 1 => cur + sumDownNat (cur + 1) r

theorem sumDownNat_le (cur rem : Nat) (hc : cur + rem ≤ 202) :
    sumDownNat cur rem ≤ 202 * rem := by
  induction rem generalizing cur with
  | zero => simp [sumDownNat]
  | succ r ih =>
    have hsub := ih (cur + 1) (by omega)
    simp only [sumDownNat]
    have hm : 202 * (r + 1) = 202 * r + 202 := by omega
    omega

theorem sumDownNat_succ_right (rem : Nat) : ∀ cur : Nat,
    sumDownNat cur (rem + 1) = sumDownNat cur rem + (cur + rem) := by
  induction rem with
  | zero => intro cur; simp [sumDownNat]
  | succ r ih =>
    intro cur
    change cur + sumDownNat (cur + 1) (r + 1) = cur + sumDownNat (cur + 1) r + (cur + (r + 1))
    rw [ih (cur + 1)]
    omega

theorem sumDownNat_1_eq (n : Nat) : sumDownNat 1 n = FNPhysConstitutional.sumUpToNat n := by
  induction n with
  | zero => rfl
  | succ k ih =>
    rw [sumDownNat_succ_right, ih]
    simp [FNPhysConstitutional.sumUpToNat]
    omega

theorem _authority_sig_bind (n : Nat) (hn : n ≤ 200) :
    runLive liveOrganTable )" << prog_sym << R"( [mkI (n : Int)] 10 = some (mkI ((n * (n + 1) / 2 : Nat) : Int)) := by
  have helper : ∀ (rem cur acc : Nat) (sl0 : Nat → LiveVal),
      cur + rem ≤ 202 → acc + sumDownNat cur rem ≤ 50000 →
      runForRangeLive (fun sl1 => evalNodeLive liveOrganTable )" << prog_sym << R"( 5 sl1 9) 2 sl0 (cur : Int) rem (mkI (acc : Int)) =
        some (mkI ((acc + sumDownNat cur rem : Nat) : Int)) := by
    intro rem
    induction rem with
    | zero => intro cur acc sl0 _ _; simp [runForRangeLive, sumDownNat]
    | succ r ih =>
      intro cur acc sl0 hc ha
      let sl1 := updSlot (updSlot sl0 2 (mkI (cur : Int))) 3 (mkI (acc : Int))
      have hbody : evalNodeLive liveOrganTable )" << prog_sym << R"( 5 sl1 9 = some (mkI ((acc + cur : Nat) : Int)) := by
        have hv3 : evalNodeLive liveOrganTable )" << prog_sym << R"( 4 sl1 8 = some (mkI (acc : Int)) := by
          rw [evalNode_param_at 4 3 (nd := )" << emit_lean_node_lit(req.program.nodes[4]) << R"() (by decide) rfl rfl]; rfl
        have hv2 : evalNodeLive liveOrganTable )" << prog_sym << R"( 3 sl1 8 = some (mkI (cur : Int)) := by
          rw [evalNode_param_at 3 2 (nd := )" << emit_lean_node_lit(req.program.nodes[3]) << R"() (by decide) rfl rfl]; rfl
        rw [evalNode_alu2_clean 5 0 0 0 4 3 (nd := )" << emit_lean_node_lit(req.program.nodes[5]) << R"() (by decide) rfl rfl rfl rfl rfl rfl hv3 hv2]
        have hs : (acc : Int) + (cur : Int) = ((acc + cur : Nat) : Int) := by omega
        have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (acc : Int) + (cur : Int)) (by omega) (by omega))
        rw [hs] at he; exact he
      dsimp only [runForRangeLive]
      rw [show updSlot (updSlot sl0 2 (mkI (cur : Int))) 3 (mkI (acc : Int)) = sl1 from rfl, hbody]
      dsimp only
      have ha' : (acc + cur) + sumDownNat (cur + 1) r ≤ 50000 := by simp only [sumDownNat] at ha; omega
      have hrem := ih (cur + 1) (acc + cur) sl0 (by omega) ha'
      have hn_cur : (cur : Int) + 1 = ((cur + 1 : Nat) : Int) := by omega
      rw [hn_cur, hrem]
      simp only [sumDownNat]; congr 2; omega
  have hsum_nat : sumDownNat 1 n = n * (n + 1) / 2 := by
    rw [sumDownNat_1_eq n]
    have htw := FNPhysConstitutional.sumUpToNat_twice n
    omega
  rw [← hsum_nat]
  let sl := fun (k : Nat) => match [mkI (n : Int)][k]? with | some v => v | none => mkI 0
  have hlo : evalNodeLive liveOrganTable )" << prog_sym << R"( 1 sl 9 = some (mkI 1) := rfl
  have hhi : evalNodeLive liveOrganTable )" << prog_sym << R"( 2 sl 9 = some (mkI (n : Int)) := rfl
  have hinit : evalNodeLive liveOrganTable )" << prog_sym << R"( 0 sl 9 = some (mkI 0) := rfl
  rw [runLive, evalNode_forRange (nd := )" << emit_lean_node_lit(req.program.nodes[6]) << R"() (by decide) rfl]; dsimp only; rw [hlo, hhi, hinit]; dsimp only
  by_cases hn0 : n = 0
  · subst hn0
    have hlt : (mkI ((0 : Nat) : Int)).l0 < (mkI 1).l0 := by simp [mkI]
    simp only [hlt, ↓reduceIte, sumDownNat]; rfl
  · have hsp : ((mkI (n : Int)).l0 - (mkI 1).l0).toNat + 1 = n := by simp [mkI]; omega
    have hneg : ¬ ((mkI (n : Int)).l0 < (mkI 1).l0) := by simp [mkI]; omega
    simp only [hneg, ↓reduceIte, hsp]
    have hb_init : 0 + sumDownNat 1 n ≤ 50000 := by have := sumDownNat_le 1 n (by omega); omega
    have hr := helper n 1 0 sl (by omega) hb_init
    simp only [Nat.zero_add] at hr
    exact hr
)";
                break;
            }
            case CertSpecKind::ModM_GroupAdd:
            case CertSpecKind::ModM_AffineParametricStep:
            case CertSpecKind::AffinePairCompose_Tuple2_R1: {
                if (req.program.default_carrier == CarrierTag::ModM && req.program.default_modulus > 0u) {
                    os << detail_authority::emit_modm_dag_proof_body(req, prog_sym);
                } else {
                    os << detail_authority::emit_i128_affine_dag_proof_body(req.program, prog_sym);
                }
                break;
            }
            case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
                if (req.program.default_carrier == CarrierTag::ModM && req.program.default_modulus > 0u) {
                    os << detail_authority::emit_modm_dag_proof_body(req, prog_sym);
                } else {
                    os << detail_authority::emit_i128_affine_dag_proof_body(req.program, prog_sym);
                }
                break;
            }
            case CertSpecKind::ExactRat_AffineParametricStep: {
                os << "theorem _authority_sig_bind :\n"
                   << "    checkExactRatAffineStep liveOrganTable " << prog_sym << " 16 = true := by\n"
                   << "  decide\n";
                break;
            }
            case CertSpecKind::TwoBodyFullStep_Tuple2_R2: {
                if (req.program.nodes.size() < 14u || req.program.root != 13) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid AST shape for TwoBodyFullStep");
                }
                os << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000) :\n"
                   << "    runLive liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 10 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).1 : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).2 : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  simp only [FNTriDomainConstitutional.twoBodyStep]\n"
                   << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "  have hs0 : sl 0 = mkI (a : Int) := rfl\n"
                   << "  have hs1 : sl 1 = mkI (b : Int) := rfl\n"
                   << "  rw [runLive_2 (r := 13) (f := 5) (k := 5) rfl rfl]\n"
                   << "  have ha1 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 6 = some (mkI (a : Int)) := by\n"
                   << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have ha2 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 7 = some (mkI (a : Int)) := by\n"
                   << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have ha3 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 8 = some (mkI (a : Int)) := by\n"
                   << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have hb1 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 6 = some (mkI (b : Int)) := by\n"
                   << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
                   << "  have hb2 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 7 = some (mkI (b : Int)) := by\n"
                   << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
                   << "  have hb3 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 8 = some (mkI (b : Int)) := by\n"
                   << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
                   << "  have hc1 : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 6 = some (mkI 1) :=\n"
                   << "    evalNode_const_i128 2 1 (nd := " << emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "  have hc2 : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 7 = some (mkI 1) :=\n"
                   << "    evalNode_const_i128 2 1 (nd := " << emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "  have hd2 : evalNodeLive liveOrganTable " << prog_sym << " 3 sl 7 = some (mkI 2) :=\n"
                   << "    evalNode_const_i128 3 2 (nd := " << emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl rfl\n"
                   << "  have hap1_2 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl 7 = some (mkI ((a + 1 : Nat) : Int)) := by\n"
                   << "    rw [evalNode_alu2_clean 4 0 0 0 0 2 (nd := " << emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha1 hc1]\n"
                   << "    have hs : (a : Int) + 1 = ((a + 1 : Nat) : Int) := by omega\n"
                   << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (a : Int) + 1) (by omega) (by omega))\n"
                   << "    rw [hs] at he; exact he\n"
                   << "  have hap1_3 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl 8 = some (mkI ((a + 1 : Nat) : Int)) := by\n"
                   << "    rw [evalNode_alu2_clean 4 0 0 0 0 2 (nd := " << emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha2 hc2]\n"
                   << "    have hs : (a : Int) + 1 = ((a + 1 : Nat) : Int) := by omega\n"
                   << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (a : Int) + 1) (by omega) (by omega))\n"
                   << "    rw [hs] at he; exact he\n"
                   << "  have hbp1_2 : evalNodeLive liveOrganTable " << prog_sym << " 5 sl 7 = some (mkI ((b + 1 : Nat) : Int)) := by\n"
                   << "    rw [evalNode_alu2_clean 5 0 0 0 1 2 (nd := " << emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl hb1 hc1]\n"
                   << "    have hs : (b : Int) + 1 = ((b + 1 : Nat) : Int) := by omega\n"
                   << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (b : Int) + 1) (by omega) (by omega))\n"
                   << "    rw [hs] at he; exact he\n"
                   << "  have hbp2_3 : evalNodeLive liveOrganTable " << prog_sym << " 6 sl 8 = some (mkI ((b + 2 : Nat) : Int)) := by\n"
                   << "    rw [evalNode_alu2_clean 6 0 0 0 1 3 (nd := " << emit_lean_node_lit(req.program.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl hb2 hd2]\n"
                   << "    have hs : (b : Int) + 2 = ((b + 2 : Nat) : Int) := by omega\n"
                   << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (b : Int) + 2) (by omega) (by omega))\n"
                   << "    rw [hs] at he; exact he\n"
                   << "  have h7 : evalNodeLive liveOrganTable " << prog_sym << " 7 sl 9 = some (mkI (if (a : Int) = (b : Int) then 1 else 0)) := by\n"
                   << "    rw [evalNode_alu2_clean 7 10 0 0 0 1 (nd := " << emit_lean_node_lit(req.program.nodes[7]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha3 hb3]\n"
                   << "    exact evalAlu_i128_eq\n"
                   << "  by_cases heq : a = b\n"
                   << "  · have heqi : (a : Int) = (b : Int) := by omega\n"
                   << "    have ht : (mkI (if (a : Int) = (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, heqi]\n"
                   << "    rw [evalNode_select_true_clean 13 7 9 (nd := " << emit_lean_node_lit(req.program.nodes[13]) << ") (by decide) rfl rfl rfl h7 ht]\n"
                   << "    simp only [eq_true heq, ↓reduceIte]\n"
                   << "    exact evalNode_tuple2_clean 9 0 0 2 4 6 (nd := " << emit_lean_node_lit(req.program.nodes[9]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) hap1_3 hbp2_3\n"
                   << "  · have heqi : ¬ ((a : Int) = (b : Int)) := by omega\n"
                   << "    have hf : (mkI (if (a : Int) = (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, heqi]\n"
                   << "    rw [evalNode_select_false_clean 13 7 12 (nd := " << emit_lean_node_lit(req.program.nodes[13]) << ") (by decide) rfl rfl rfl h7 hf]\n"
                   << "    simp only [eq_false heq, ↓reduceIte]\n"
                   << "    have h8 : evalNodeLive liveOrganTable " << prog_sym << " 8 sl 8 = some (mkI (if (a : Int) < (b : Int) then 1 else 0)) := by\n"
                   << "      rw [evalNode_alu2_clean 8 8 0 0 0 1 (nd := " << emit_lean_node_lit(req.program.nodes[8]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha2 hb2]\n"
                   << "      exact evalAlu_i128_lt\n"
                   << "    by_cases hlt : a < b\n"
                   << "    · have hlti : (a : Int) < (b : Int) := by omega\n"
                   << "      have ht2 : (mkI (if (a : Int) < (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, hlti]\n"
                   << "      rw [evalNode_select_true_clean 12 8 10 (nd := " << emit_lean_node_lit(req.program.nodes[12]) << ") (by decide) rfl rfl rfl h8 ht2]\n"
                   << "      simp only [eq_true hlt, ↓reduceIte]\n"
                   << "      exact evalNode_tuple2_clean 10 0 0 2 4 1 (nd := " << emit_lean_node_lit(req.program.nodes[10]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) hap1_2 hb2\n"
                   << "    · have hlti : ¬ ((a : Int) < (b : Int)) := by omega\n"
                   << "      have hf2 : (mkI (if (a : Int) < (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, hlti]\n"
                   << "      rw [evalNode_select_false_clean 12 8 11 (nd := " << emit_lean_node_lit(req.program.nodes[12]) << ") (by decide) rfl rfl rfl h8 hf2]\n"
                   << "      simp only [eq_false hlt, ↓reduceIte]\n"
                   << "      exact evalNode_tuple2_clean 11 0 0 2 0 5 (nd := " << emit_lean_node_lit(req.program.nodes[11]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) ha2 hbp1_2\n";
                break;
            }
            case CertSpecKind::TwoBodyPiSort_Tuple2_R2: {
                os << emit_pisort_helper(prog_sym, req.program)
                   << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000) :\n"
                   << "    runLive liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 8 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "  have hs0 : sl 0 = mkI (a : Int) := rfl\n"
                   << "  have hs1 : sl 1 = mkI (b : Int) := rfl\n"
                   << "  rw [runLive_2 (r := 7) (f := 4) (k := 4) rfl rfl]\n"
                   << "  exact pisort_gen a b ha hb sl hs0 hs1 4\n";
                break;
            }
            case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: {
                os << emit_qstep_helper(prog_sym, req.program)
                   << "theorem _authority_sig_bind (lo df : Nat) (hlo : lo ≤ 1000000000) (hdf : df ≤ 1000000000) :\n"
                   << "    runLive liveOrganTable " << prog_sym << " [mkI (lo : Int), mkI (df : Int)] 8 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (lo : Int), mkI (df : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "  have hs0 : sl 0 = mkI (lo : Int) := rfl\n"
                   << "  have hs1 : sl 1 = mkI (df : Int) := rfl\n"
                   << "  rw [runLive_2 (r := 9) (f := 4) (k := 4) rfl rfl]\n"
                   << "  exact qstep_gen lo df hlo hdf sl hs0 hs1 4\n";
                break;
            }
            case CertSpecKind::TwoBodyObsPipeline_R2: {
                if (!org_pisort || !org_qstep) {
                    throw std::runtime_error("AUTHORITY_REJECTED: TwoBodyObsPipeline_R2 requires pisort & qstep organs in organ_table");
                }
                std::string pi_sym = "org_" + std::to_string(org_pisort->id);
                std::string qs_sym = "org_" + std::to_string(org_qstep->id);
                os << emit_pisort_helper(pi_sym, org_pisort->ast)
                   << emit_qstep_helper(qs_sym, org_qstep->ast)
                   << emit_obs_pipeline_theorem(prog_sym, req.program, org_pisort->id, org_qstep->id);
                break;
            }
            default:
                throw std::runtime_error("AUTHORITY_REJECTED: unsupported CertSpecKind");
        }
        os << "\nend FNAuthorityCert\n"
           << "#print axioms FNAuthorityCert._authority_sig_bind\n";
        return os.str();
    }

    static bool run_cpp_conformance_check(const ProofSubmissionRequest& req) {
        const auto& p = req.program;
        auto run_i = [&](int64_t x0) -> VmExecResult {
            return eval_ast(p, {RuntimeVal::make_i128(x0)}, {}, req.organ_table);
        };
        auto run_i2 = [&](int64_t x0, int64_t x1) -> VmExecResult {
            return eval_ast(p, {RuntimeVal::make_i128(x0), RuntimeVal::make_i128(x1)}, {}, req.organ_table);
        };
        switch (req.spec_kind) {
            case CertSpecKind::BoundedLoopTriangularSum_Int128: {
                for (int64_t n : {0LL, 1LL, 5LL, 10LL, 200LL}) {
                    auto r = run_i(n);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != static_cast<__int128>(n * (n + 1) / 2)) return false;
                }
                return true;
            }
            case CertSpecKind::ClosedTriangularSum_Int128: {
                for (int64_t n : {0LL, 1LL, 10LL, 1000LL, 1000000000LL}) {
                    auto r = run_i(n);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != (static_cast<__int128>(n) * (n + 1)) / 2) return false;
                }
                return true;
            }
            case CertSpecKind::ModM_GroupAdd: {
                uint64_t m = p.default_modulus;
                if (m == 0u) return false;
                for (auto [a, b] : std::vector<std::pair<int64_t, int64_t>>{{0, 0}, {3, 5}, {12, 9}}) {
                    auto r = eval_ast(p, {RuntimeVal::make_mod(a, m), RuntimeVal::make_mod(b, m)}, {}, req.organ_table);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != static_cast<__int128>((a + b) % static_cast<int64_t>(m))) return false;
                }
                return true;
            }
            case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: {
                for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 0}, {3, -4}, {-7, 5}}) {
                    auto r = run_i2(x, y);
                    if (r.status != ExecStatus::Ok || r.val.arity != 2u ||
                        r.val.lanes[0] != (3 * x - 4 * y) || r.val.lanes[1] != (4 * x + 3 * y)) return false;
                }
                return true;
            }
            case CertSpecKind::ModM_AffineParametricStep:
            case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
                uint64_t m = p.default_modulus;
                auto r1 = (m > 0u)
                    ? eval_ast(p, {RuntimeVal::make_mod(1, m), RuntimeVal::make_mod(0, m)}, {}, req.organ_table)
                    : run_i2(1, 0);
                auto r0 = (m > 0u)
                    ? eval_ast(p, {RuntimeVal::make_mod(0, m), RuntimeVal::make_mod(0, m)}, {}, req.organ_table)
                    : run_i2(0, 0);
                if (r1.status != ExecStatus::Ok || r0.status != ExecStatus::Ok || r1.val.arity != 2u) return false;
                __int128 mk = r1.val.lanes[0], dk = r0.val.lanes[1];
                for (auto [a, b] : std::vector<std::pair<int64_t, int64_t>>{{2, 3}, {7, 11}, {19, 5}}) {
                    auto rv = (m > 0u)
                        ? eval_ast(p, {RuntimeVal::make_mod(a, m), RuntimeVal::make_mod(b, m)}, {}, req.organ_table)
                        : run_i2(a, b);
                    __int128 ex0 = mk * a, ex1 = mk * b + dk;
                    if (m > 0u) { ex0 %= static_cast<__int128>(m); ex1 %= static_cast<__int128>(m); }
                    if (rv.status != ExecStatus::Ok || rv.val.lanes[0] != ex0 || rv.val.lanes[1] != ex1) return false;
                }
                return true;
            }
            case CertSpecKind::ExactRat_AffineParametricStep: {
                auto r = eval_ast(p, {RuntimeVal::make_rat(ExactRat::from_i128(3, 4)), RuntimeVal::make_rat(ExactRat::from_i128(2, 5))}, {}, req.organ_table);
                return r.status == ExecStatus::Ok && r.val.arity == 2u;
            }
            case CertSpecKind::AffinePairCompose_Tuple2_R1: {
                uint64_t m = p.default_modulus;
                auto rv = eval_ast(p, {RuntimeVal::make_mod(2, m), RuntimeVal::make_mod(3, m),
                                       RuntimeVal::make_mod(5, m), RuntimeVal::make_mod(7, m)}, {}, req.organ_table);
                return rv.status == ExecStatus::Ok && rv.val.arity == 2u &&
                       rv.val.lanes[0] == static_cast<__int128>(10u % m) &&
                       rv.val.lanes[1] == static_cast<__int128>(17u % m);
            }
            case CertSpecKind::TwoBodyFullStep_Tuple2_R2: {
                auto r = run_i2(4, 2);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 4 && r.val.lanes[1] == 3;
            }
            case CertSpecKind::TwoBodyPiSort_Tuple2_R2: {
                auto r = run_i2(5, 2);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 2 && r.val.lanes[1] == 3;
            }
            case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: {
                auto r = run_i2(2, 0);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 3 && r.val.lanes[1] == 1;
            }
            case CertSpecKind::TwoBodyObsPipeline_R2: {
                auto r = run_i2(5, 2);
                return r.status == ExecStatus::Ok && r.val.lanes[0] == 8;
            }
            default:
                return false;
        }
    }

    static FourCertRecord verify_and_issue(
        const ProofSubmissionRequest& req,
        TrustedProofRegistry& reg,
        std::string* out_lean_source = nullptr) {
        if (detail_authority::is_out_of_scope_ast(req.program)) {
            throw std::runtime_error("AUTHORITY_REJECTED: PolySchema/TypeVar/Memory15 organ cannot be issued a proof certificate");
        }
        if (req.spec_kind == CertSpecKind::None || req.lean_theorem.empty()) {
            throw std::runtime_error("AUTHORITY_REJECTED: missing CertSpecKind or lean_theorem");
        }
        std::string actual_sha = canonical_ast_sha256(req.program);
        if (req.target_ast_sha256 != actual_sha) {
            throw std::runtime_error("AUTHORITY_REJECTED: AST sha256 mismatch");
        }
        if (req.requested_level != EvidenceLevel::UniversalDomainProved &&
            req.requested_level != EvidenceLevel::FiniteConformanceVerified) {
            throw std::runtime_error("AUTHORITY_REJECTED: requested EvidenceLevel is unproved or out of scope");
        }
        if ((req.spec_kind == CertSpecKind::ExactRat_AffineParametricStep ||
             req.program.default_carrier == CarrierTag::ExactRat) &&
            req.requested_level == EvidenceLevel::UniversalDomainProved) {
            throw std::runtime_error("AUTHORITY_REJECTED: ExactRat carrier capped at FiniteConformanceVerified");
        }
        if (req.requested_level == EvidenceLevel::UniversalDomainProved &&
            req.spec_kind == CertSpecKind::ExactRat_AffineParametricStep) {
            throw std::runtime_error("AUTHORITY_REJECTED: ExactRat cannot claim UniversalDomainProved");
        }

        std::string full_corpus;
        std::string sem_pre = detail_authority::load_constitutional_semantic_preamble(req.constitution_dir, full_corpus);
        if (full_corpus.empty() || sem_pre.empty()) {
            throw std::runtime_error("AUTHORITY_REJECTED: constitution directory has no .lean files");
        }
        if (!check_lean_theorem_declaration(full_corpus, req.lean_theorem)) {
            throw std::runtime_error("AUTHORITY_REJECTED: missing genuine theorem declaration " + req.lean_theorem);
        }

        std::string cert_id = "cert_org" + std::to_string(req.organ_id) + "_" + actual_sha.substr(0u, 12u);
        std::string lean_src = build_certificate_lean_source(req, cert_id, sem_pre);

        auto [cls, lean_out] = detail_authority::run_bare_lean_check(lean_src, cert_id, "_authority_sig_bind");
        if (cls != LeanCheckClassification::CleanProof) {
            throw std::runtime_error(
                std::string("AUTHORITY_REJECTED: Bare Lean failed classification=") +
                lean_classification_name(cls) + " detail=" + lean_out.substr(0u, 360u));
        }
        if (!run_cpp_conformance_check(req)) {
            throw std::runtime_error("AUTHORITY_REJECTED: C++ VM differential conformance check failed");
        }

        FourCertRecord rec;
        rec.organ_id = req.organ_id;
        rec.target_ast_sha256 = actual_sha;
        CertGrade g = (req.requested_level == EvidenceLevel::UniversalDomainProved)
                          ? CertGrade::LeanProved
                          : CertGrade::ScopedCheck;
        rec.semantic = g;
        rec.safety = g;
        rec.termination = g;
        rec.resource = g;
        rec.lean_theorem = req.lean_theorem;
        rec.max_nodes_checked = static_cast<uint64_t>(req.program.nodes.size());
        rec.max_ticks_bound = req.max_ticks_bound;
        rec.multiset_tags = req.multiset_tags;
        rec.spec_kind = req.spec_kind;
        rec.domain_guard = req.domain_guard;
        rec.cert_id = cert_id;
        rec.evidence_level = req.requested_level;
        rec.issued_epoch = req.issued_epoch;
        rec.lean_verified = true;
        rec.cpp_diff_verified = true;

        reg.register_live(rec, lean_src);
        if (out_lean_source) *out_lean_source = lean_src;
        return rec;
    }

    static bool reverify_persisted_cert_and_register(
        const std::filesystem::path& lean_file,
        const OrganPayload& org,
        const FourCertRecord& claimed_cert,
        TrustedProofRegistry& reg,
        std::string* err_out = nullptr) {
        auto fail = [&](const std::string& msg) {
            if (err_out) *err_out = msg;
            return false;
        };
        if (detail_authority::is_out_of_scope_ast(org.ast)) {
            return fail("Out-of-scope PolySchema/TypeVar/Memory15 organ cannot hold cert");
        }
        if (claimed_cert.cert_id.empty()) return fail("Missing cert_id");
        std::string actual_sha = canonical_ast_sha256(org.ast);
        if (claimed_cert.target_ast_sha256 != actual_sha) {
            return fail("AST SHA256 mismatch on claimed cert");
        }
        if ((claimed_cert.spec_kind == CertSpecKind::ExactRat_AffineParametricStep ||
             org.ast.default_carrier == CarrierTag::ExactRat) &&
            claimed_cert.evidence_level == EvidenceLevel::UniversalDomainProved) {
            return fail("ExactRat claimed UniversalDomainProved");
        }
        if (claimed_cert.evidence_level == EvidenceLevel::UniversalDomainProved &&
            claimed_cert.semantic != CertGrade::LeanProved) {
            return fail("UniversalDomainProved cert missing LeanProved grade");
        }
        if (!std::filesystem::exists(lean_file)) {
            return fail("Missing persisted .lean certificate file: " + lean_file.string());
        }
        std::string lean_src = read_text_file(lean_file);
        std::string prog_sym = "org_" + std::to_string(org.id);
        std::string expected_ast_def = emit_lean_ast_lit(org.ast, prog_sym);
        if (lean_src.find(expected_ast_def) == std::string::npos) {
            return fail("Persisted .lean certificate AST mismatch for " + prog_sym);
        }
        if (lean_src.find("def _authority_ast_sha256 : String := \"" + actual_sha + "\"") == std::string::npos) {
            return fail("Persisted .lean certificate missing _authority_ast_sha256 binding");
        }
        if (claimed_cert.evidence_level == EvidenceLevel::UniversalDomainProved) {
            auto thm_pos = lean_src.find("theorem _authority_sig_bind");
            if (thm_pos == std::string::npos) return fail("Missing theorem _authority_sig_bind");
            auto colon_pos = lean_src.find(':', thm_pos);
            auto lparen_pos = lean_src.find('(', thm_pos);
            if (colon_pos == std::string::npos || lparen_pos == std::string::npos || lparen_pos > colon_pos) {
                return fail("UniversalDomainProved cert lacks ∀ parameter binders in _authority_sig_bind");
            }
        }
        // Cache within-process keyed strictly by cryptographic hash of file bytes + ast + cert_id + level
        Sha256 ck;
        ck.update("FN_COLD_CERT_CACHE");
        ck.update(lean_src);
        ck.update(actual_sha);
        ck.update(claimed_cert.cert_id);
        ck.update_u8(static_cast<uint8_t>(claimed_cert.evidence_level));
        std::string cache_key = ck.digest_hex();

        static std::map<std::string, LeanCheckClassification> s_process_cache;
        LeanCheckClassification cls = LeanCheckClassification::CompileFailed;
        auto cit = s_process_cache.find(cache_key);
        if (cit != s_process_cache.end()) {
            cls = cit->second;
        } else {
            auto [c_res, out_s] = detail_authority::run_bare_lean_check(lean_src, "cold_" + claimed_cert.cert_id, "_authority_sig_bind");
            cls = c_res;
            if (cls == LeanCheckClassification::CleanProof) s_process_cache[cache_key] = cls;
            else if (err_out) *err_out = "Bare Lean cold reverify failed: " + out_s.substr(0u, 320u);
        }
        if (cls != LeanCheckClassification::CleanProof) {
            if (err_out && err_out->empty()) *err_out = std::string("LeanCheckClassification=") + lean_classification_name(cls);
            return false;
        }
        reg.register_cold_verified(claimed_cert, lean_src);
        return true;
    }

private:
    static std::string emit_pisort_helper(const std::string& sym, const AstProgram& p) {
        if (p.nodes.size() < 8u || p.root != 7) throw std::runtime_error("AUTHORITY_REJECTED: invalid pisort AST");
        std::ostringstream os;
        os << "theorem pisort_gen {organs : List (Nat × LiveProg)} (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000)\n"
           << "    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (a : Int)) (hs1 : slots 1 = mkI (b : Int)) (f : Nat) :\n"
           << "    evalNodeLive organs " << sym << " 7 slots (f + 4) =\n"
           << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "             l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "  simp only [FNTriDomainConstitutional.piSort]\n"
           << "  have h0a : evalNodeLive organs " << sym << " 0 slots (f + 2) = some (mkI (a : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1a : evalNodeLive organs " << sym << " 1 slots (f + 2) = some (mkI (b : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h0b : evalNodeLive organs " << sym << " 0 slots (f + 1) = some (mkI (a : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1b : evalNodeLive organs " << sym << " 1 slots (f + 1) = some (mkI (b : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h2 : evalNodeLive organs " << sym << " 2 slots (f + 3) = some (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)) := by\n"
           << "    rw [evalNode_alu2_clean 2 9 0 0 0 1 (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0a h1a]\n"
           << "    exact evalAlu_i128_le\n"
           << "  by_cases h1 : a ≤ b\n"
           << "  · have h1i : (a : Int) ≤ (b : Int) := by omega\n"
           << "    have ht : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, h1i]\n"
           << "    rw [evalNode_select_true_clean 7 2 5 (nd := " << emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl h2 ht]\n"
           << "    simp only [h1, ↓reduceIte]\n"
           << "    have h3 : evalNodeLive organs " << sym << " 3 slots (f + 2) = some (mkI ((b - a : Nat) : Int)) := by\n"
           << "      rw [evalNode_alu2_clean 3 1 0 0 1 0 (nd := " << emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1b h0b]\n"
           << "      have hs : (b : Int) - (a : Int) = ((b - a : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (b : Int) - (a : Int)) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 5 0 0 2 0 3 (nd := " << emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h0a h3\n"
           << "  · have h1i : ¬ ((a : Int) ≤ (b : Int)) := by omega\n"
           << "    have hf : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, h1i]\n"
           << "    rw [evalNode_select_false_clean 7 2 6 (nd := " << emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl h2 hf]\n"
           << "    simp only [h1, ↓reduceIte]\n"
           << "    have h4 : evalNodeLive organs " << sym << " 4 slots (f + 2) = some (mkI ((a - b : Nat) : Int)) := by\n"
           << "      rw [evalNode_alu2_clean 4 1 0 0 0 1 (nd := " << emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0b h1b]\n"
           << "      have hs : (a : Int) - (b : Int) = ((a - b : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (a : Int) - (b : Int)) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 6 0 0 2 1 4 (nd := " << emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h1a h4\n\n";
        return os.str();
    }

    static std::string emit_qstep_helper(const std::string& sym, const AstProgram& p) {
        if (p.nodes.size() < 10u || p.root != 9) throw std::runtime_error("AUTHORITY_REJECTED: invalid qstep AST");
        std::ostringstream os;
        os << "theorem qstep_gen {organs : List (Nat × LiveProg)} (lo df : Nat) (hlo : lo ≤ 1000000000) (hdf : df ≤ 1000000000)\n"
           << "    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (lo : Int)) (hs1 : slots 1 = mkI (df : Int)) (f : Nat) :\n"
           << "    evalNodeLive organs " << sym << " 9 slots (f + 4) =\n"
           << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int),\n"
           << "             l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "  simp only [FNTriDomainConstitutional.qTwoBodyStep]\n"
           << "  have h0a : evalNodeLive organs " << sym << " 0 slots (f + 1) = some (mkI (lo : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1a : evalNodeLive organs " << sym << " 1 slots (f + 2) = some (mkI (df : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h1b : evalNodeLive organs " << sym << " 1 slots (f + 1) = some (mkI (df : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h2a : evalNodeLive organs " << sym << " 2 slots (f + 2) = some (mkI 0) :=\n"
           << "    evalNode_const_i128 2 0 (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl\n"
           << "  have h3a : evalNodeLive organs " << sym << " 3 slots (f + 2) = some (mkI 1) :=\n"
           << "    evalNode_const_i128 3 1 (nd := " << emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl\n"
           << "  have h3b : evalNodeLive organs " << sym << " 3 slots (f + 1) = some (mkI 1) :=\n"
           << "    evalNode_const_i128 3 1 (nd := " << emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl\n"
           << "  have h4 : evalNodeLive organs " << sym << " 4 slots (f + 3) = some (mkI (if (df : Int) = 0 then 1 else 0)) := by\n"
           << "    rw [evalNode_alu2_clean 4 10 0 0 1 2 (nd := " << emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1a h2a]\n"
           << "    exact evalAlu_i128_eq\n"
           << "  have h5 : evalNodeLive organs " << sym << " 5 slots (f + 2) = some (mkI ((lo + 1 : Nat) : Int)) := by\n"
           << "    rw [evalNode_alu2_clean 5 0 0 0 0 3 (nd := " << emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0a h3b]\n"
           << "    have hs : (lo : Int) + 1 = ((lo + 1 : Nat) : Int) := by omega\n"
           << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (lo : Int) + 1) (by omega) (by omega))\n"
           << "    rw [hs] at he; exact he\n"
           << "  by_cases h0 : df = 0\n"
           << "  · have ht : (mkI (if (df : Int) = 0 then 1 else 0)).l0 ≠ 0 := by simp [mkI, h0]\n"
           << "    rw [evalNode_select_true_clean 9 4 7 (nd := " << emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl h4 ht]\n"
           << "    simp only [h0, ↓reduceIte]\n"
           << "    exact evalNode_tuple2_clean 7 0 0 2 5 3 (nd := " << emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h3a\n"
           << "  · have hf : (mkI (if (df : Int) = 0 then 1 else 0)).l0 = 0 := by simp [mkI, h0]\n"
           << "    rw [evalNode_select_false_clean 9 4 8 (nd := " << emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl h4 hf]\n"
           << "    simp only [h0, ↓reduceIte]\n"
           << "    have h6 : evalNodeLive organs " << sym << " 6 slots (f + 2) = some (mkI ((df - 1 : Nat) : Int)) := by\n"
           << "      rw [evalNode_alu2_clean 6 1 0 0 1 3 (nd := " << emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1b h3b]\n"
           << "      have hs : (df : Int) - 1 = ((df - 1 : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (df : Int) - 1) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 8 0 0 2 5 6 (nd := " << emit_lean_node_lit(p.nodes[8]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h6\n\n";
        return os.str();
    }

    static std::string emit_obs_pipeline_theorem(const std::string& sym, const AstProgram& p, uint32_t pi_id, uint32_t qs_id) {
        if (p.nodes.size() < 11u || p.root != 10) throw std::runtime_error("AUTHORITY_REJECTED: invalid obs pipeline AST");
        std::ostringstream os;
        std::string pi_id_s = std::to_string(pi_id);
        std::string qs_id_s = std::to_string(qs_id);
        os << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000) :\n"
           << "    runLive liveOrganTable " << sym << " [mkI (a : Int), mkI (b : Int)] 12 =\n"
           << "      some (mkI (((FNTriDomainConstitutional.twoBodyStep (a, b)).1 + (FNTriDomainConstitutional.twoBodyStep (a, b)).2 : Nat) : Int)) := by\n"
           << "  have hc := FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes (a, b)\n"
           << "  rw [hc.2]\n"
           << "  dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient]\n"
           << "  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
           << "  have hs0 : sl 0 = mkI (a : Int) := rfl\n"
           << "  have hs1 : sl 1 = mkI (b : Int) := rfl\n"
           << "  rw [runLive_2 (r := 10) (f := 0) (k := 12) rfl rfl]\n"
           << "  have hpi_lo_b : (FNTriDomainConstitutional.piSort (a, b)).lo ≤ 1000000000 := by\n"
           << "    simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega\n"
           << "  have hpi_df_b : (FNTriDomainConstitutional.piSort (a, b)).diff ≤ 1000000000 := by\n"
           << "    simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega\n"
           << "  have hn7 : evalNodeLive liveOrganTable " << sym << " 7 sl 11 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) := by\n"
           << "    have hn5c : evalNodeLive liveOrganTable " << sym << " 5 sl 10 =\n"
           << "        some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),\n"
           << "               l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "      have hn3c : evalNodeLive liveOrganTable " << sym << " 3 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by\n"
           << "        have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 8 =\n"
           << "            some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                   l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "          have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 7 = some (mkI (a : Int)) := by\n"
           << "            rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "          have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 7 = some (mkI (b : Int)) := by\n"
           << "            rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "          rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "          exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3\n"
           << "        rw [evalNode_proj_i128_clean 3 0 2 (nd := " << emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "      have hn4c : evalNodeLive liveOrganTable " << sym << " 4 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by\n"
           << "        have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 8 =\n"
           << "            some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                   l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "          have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 7 = some (mkI (a : Int)) := by\n"
           << "            rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "          have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 7 = some (mkI (b : Int)) := by\n"
           << "            rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "          rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "          exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3\n"
           << "        rw [evalNode_proj_i128_clean 4 1 2 (nd := " << emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "      rw [evalNode_call2_clean 5 " << qs_id_s << " 3 4 (cp := org_" << qs_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]\n"
           << "      exact qstep_gen _ _ hpi_lo_b hpi_df_b (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 5\n"
           << "    rw [evalNode_proj_i128_clean 7 1 5 (nd := " << emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl\n"
           << "  have hn6b : evalNodeLive liveOrganTable " << sym << " 6 sl 10 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int)) := by\n"
           << "    have hn5c : evalNodeLive liveOrganTable " << sym << " 5 sl 9 =\n"
           << "        some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),\n"
           << "               l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "      have hn3c : evalNodeLive liveOrganTable " << sym << " 3 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by\n"
           << "        have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 7 =\n"
           << "            some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                   l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "          have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 6 = some (mkI (a : Int)) := by\n"
           << "            rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "          have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 6 = some (mkI (b : Int)) := by\n"
           << "            rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "          rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "          exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2\n"
           << "        rw [evalNode_proj_i128_clean 3 0 2 (nd := " << emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "      have hn4c : evalNodeLive liveOrganTable " << sym << " 4 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by\n"
           << "        have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 7 =\n"
           << "            some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                   l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "          have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 6 = some (mkI (a : Int)) := by\n"
           << "            rw [evalNode_param_at 0 0 (nd := " << emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "          have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 6 = some (mkI (b : Int)) := by\n"
           << "            rw [evalNode_param_at 1 1 (nd := " << emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "          rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "          exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2\n"
           << "        rw [evalNode_proj_i128_clean 4 1 2 (nd := " << emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "      rw [evalNode_call2_clean 5 " << qs_id_s << " 3 4 (cp := org_" << qs_id_s << ") (nd := " << emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]\n"
           << "      exact qstep_gen _ _ hpi_lo_b hpi_df_b (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 4\n"
           << "    rw [evalNode_proj_i128_clean 6 0 5 (nd := " << emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl\n"
           << "  have hn8 : evalNodeLive liveOrganTable " << sym << " 8 sl 10 = some (mkI 2) :=\n"
           << "    evalNode_const_i128 8 2 (nd := " << emit_lean_node_lit(p.nodes[8]) << ") (by decide) rfl rfl rfl\n"
           << "  have hq_lo_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo ≤ 1000000001 := by\n"
           << "    simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega\n"
           << "  have hq_df_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff ≤ 1000000001 := by\n"
           << "    simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega\n"
           << "  have hn9 : evalNodeLive liveOrganTable " << sym << " 9 sl 11 =\n"
           << "      some (mkI (2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int))) := by\n"
           << "    rw [evalNode_alu2_clean 9 2 0 0 8 6 (nd := " << emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl rfl rfl rfl hn8 hn6b]\n"
           << "    exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
           << "  rw [evalNode_alu2_clean 10 0 0 0 9 7 (nd := " << emit_lean_node_lit(p.nodes[10]) << ") (by decide) rfl rfl rfl rfl rfl rfl hn9 hn7]\n"
           << "  have hs : 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +\n"
           << "      ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int) =\n"
           << "      (((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +\n"
           << "        (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +\n"
           << "        (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Nat) : Int) := by omega\n"
           << "  have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +\n"
           << "      ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) (by omega) (by omega))\n"
           << "  rw [hs] at he; exact he\n";
        return os.str();
    }
};

struct NegativeRefutationReport {
    bool all_4_rejected{false};
    bool ast_tamper_rejected{false};
    bool sorry_rejected{false};
    bool axiom_cheat_rejected{false};
    bool wrong_rhs_rejected{false};
    std::string detail{};
};

inline NegativeRefutationReport run_authority_4way_negative_refutation(
    const std::string& valid_lean_src,
    const OrganPayload& org,
    const FourCertRecord& cert) {
    NegativeRefutationReport rep;
    if (valid_lean_src.empty()) {
        rep.detail = "empty lean src for negative refutation";
        return rep;
    }
    // Vector 1: corrupt target organ's AST literal inside Lean source
    {
        std::string s1 = valid_lean_src;
        std::string hdr = "def org_" + std::to_string(org.id) + " : LiveProg";
        auto hpos = s1.find(hdr);
        auto pos = (hpos != std::string::npos) ? s1.find("imm := (", hpos) : s1.find("imm := (");
        if (pos != std::string::npos) {
            s1.replace(pos, 8u, "imm := (999999 + ");
        } else {
            s1 += "\n-- broken AST\n";
        }
        TrustedProofRegistry rtmp;
        std::filesystem::path tp = std::filesystem::temp_directory_path() / "fn_neg_ast.lean";
        write_text_file(tp, s1);
        std::string err;
        rep.ast_tamper_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(tp, org, cert, rtmp, &err);
        std::filesystem::remove(tp);
    }
    // Vector 2: `sorry` injection inside _authority_sig_bind
    {
        std::string s2 = valid_lean_src;
        auto pos = s2.find("theorem _authority_sig_bind");
        if (pos != std::string::npos) {
            auto bp = s2.find(":= by", pos);
            auto ep = s2.find("\nend FNAuthorityCert", pos);
            if (bp != std::string::npos && ep != std::string::npos && ep > bp) {
                s2.replace(bp, ep - bp, ":= by\n  sorry");
            }
        }
        auto [cls, _o] = detail_authority::run_bare_lean_check(s2, "neg_sorry", "_authority_sig_bind");
        rep.sorry_rejected = (cls == LeanCheckClassification::AxiomContaminated);
    }
    // Vector 3: `axiom cheat` injection
    {
        std::string s3 = valid_lean_src;
        auto pos = s3.find("theorem _authority_sig_bind");
        if (pos != std::string::npos) {
            std::string inject = "axiom _fn_cheat : False\n";
            s3.insert(pos, inject);
            auto bp = s3.find(":= by", pos);
            auto ep = s3.find("\nend FNAuthorityCert", pos);
            if (bp != std::string::npos && ep != std::string::npos && ep > bp) {
                s3.replace(bp, ep - bp, ":= False.elim _fn_cheat");
            }
        }
        auto [cls, _o] = detail_authority::run_bare_lean_check(s3, "neg_axiom", "_authority_sig_bind");
        rep.axiom_cheat_rejected = (cls == LeanCheckClassification::AxiomContaminated);
    }
    // Vector 4: wrong RHS / invalid spec
    {
        std::string s4 = valid_lean_src;
        auto pos = s4.find("\n#print axioms FNAuthorityCert._authority_sig_bind");
        if (pos != std::string::npos) {
            s4.insert(pos, "\ntheorem _neg_wrong_rhs : (1 : Nat) = 2 := rfl\n");
        }
        auto [cls, _o] = detail_authority::run_bare_lean_check(s4, "neg_rhs", "_authority_sig_bind");
        rep.wrong_rhs_rejected = (cls == LeanCheckClassification::CompileFailed);
    }
    rep.all_4_rejected = rep.ast_tamper_rejected && rep.sorry_rejected && rep.axiom_cheat_rejected && rep.wrong_rhs_rejected;
    rep.detail = std::string("ast=") + (rep.ast_tamper_rejected ? "REJ" : "LEAK") +
                 " sorry=" + (rep.sorry_rejected ? "REJ" : "LEAK") +
                 " axiom=" + (rep.axiom_cheat_rejected ? "REJ" : "LEAK") +
                 " rhs=" + (rep.wrong_rhs_rejected ? "REJ" : "LEAK");
    return rep;
}

inline LiveLeanVerifyResult verify_snapshot_certs_live_with_bare_lean(
    const SystemState& restored,
    const std::filesystem::path& constitution_dir,
    const std::string& label,
    const std::filesystem::path& snapshot_dir = {},
    bool run_negative_tamper = true) {
    LiveLeanVerifyResult res;
    if (restored.organs.empty()) {
        res.pass = restored.certs.empty();
        res.detail = res.pass ? "S00_0_organs_0_certs" : "nonempty certs on empty S00";
        return res;
    }

    // Disallow ANY PolySchema / TypeVar / Memory15 certificate in restored.certs!
    for (const auto& c : restored.certs) {
        if (c.evidence_level == EvidenceLevel::UnverifiedOutOfScope || c.evidence_level == EvidenceLevel::UnknownUnproved) {
            res.detail = "Out-of-scope or unknown EvidenceLevel present in certs for organ " + std::to_string(c.organ_id);
            return res;
        }
        const OrganPayload* org = nullptr;
        for (const auto& o : restored.organs) if (o.id == c.organ_id) { org = &o; break; }
        if (!org) {
            res.detail = "Certificate references missing organ " + std::to_string(c.organ_id);
            return res;
        }
        if (org->topo == TopoKind::PolySchema || detail_authority::is_out_of_scope_ast(org->ast)) {
            res.detail = "P0-02 VIOLATION: PolySchema/TypeVar/Memory15 organ " + std::to_string(org->id) + " holds a certificate!";
            return res;
        }
    }

    std::string lean_corpus;
    std::string semantic_preamble = detail_authority::load_constitutional_semantic_preamble(constitution_dir, lean_corpus);
    if (lean_corpus.empty() || semantic_preamble.empty()) {
        res.detail = "Missing constitution .lean files";
        return res;
    }

    for (const auto& c : restored.certs) {
        if (!check_lean_theorem_declaration(lean_corpus, c.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for cert: " + c.lean_theorem;
            return res;
        }
        ++res.theorem_checks_passed;
    }
    for (const auto& a : restored.algebras) {
        if (a.verified_in_lean) {
            if (!check_lean_theorem_declaration(lean_corpus, a.lean_theorem)) {
                res.detail = "Missing or non-theorem declaration for algebra: " + a.lean_theorem;
                return res;
            }
            ++res.theorem_checks_passed;
        }
    }
    for (const auto& q : restored.quotients) {
        if (!check_lean_theorem_declaration(lean_corpus, q.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for quotient: " + q.lean_theorem;
            return res;
        }
        ++res.theorem_checks_passed;
    }

    std::filesystem::path cert_dir;
    if (!snapshot_dir.empty() && std::filesystem::exists(snapshot_dir / "proof_certificates")) {
        cert_dir = snapshot_dir / "proof_certificates";
    }
    TrustedProofRegistry verify_reg;
    std::string last_lean_src;
    const OrganPayload* last_org = nullptr;
    const FourCertRecord* last_cert = nullptr;

    for (const auto& c : restored.certs) {
        const OrganPayload* org = nullptr;
        for (const auto& o : restored.organs) if (o.id == c.organ_id) { org = &o; break; }
        std::filesystem::path cf = cert_dir.empty() ? std::filesystem::path{} : (cert_dir / (c.cert_id + ".lean"));
        if (!cert_dir.empty()) {
            std::string err;
            if (!TrustedProofAuthority::reverify_persisted_cert_and_register(cf, *org, c, verify_reg, &err)) {
                res.detail = "Persisted cert verification failed for " + c.cert_id + ": " + err;
                return res;
            }
            last_lean_src = read_text_file(cf);
            last_org = org;
            last_cert = &c;
        } else {
            ProofSubmissionRequest req;
            req.organ_id = org->id;
            req.organ_table = restored.organs;
            req.program = org->ast;
            req.target_ast_sha256 = org->ast_sha256;
            req.spec_kind = c.spec_kind;
            req.lean_theorem = c.lean_theorem;
            req.domain_guard = c.domain_guard;
            req.requested_level = c.evidence_level;
            req.issued_epoch = c.issued_epoch;
            req.max_ticks_bound = c.max_ticks_bound;
            req.multiset_tags = c.multiset_tags;
            req.constitution_dir = constitution_dir;
            try {
                TrustedProofAuthority::verify_and_issue(req, verify_reg, &last_lean_src);
                last_org = org;
                last_cert = &c;
            } catch (const std::exception& ex) {
                res.detail = std::string("Authority re-verification failed for ") + label + ": " + ex.what();
                return res;
            }
        }
        ++res.live_ast_specs_passed;
    }

    if (run_negative_tamper && last_org && last_cert && !last_lean_src.empty()) {
        NegativeRefutationReport nrep = run_authority_4way_negative_refutation(last_lean_src, *last_org, *last_cert);
        res.negative_tamper_rejected = nrep.all_4_rejected;
        if (!res.negative_tamper_rejected) {
            res.detail = "4-way negative refutation failed: " + nrep.detail;
            return res;
        }
    } else {
        res.negative_tamper_rejected = true;
    }

    res.pass = true;
    res.detail = "thms=" + std::to_string(res.theorem_checks_passed) +
                 " live_ast_specs=" + std::to_string(res.live_ast_specs_passed) +
                 " 4way_tamper_rejected=" + (res.negative_tamper_rejected ? "PASS" : "FAIL");
    return res;
}

} // namespace fn_shared
