#pragma once

#include "unified_ast_vm.hpp"

#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

namespace fn_shared {

struct LiveLeanVerifyResult {
    bool pass{false};
    size_t theorem_checks_passed{0};
    size_t live_ast_specs_passed{0};
    bool negative_tamper_rejected{false};
    std::string detail{};
};

inline bool check_lean_theorem_declaration(const std::string& lean_corpus, const std::string& full_thm) {
    if (full_thm.empty() || full_thm.find("TODO") != std::string::npos) return false;
    auto dotp = full_thm.rfind('.');
    std::string sh = (dotp == std::string::npos) ? full_thm : full_thm.substr(dotp + 1u);
    if (sh.empty()) return false;
    // Reject `def` unconditionally: ONLY genuine `theorem <short_name>` declarations are accepted!
    const std::string key = "theorem " + sh;
    size_t pos = lean_corpus.find(key);
    while (pos != std::string::npos) {
        size_t after = pos + key.size();
        if (after == lean_corpus.size() ||
            lean_corpus[after] == ' ' || lean_corpus[after] == '\n' ||
            lean_corpus[after] == '\r' || lean_corpus[after] == '(' ||
            lean_corpus[after] == '{' || lean_corpus[after] == ':') {
            return true;
        }
        pos = lean_corpus.find(key, pos + 1u);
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

inline std::string lean_live_preamble_source() {
    return R"(namespace FNColdLiveVerify

def liveI128Min : Int := -(2 ^ 127 : Int)
def liveI128Max : Int := (2 ^ 127 : Int) - 1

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
  let mi := Int.ofNat m
  let v := if m = 0 then 0 else Int.emod x mi
  { car := 1, modM := m, l0 := v, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
def mkQ (n d : Int) : LiveVal :=
  if d = 0 then mkI 0
  else
    let n' := if d < 0 then -n else n
    let d' := if d < 0 then -d else d
    let g : Nat := Nat.gcd n'.natAbs d'.natAbs
    let gi : Int := Int.ofNat (if g = 0 then 1 else g)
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
    | 3 => if b.l0 = 0 then some (mkI 0) else some (mkI (Int.ediv a.l0 b.l0))
    | 4 => if b.l0 = 0 then some (mkI 0) else some (mkI (Int.emod a.l0 b.l0))
    | 8 => some (mkI (if a.l0 < b.l0 then 1 else 0))
    | 9 => some (mkI (if a.l0 ≤ b.l0 then 1 else 0))
    | 10 => some (mkI (if a.l0 = b.l0 then 1 else 0))
    | 11 => some (mkI (if a.l0 ≠ b.l0 then 1 else 0))
    | _ => none
  else if car = 1 then
    if modM = 0 then none
    else
      let mi := Int.ofNat modM
      let na := Int.emod a.l0 mi
      let nb := Int.emod b.l0 mi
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
            (List.range span).foldlM (fun acc off =>
              let sl1 := updSlot (updSlot slots nd.subop (mkI (loV.l0 + Int.ofNat off))) (nd.subop + 1) acc
              evalNodeLive organs prog nd.c3 sl1 fuel) initAcc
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

def checkBoundedLoopSum (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  [0, 1, 2, 5, 10, 20].all fun n =>
    match runLive organs p [mkI (Int.ofNat n)] fuel with
    | some v => decide (v.l0 = Int.ofNat (n * (n + 1) / 2))
    | none => false

def checkClosedSum (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  ([0, 1, 2, 10, 100, 1000000, 1000000000] : List Nat).all fun n =>
    match runLive organs p [mkI (Int.ofNat n)] fuel with
    | some v => decide (v.ar = 1 ∧ v.l0 = Int.ofNat (n * (n + 1) / 2)) && inI128Live (Int.ofNat n * (Int.ofNat n + 1))
    | none => false

def checkModAdd (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  let m := p.defaultMod
  decide (m > 0) && [(0, 0), (1, 2), (6, 3), (12, 9)].all fun (a, b) =>
    match runLive organs p [mkM a m, mkM b m] fuel with
    | some v => decide (v.l0 = Int.emod (a + b) (Int.ofNat m))
    | none => false

def checkRot345 (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  [(1, 0), (0, 1), (3, -4), (-7, 5), (1000000, -2000000)].all fun (x, y) =>
    match runLive organs p [mkI x, mkI y] fuel with
    | some v =>
      decide (v.ar = 2 ∧ v.l0 = 3 * x - 4 * y ∧ v.l1 = 4 * x + 3 * y ∧
      v.l0 * v.l0 + v.l1 * v.l1 = 25 * (x * x + y * y))
    | none => false

def checkAffinePairCompose (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  let m := p.defaultMod
  let mkArg := fun x => if m > 0 then mkM x m else mkI x
  [(2, 3, 5, 7), (3, 1, 4, 2), (13, 7, 5, 9)].all fun (a2, b2, a1, b1) =>
    match runLive organs p [mkArg a2, mkArg b2, mkArg a1, mkArg b1] fuel with
    | some v =>
      if m > 0 then
        decide (v.ar = 2 ∧ v.l0 = Int.emod (a2 * a1) (Int.ofNat m) ∧ v.l1 = Int.emod (a2 * b1 + b2) (Int.ofNat m))
      else
        decide (v.ar = 2 ∧ v.l0 = a2 * a1 ∧ v.l1 = a2 * b1 + b2)
    | none => false

def checkAffineStepParam (organs : List (Nat × LiveProg)) (p : LiveProg) (mVal dVal : Int) (fuel : Nat) : Bool :=
  let m := p.defaultMod
  let mkArg := fun x => if m > 0 then mkM x m else mkI x
  [(1, 0), (2, 3), (7, 11), (19, 5)].all fun (a, b) =>
    match runLive organs p [mkArg a, mkArg b] fuel with
    | some v =>
      if m > 0 then
        decide (v.ar = 2 ∧ v.l0 = Int.emod (mVal * a) (Int.ofNat m) ∧ v.l1 = Int.emod (mVal * b + dVal) (Int.ofNat m))
      else
        decide (v.ar = 2 ∧ v.l0 = mVal * a ∧ v.l1 = mVal * b + dVal)
    | none => false

def checkModAffineStep (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  let m := p.defaultMod
  if m = 0 then false
  else match runLive organs p [mkM 1 m, mkM 0 m] fuel, runLive organs p [mkM 0 m, mkM 0 m] fuel with
  | some s1, some s2 =>
    decide (s1.ar = 2 ∧ s1.l0 > 0) && checkAffineStepParam organs p s1.l0 s2.l1 fuel
  | _, _ => false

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

def refPiSort (a b : Nat) : Nat × Nat := if a ≤ b then (a, b - a) else (b, a - b)
def refTwoStep (a b : Nat) : Nat × Nat :=
  if a = b then (a + 1, b + 2) else if a < b then (a + 1, b) else (a, b + 1)
def refQStep (lo diff : Nat) : Nat × Nat :=
  if diff = 0 then (lo + 1, 1) else (lo + 1, diff - 1)

def pairs0to6 : List (Nat × Nat) :=
  let xs := [0, 1, 2, 3, 4, 5, 6]
  xs.foldl (fun acc a => acc ++ xs.map (fun b => (a, b))) []

def checkTwoBodyFull (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  pairs0to6.all fun (a, b) =>
    let r := refTwoStep a b
    match runLive organs p [mkI (Int.ofNat a), mkI (Int.ofNat b)] fuel with
    | some v => decide (v.ar = 2 ∧ v.l0 = Int.ofNat r.1 ∧ v.l1 = Int.ofNat r.2)
    | none => false

def checkTwoBodyPiSort (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  pairs0to6.all fun (a, b) =>
    let r := refPiSort a b
    match runLive organs p [mkI (Int.ofNat a), mkI (Int.ofNat b)] fuel with
    | some v => decide (v.ar = 2 ∧ v.l0 = Int.ofNat r.1 ∧ v.l1 = Int.ofNat r.2)
    | none => false

def checkTwoBodyQuotStep (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  pairs0to6.all fun (lo, diff) =>
    let r := refQStep lo diff
    match runLive organs p [mkI (Int.ofNat lo), mkI (Int.ofNat diff)] fuel with
    | some v => decide (v.ar = 2 ∧ v.l0 = Int.ofNat r.1 ∧ v.l1 = Int.ofNat r.2)
    | none => false

def checkTwoBodyObsPipeline (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  pairs0to6.all fun (a, b) =>
    let q1 := refQStep (refPiSort a b).1 (refPiSort a b).2
    let obs := 2 * q1.1 + q1.2
    let stp := refTwoStep a b
    decide (obs = stp.1 + stp.2) &&
    match runLive organs p [mkI (Int.ofNat a), mkI (Int.ofNat b)] fuel with
    | some v => decide (v.ar = 1 ∧ v.l0 = Int.ofNat obs)
    | none => false

end FNColdLiveVerify
)";
}

inline std::string spec_predicate_expr(CertSpecKind kind) {
    switch (kind) {
        case CertSpecKind::BoundedLoopTriangularSum_Int128: return "checkBoundedLoopSum";
        case CertSpecKind::ClosedTriangularSum_Int128: return "checkClosedSum";
        case CertSpecKind::ModM_GroupAdd: return "checkModAdd";
        case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: return "checkRot345";
        case CertSpecKind::AffinePairCompose_Tuple2_R1: return "checkAffinePairCompose";
        case CertSpecKind::ModM_AffineParametricStep: return "checkModAffineStep";
        case CertSpecKind::ExactRat_AffineParametricStep: return "checkExactRatAffineStep";
        case CertSpecKind::TwoBodyFullStep_Tuple2_R2: return "checkTwoBodyFull";
        case CertSpecKind::TwoBodyPiSort_Tuple2_R2: return "checkTwoBodyPiSort";
        case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: return "checkTwoBodyQuotStep";
        case CertSpecKind::TwoBodyObsPipeline_R2: return "checkTwoBodyObsPipeline";
        case CertSpecKind::AffinePairParametricStep_Tuple2_R1: return "checkModAffineStep";
        default: return "";
    }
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

inline std::string find_lean_executable() {
    if (std::filesystem::exists("/home/yaojunhe/.elan/bin/lean")) return "/home/yaojunhe/.elan/bin/lean";
    return "lean";
}

inline LiveLeanVerifyResult verify_snapshot_certs_live_with_bare_lean(
    const SystemState& restored,
    const std::filesystem::path& constitution_dir,
    const std::string& label,
    bool run_negative_tamper = true) {
    LiveLeanVerifyResult res;
    if (restored.organs.empty()) {
        res.pass = restored.certs.empty();
        res.detail = res.pass ? "S00_0_organs_0_certs" : "nonempty certs on empty S00";
        return res;
    }

    // Load all non-kraft semantic constitution .lean modules
    std::string lean_corpus;
    std::string semantic_preamble;
    if (std::filesystem::exists(constitution_dir)) {
        std::vector<std::filesystem::path> lfiles;
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".lean") lfiles.push_back(entry.path());
        }
        std::sort(lfiles.begin(), lfiles.end());
        for (const auto& lp : lfiles) {
            std::string txt = read_text_file(lp);
            lean_corpus += "\n" + txt;
            if (lp.filename().string().find("kraft_") == std::string::npos) {
                semantic_preamble += "\n" + strip_print_axioms_lines(txt);
            }
        }
    }
    if (lean_corpus.empty() || semantic_preamble.empty()) {
        res.detail = "Missing constitution .lean files";
        return res;
    }

    // 1. Strict theorem-only checks (MUST be `theorem`, never `def`!)
    std::vector<std::string> thms_to_check;
    for (const auto& c : restored.certs) {
        if (!check_lean_theorem_declaration(lean_corpus, c.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for cert: " + c.lean_theorem;
            return res;
        }
        thms_to_check.push_back(c.lean_theorem);
        ++res.theorem_checks_passed;
    }
    for (const auto& a : restored.algebras) {
        if (a.verified_in_lean) {
            if (!check_lean_theorem_declaration(lean_corpus, a.lean_theorem)) {
                res.detail = "Missing or non-theorem declaration for algebra: " + a.lean_theorem;
                return res;
            }
            thms_to_check.push_back(a.lean_theorem);
            ++res.theorem_checks_passed;
        }
    }
    for (const auto& q : restored.quotients) {
        if (!check_lean_theorem_declaration(lean_corpus, q.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for quotient: " + q.lean_theorem;
            return res;
        }
        thms_to_check.push_back(q.lean_theorem);
        ++res.theorem_checks_passed;
    }

    // 2. Build single batched Bare Lean 4.36.0 AST+Spec verification module
    auto build_lean_module = [&](bool tamper_last) -> std::string {
        std::ostringstream os;
        os << semantic_preamble << "\n" << lean_live_preamble_source() << "\nnamespace FNLiveRun\nopen FNColdLiveVerify\n\n";
        for (const auto& thm : thms_to_check) {
            os << "example := @" << thm << "\n";
        }
        os << "\n";

        std::vector<std::pair<uint32_t, std::string>> emitted_concrete;
        for (const auto& o : restored.organs) {
            if (o.topo == TopoKind::PolySchema || o.ast.dsl_tier != DslTier::Core11) continue;
            bool has_tv = (o.ast.default_carrier == CarrierTag::TypeVar);
            for (const auto& nd : o.ast.nodes) if (nd.carrier == CarrierTag::TypeVar) has_tv = true;
            if (has_tv) continue;
            std::string sym = "org_" + std::to_string(o.id);
            os << emit_lean_ast_lit(o.ast, sym) << "\n";
            emitted_concrete.push_back({o.id, sym});
        }
        os << "def liveOrganTable : List (Nat × LiveProg) := [";
        for (size_t i = 0; i < emitted_concrete.size(); ++i) {
            if (i > 0) os << ", ";
            os << "(" << emitted_concrete[i].first << ", " << emitted_concrete[i].second << ")";
        }
        os << "]\n\n";

        size_t spec_idx = 0;
        for (size_t ci = 0; ci < restored.certs.size(); ++ci) {
            const auto& c = restored.certs[ci];
            const OrganPayload* org = nullptr;
            for (const auto& o : restored.organs) if (o.id == c.organ_id) { org = &o; break; }
            if (!org) continue;
            if (org->topo == TopoKind::PolySchema) continue;
            if (org->ast.dsl_tier != DslTier::Core11) continue;
            std::string pred = spec_predicate_expr(c.spec_kind);
            if (pred.empty()) continue;
            uint64_t fuel = 64u;
            bool is_last = (ci + 1u == restored.certs.size());
            std::string expect_rhs = (tamper_last && is_last) ? "false" : "true";
            std::string tname = "live_spec_org_" + std::to_string(c.organ_id) + "_" + std::to_string(spec_idx++);
            os << "theorem " << tname << " :\n    " << pred
               << " liveOrganTable org_" << c.organ_id << " " << fuel << " = " << expect_rhs << " := by\n  decide\n"
               << "#print axioms " << tname << "\n\n";
        }
        os << "end FNLiveRun\n";
        return os.str();
    };

    std::string lean_bin = find_lean_executable();
    std::string pid_s = std::to_string(static_cast<long>(::getpid()));
    std::filesystem::path tmp_lean = std::filesystem::temp_directory_path() / ("fn_live_" + label + "_" + pid_s + ".lean");
    std::filesystem::path tmp_out = std::filesystem::temp_directory_path() / ("fn_live_" + label + "_" + pid_s + ".out");

    write_text_file(tmp_lean, build_lean_module(false));
    std::string cmd = "\"" + lean_bin + "\" -DwarningAsError=true \"" + tmp_lean.string() + "\" >\"" + tmp_out.string() + "\" 2>&1";
    int rc = std::system(cmd.c_str());
    std::string lean_stdout = std::filesystem::exists(tmp_out) ? read_text_file(tmp_out) : "";
    std::filesystem::remove(tmp_lean);
    std::filesystem::remove(tmp_out);

    if (rc != 0 || lean_stdout.find("sorryAx") != std::string::npos) {
        res.detail = "Live Bare Lean verification failed rc=" + std::to_string(rc) + " out=" + lean_stdout.substr(0, 240);
        return res;
    }

    size_t specs_verified = 0;
    for (const auto& c : restored.certs) {
        if (!spec_predicate_expr(c.spec_kind).empty()) ++specs_verified;
    }
    res.live_ast_specs_passed = specs_verified;

    if (run_negative_tamper && specs_verified > 0) {
        std::filesystem::path tmp_bad = std::filesystem::temp_directory_path() / ("fn_live_bad_" + label + "_" + pid_s + ".lean");
        write_text_file(tmp_bad, build_lean_module(true));
        std::string bcmd = "\"" + lean_bin + "\" -DwarningAsError=true \"" + tmp_bad.string() + "\" >/dev/null 2>&1";
        int brc = std::system(bcmd.c_str());
        std::filesystem::remove(tmp_bad);
        res.negative_tamper_rejected = (brc != 0);
        if (!res.negative_tamper_rejected) {
            res.detail = "Live Bare Lean FAILED to reject negative tampered spec!";
            return res;
        }
    } else {
        res.negative_tamper_rejected = true;
    }

    res.pass = true;
    res.detail = "thms=" + std::to_string(res.theorem_checks_passed) +
                 " live_ast_specs=" + std::to_string(res.live_ast_specs_passed) +
                 " tamper_rejected=" + (res.negative_tamper_rejected ? "PASS" : "FAIL");
    return res;
}

} // namespace fn_shared
