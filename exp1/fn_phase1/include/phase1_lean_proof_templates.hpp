#pragma once

#include "phase1_proof_authority.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

inline std::string emit_lean_node_facts(const AstProgram& p, const std::string& def_name, const std::string& pfx) {
    std::ostringstream os;
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& nd = p.nodes[i];
        os << "theorem " << pfx << "_n" << i << " : getNode? " << def_name << ".nodes " << i
           << " = some { op := " << lean_ast_op_ctor(nd.op)
           << ", aux := " << static_cast<unsigned>(nd.aux)
           << ", organId := " << nd.organ_id
           << ", litVal := " << nd.lit_val
           << ", c0 := " << nd.ch[0]
           << ", c1 := " << nd.ch[1]
           << ", c2 := " << nd.ch[2]
           << ", c3 := " << nd.ch[3] << " } := rfl\n";
    }
    return os.str();
}

namespace lean_tpl_detail {

inline bool mul_i128_overflows(__int128 a, __int128 b, __int128& out) {
    if (a == 0 || b == 0) {
        out = 0;
        return false;
    }
    __int128 res = a * b;
    if (res / a != b) return true;
    out = res;
    return false;
}

inline std::string i128_to_str(__int128 v) {
    if (v == 0) return "0";
    bool neg = (v < 0);
    unsigned __int128 u = neg ? static_cast<unsigned __int128>(-v) : static_cast<unsigned __int128>(v);
    std::string s;
    while (u > 0) {
        s.push_back(static_cast<char>('0' + (u % 10)));
        u /= 10;
    }
    if (neg) s.push_back('-');
    std::reverse(s.begin(), s.end());
    return s;
}

struct StraightLineEvalInfo {
    bool        ok{false};
    std::string lean_expr;
    std::string fact_name;
    std::string lo_fact;
    std::string hi_fact;
    uint64_t    ticks_out{0};
    __int128    lo{0};
    __int128    hi{0};
    bool        exact_const{false};
};

// Recursively emits Lean `have` evaluation steps for any straight-line Var(0)/Lit/Alu2 tree
// with exact tick tracking, explicit interval bound facts, and non-overflow / non-min-neg1 obligations.
inline StraightLineEvalInfo emit_straight_line_eval(
    std::ostringstream& os,
    const AstProgram& p,
    int32_t node_idx,
    const std::string& odef,
    const std::string& pfx,
    uint64_t tick_bound,
    uint64_t ticks_in,
    uint32_t depth,
    uint64_t dom_hi,
    uint32_t& step_counter) {
    StraightLineEvalInfo info;
    if (node_idx < 0 || static_cast<size_t>(node_idx) >= p.nodes.size() || depth == 0) {
        return info;
    }
    const auto& nd = p.nodes[static_cast<size_t>(node_idx)];
    const std::string fn = pfx + "_hs" + std::to_string(step_counter++);

    if (nd.op == AstOp::Lit) {
        info.ok = true;
        info.fact_name = fn;
        info.ticks_out = ticks_in + 1;
        info.lo = nd.lit_val;
        info.hi = nd.lit_val;
        info.exact_const = true;
        info.lean_expr = "(" + std::to_string(nd.lit_val) + " : Int)";
        const std::string b_lo = fn + "_lo";
        const std::string b_hi = fn + "_hi";
        info.lo_fact = b_lo;
        info.hi_fact = b_hi;
        os << "  have " << b_lo << " : " << info.lean_expr << " ≤ " << info.lean_expr << " := Int.le_refl " << info.lean_expr << "\n"
           << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << info.lean_expr << " := Int.le_refl " << info.lean_expr << "\n"
           << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
           << node_idx << " env " << ticks_in << " " << depth
           << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
           << "    " << pfx << "_step_lit " << node_idx << " " << info.lean_expr << " env "
           << ticks_in << " " << (depth - 1) << " (by decide) " << pfx << "_n" << node_idx << "\n";
        return info;
    }

    if (nd.op == AstOp::Var && nd.aux == 0) {
        info.ok = true;
        info.fact_name = fn;
        info.ticks_out = ticks_in + 1;
        info.lo = 0;
        info.hi = static_cast<__int128>(dom_hi);
        info.lean_expr = "(k : Int)";
        const std::string b_lo = fn + "_lo";
        const std::string b_hi = fn + "_hi";
        info.lo_fact = b_lo;
        info.hi_fact = b_hi;
        os << "  have " << b_lo << " : 0 ≤ (k : Int) := Int.natCast_nonneg k\n"
           << "  have " << b_hi << " : (k : Int) ≤ " << i128_to_str(info.hi) << " := by omega\n"
           << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
           << node_idx << " env " << ticks_in << " " << depth
           << " = .ok (Value.scalar (k : Int), " << info.ticks_out << ") :=\n"
           << "    " << pfx << "_step_var " << node_idx << " 0 env " << ticks_in << " " << (depth - 1)
           << " (Value.scalar (k : Int)) (by decide) (by decide) hs0 " << pfx << "_n" << node_idx << "\n";
        return info;
    }

    if (nd.op == AstOp::Alu2) {
        auto lhs = emit_straight_line_eval(
            os, p, nd.ch[0], odef, pfx, tick_bound, ticks_in + 1, depth - 1, dom_hi, step_counter);
        if (!lhs.ok) return info;
        auto rhs = emit_straight_line_eval(
            os, p, nd.ch[1], odef, pfx, tick_bound, lhs.ticks_out, depth - 1, dom_hi, step_counter);
        if (!rhs.ok) return info;

        const AluOp aop = static_cast<AluOp>(nd.aux);
        info.ticks_out = rhs.ticks_out;
        info.fact_name = fn;
        const std::string b_fn = fn + "_in128";
        const std::string b_lo = fn + "_lo";
        const std::string b_hi = fn + "_hi";

        if (aop == AluOp::Add) {
            info.lo = lhs.lo + rhs.lo;
            info.hi = lhs.hi + rhs.hi;
            info.lean_expr = "(" + lhs.lean_expr + " + " + rhs.lean_expr + ")";
            info.lo_fact = b_lo;
            info.hi_fact = b_hi;
            os << "  have " << b_lo << " : " << i128_to_str(info.lo) << " ≤ " << info.lean_expr << " := by\n"
               << "    have had := Int.add_le_add " << lhs.lo_fact << " " << rhs.lo_fact << "\n"
               << "    exact Int.le_trans (by decide : (" << i128_to_str(info.lo) << " : Int) ≤ (" << i128_to_str(lhs.lo) << " : Int) + (" << i128_to_str(rhs.lo) << " : Int)) had\n"
               << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
               << "    have had := Int.add_le_add " << lhs.hi_fact << " " << rhs.hi_fact << "\n"
               << "    exact Int.le_trans had (by decide : (" << i128_to_str(lhs.hi) << " : Int) + (" << i128_to_str(rhs.hi) << " : Int) ≤ (" << i128_to_str(info.hi) << " : Int))\n"
               << "  have " << b_fn << " : inI128 " << info.lean_expr << " = true := "
               << pfx << "_inI128_bounds " << i128_to_str(info.lo) << " " << i128_to_str(info.hi) << " " << b_lo << " " << b_hi << " rfl rfl\n"
               << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
               << node_idx << " env " << ticks_in << " " << depth
               << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
               << "    " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 0 .add env "
               << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
               << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
               << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_add_ok _ _ " << b_fn << ")\n";
            info.ok = true;
        } else if (aop == AluOp::Sub) {
            info.lo = lhs.lo - rhs.hi;
            info.hi = lhs.hi - rhs.lo;
            info.lean_expr = "(" + lhs.lean_expr + " - " + rhs.lean_expr + ")";
            info.lo_fact = b_lo;
            info.hi_fact = b_hi;
            os << "  have " << b_lo << " : " << i128_to_str(info.lo) << " ≤ " << info.lean_expr << " := by\n"
               << "    have hsb := Int.sub_le_sub " << lhs.lo_fact << " " << rhs.hi_fact << "\n"
               << "    exact Int.le_trans (by decide : (" << i128_to_str(info.lo) << " : Int) ≤ (" << i128_to_str(lhs.lo) << " : Int) - (" << i128_to_str(rhs.hi) << " : Int)) hsb\n"
               << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
               << "    have hsb := Int.sub_le_sub " << lhs.hi_fact << " " << rhs.lo_fact << "\n"
               << "    exact Int.le_trans hsb (by decide : (" << i128_to_str(lhs.hi) << " : Int) - (" << i128_to_str(rhs.lo) << " : Int) ≤ (" << i128_to_str(info.hi) << " : Int))\n"
               << "  have " << b_fn << " : inI128 " << info.lean_expr << " = true := "
               << pfx << "_inI128_bounds " << i128_to_str(info.lo) << " " << i128_to_str(info.hi) << " " << b_lo << " " << b_hi << " rfl rfl\n"
               << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
               << node_idx << " env " << ticks_in << " " << depth
               << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
               << "    " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 1 .sub env "
               << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
               << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
               << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_sub_ok _ _ " << b_fn << ")\n";
            info.ok = true;
        } else if (aop == AluOp::Mul) {
            if (lhs.lo < 0 || rhs.lo < 0) return info;
            __int128 prod_hi = 0;
            if (mul_i128_overflows(lhs.hi, rhs.hi, prod_hi)) return info;
            info.lo = lhs.lo * rhs.lo;
            info.hi = prod_hi;
            info.lean_expr = "(" + lhs.lean_expr + " * " + rhs.lean_expr + ")";
            info.lo_fact = b_lo;
            info.hi_fact = b_hi;
            os << "  have " << b_lo << " : " << i128_to_str(info.lo) << " ≤ " << info.lean_expr << " := by\n"
               << "    have hmp := Int.mul_le_mul " << lhs.lo_fact << " " << rhs.lo_fact
               << " (by decide : (0 : Int) ≤ " << i128_to_str(rhs.lo)
               << ") (by have _ := " << lhs.lo_fact << "; omega)\n"
               << "    exact Int.le_trans (by decide : (" << i128_to_str(info.lo) << " : Int) ≤ " << i128_to_str(lhs.lo) << " * " << i128_to_str(rhs.lo) << ") hmp\n"
               << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
               << "    have hmp := Int.mul_le_mul " << lhs.hi_fact << " " << rhs.hi_fact
               << " (by have _ := " << rhs.lo_fact << "; omega) (by decide : (0 : Int) ≤ " << i128_to_str(lhs.hi) << ")\n"
               << "    exact Int.le_trans hmp (by decide : (" << i128_to_str(lhs.hi) << " : Int) * " << i128_to_str(rhs.hi) << " ≤ " << i128_to_str(info.hi) << ")\n"
               << "  have " << b_fn << " : inI128 " << info.lean_expr << " = true := "
               << pfx << "_inI128_bounds " << i128_to_str(info.lo) << " " << i128_to_str(info.hi) << " " << b_lo << " " << b_hi << " rfl rfl\n"
               << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
               << node_idx << " env " << ticks_in << " " << depth
               << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
               << "    " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 2 .mul env "
               << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
               << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
               << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_mul_ok _ _ " << b_fn << ")\n";
            info.ok = true;
        } else if (aop == AluOp::Div && rhs.exact_const && rhs.hi > 0 && lhs.lo >= 0) {
            const __int128 cdiv = rhs.hi;
            const std::string cdiv_s = i128_to_str(cdiv);
            info.lo = 0;
            info.hi = lhs.hi / cdiv;
            const std::string hneq = fn + "_neq";
            os << "  have " << hneq << " : ¬ (" << lhs.lean_expr << " = i128Min ∧ (" << cdiv_s << " : Int) = -1) := by\n"
               << "    intro hc; exact absurd hc.2 (by decide)\n";
            if (lhs.lean_expr == "(k : Int)") {
                info.lean_expr = "((k / " + cdiv_s + " : Nat) : Int)";
                info.lo_fact = b_lo;
                info.hi_fact = b_hi;
                os << "  have " << b_lo << " : 0 ≤ " << info.lean_expr << " := Int.natCast_nonneg _\n"
                   << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by omega\n"
                   << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << node_idx << " env " << ticks_in << " " << depth
                   << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") := by\n"
                   << "    have hdv : ((k / " << cdiv_s << " : Nat) : Int) = ediv (k : Int) (" << cdiv_s << " : Int) := (" << pfx << "_nat_ediv_emod k " << cdiv_s << " (by decide)).1.symm\n"
                   << "    rw [hdv]\n"
                   << "    exact " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 3 .div env "
                   << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
                   << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
                   << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_div_ok _ _ " << hneq << ")\n";
            } else {
                info.lean_expr = "(ediv " + lhs.lean_expr + " " + cdiv_s + ")";
                info.lo_fact = b_lo;
                info.hi_fact = b_hi;
                os << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << node_idx << " env " << ticks_in << " " << depth
                   << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
                   << "    " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 3 .div env "
                   << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
                   << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
                   << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_div_ok _ _ " << hneq << ")\n"
                   << "  have " << b_lo << " : 0 ≤ " << info.lean_expr << " := by\n"
                   << "    have hid := ediv_emod_identity " << lhs.lean_expr << " " << cdiv_s << " (by decide)\n"
                   << "    have hrg := emod_in_half_open_range " << lhs.lean_expr << " " << cdiv_s << " (by decide)\n"
                   << "    have hna : Int.ofNat (" << cdiv_s << " : Int).natAbs = " << cdiv_s << " := by decide\n"
                   << "    have _ := " << lhs.lo_fact << "; omega\n"
                   << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
                   << "    have hid := ediv_emod_identity " << lhs.lean_expr << " " << cdiv_s << " (by decide)\n"
                   << "    have hrg := emod_in_half_open_range " << lhs.lean_expr << " " << cdiv_s << " (by decide)\n"
                   << "    have hna : Int.ofNat (" << cdiv_s << " : Int).natAbs = " << cdiv_s << " := by decide\n"
                   << "    have _ := " << lhs.hi_fact << "; omega\n";
            }
            info.ok = true;
        } else if (aop == AluOp::Mod && rhs.exact_const && rhs.hi > 0 && lhs.lo >= 0) {
            const __int128 cmod = rhs.hi;
            const std::string cmod_s = i128_to_str(cmod);
            info.lo = 0;
            info.hi = cmod - 1;
            const std::string hneq = fn + "_neq";
            os << "  have " << hneq << " : ¬ (" << lhs.lean_expr << " = i128Min ∧ (" << cmod_s << " : Int) = -1) := by\n"
               << "    intro hc; exact absurd hc.2 (by decide)\n";
            if (lhs.lean_expr == "(k : Int)") {
                info.lean_expr = "((k % " + cmod_s + " : Nat) : Int)";
                info.lo_fact = b_lo;
                info.hi_fact = b_hi;
                os << "  have " << b_lo << " : 0 ≤ " << info.lean_expr << " := Int.natCast_nonneg _\n"
                   << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
                   << "    have _ : k % " << cmod_s << " < " << cmod_s << " := Nat.mod_lt k (by decide); omega\n"
                   << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << node_idx << " env " << ticks_in << " " << depth
                   << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") := by\n"
                   << "    have hmdv : ((k % " << cmod_s << " : Nat) : Int) = emod (k : Int) (" << cmod_s << " : Int) := (" << pfx << "_nat_ediv_emod k " << cmod_s << " (by decide)).2.symm\n"
                   << "    rw [hmdv]\n"
                   << "    exact " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 4 .mod env "
                   << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
                   << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
                   << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_mod_ok _ _ " << hneq << ")\n";
            } else {
                info.lean_expr = "(emod " + lhs.lean_expr + " " + cmod_s + ")";
                info.lo_fact = b_lo;
                info.hi_fact = b_hi;
                os << "  have " << b_lo << " : 0 ≤ " << info.lean_expr << " := by\n"
                   << "    have hrg := emod_in_half_open_range " << lhs.lean_expr << " " << cmod_s << " (by decide)\n"
                   << "    exact hrg.1\n"
                   << "  have " << b_hi << " : " << info.lean_expr << " ≤ " << i128_to_str(info.hi) << " := by\n"
                   << "    have hrg := emod_in_half_open_range " << lhs.lean_expr << " " << cmod_s << " (by decide)\n"
                   << "    have hna : Int.ofNat (" << cmod_s << " : Int).natAbs = " << cmod_s << " := by decide\n"
                   << "    omega\n"
                   << "  have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << node_idx << " env " << ticks_in << " " << depth
                   << " = .ok (Value.scalar " << info.lean_expr << ", " << info.ticks_out << ") :=\n"
                   << "    " << pfx << "_step_alu2 " << node_idx << " " << nd.ch[0] << " " << nd.ch[1] << " 4 .mod env "
                   << ticks_in << " " << lhs.ticks_out << " " << rhs.ticks_out << " " << (depth - 1)
                   << " _ _ _ (by decide) " << pfx << "_n" << node_idx << " rfl "
                   << lhs.fact_name << " " << rhs.fact_name << " (" << pfx << "_mod_ok _ _ " << hneq << ")\n";
            }
            info.ok = true;
        }
        return info;
    }

    return info;
}

inline void emit_disjunctive_cases_decide(
    std::ostringstream& os,
    uint64_t lo,
    uint64_t hi,
    const std::string& indent,
    int split_depth = 0) {
    if (hi - lo > 16ULL) {
        uint64_t mid = lo + (hi - lo) / 2ULL;
        const std::string hnm = "hsp" + std::to_string(split_depth);
        os << indent << "by_cases " << hnm << " : k ≤ " << mid << "\n";
        os << indent << "·\n";
        emit_disjunctive_cases_decide(os, lo, mid, indent + "  ", split_depth + 1);
        os << indent << "·\n";
        emit_disjunctive_cases_decide(os, mid + 1ULL, hi, indent + "  ", split_depth + 1);
        return;
    }
    os << indent << "have hc : ";
    for (uint64_t v = lo; v <= hi; ++v) {
        if (v > lo) os << " ∨ ";
        os << "k = " << v;
    }
    os << " := by omega\n" << indent << "rcases hc with ";
    for (uint64_t v = lo; v <= hi; ++v) {
        if (v > lo) os << " | ";
        os << "rfl";
    }
    os << " <;> decide\n";
}

} // namespace lean_tpl_detail

// Emits clean Bare Lean 4.36.0 proof scripts covering ALL 26 registered Phase I contracts:
//   - Family 1: Finite bounded domains (`<= 128`, with bisection + kernel `decide`)
//   - Family 2: Piecewise threshold clamps (`W01`, `U01`, `U02`)
//   - Family 3: Universal mod-11 lookup helper (`W02`)
//   - Family 4: Closed-form arithmetic DAGs (`CF01_OPT`, `CF02_OPT`, `CF03_OPT`, `S04D_EMP/OPT`, `CF05_OPT`, `U03`, `U04`)
//   - Family 5: Inductive scalar & Tuple(2) `ForRange` loops (`CF01_EMP`, `CF02_EMP`, `CF03_EMP`, `CF05_EMP`, `CF06_EMP`, `T01`, `T03`)
//   - Family 6: Period quotient + CallOrgan bounded loop (`S04C_OPT`)
//   - Family 7: 2D quotient-space binary exponentiation `WhileLoop` (`CF06_OPT`)
// Zero sorry, zero admit, zero axiom, zero native_decide, zero kernel deep recursion.
inline std::string synthesize_bare_lean_proof_for_task(
    const RefereeTaskSpec& spec,
    const OrganPayload& org,
    const std::vector<OrganPayload>& callable_organs,
    uint64_t proved_domain_hi,
    uint64_t tick_bound,
    std::string& thm_name_out) {
    (void)callable_organs;
    const std::string odef = "decodedOrgan_" + std::to_string(org.id);
    const std::string pfx = "o" + std::to_string(org.id);
    thm_name_out = "organ" + std::to_string(org.id) + "_" + spec.task_spec_id + "_proof";
    const std::string dom_guard = (proved_domain_hi > 100000ULL)
                                      ? ("(k : Int) ≤ " + std::to_string(proved_domain_hi))
                                      : ("k ≤ " + std::to_string(proved_domain_hi));

    std::ostringstream os;
    os << emit_lean_node_facts(org.ast, odef, pfx) << "\n"
       << "private theorem " << pfx << "_inI128_bounds (A B : Int) {x : Int} (hlo : A ≤ x) (hhi : x ≤ B)\n"
       << "    (hA : decide (i128Min ≤ A) = true) (hB : decide (B ≤ i128Max) = true) : inI128 x = true := by\n"
       << "  unfold inI128\n"
       << "  exact decide_eq_true ⟨Int.le_trans (of_decide_eq_true hA) hlo, Int.le_trans hhi (of_decide_eq_true hB)⟩\n\n"
       << "private theorem " << pfx << "_inSafeI64_bounds (A B : Int) {x : Int} (hlo : A ≤ x) (hhi : x ≤ B)\n"
       << "    (hA : decide (safeI64Min ≤ A) = true) (hB : decide (B ≤ safeI64Max) = true) : inSafeI64 x = true := by\n"
       << "  unfold inSafeI64\n"
       << "  exact decide_eq_true ⟨Int.le_trans (of_decide_eq_true hA) hlo, Int.le_trans hhi (of_decide_eq_true hB)⟩\n\n"
       << "private theorem " << pfx << "_scalar_lane0 (x : Int) : (Value.scalar x).lane0 = x := rfl\n"
       << "private theorem " << pfx << "_one_ne_zero : ((1 : Int) ≠ 0) = True := eq_true (by decide)\n"
       << "private theorem " << pfx << "_zero_ne_zero : ((0 : Int) ≠ 0) = False := eq_false (by decide)\n\n"
       << "private theorem " << pfx << "_nat_ediv_emod (k P : Nat) (hP : 0 < P) :\n"
       << "    ediv (k : Int) (P : Int) = ((k / P : Nat) : Int) ∧ emod (k : Int) (P : Int) = ((k % P : Nat) : Int) := by\n"
       << "  have hnat : (k / P) * P + k % P = k := by rw [Nat.mul_comm]; exact Nat.div_add_mod k P\n"
       << "  have hdm : (k : Int) = ((k / P : Nat) : Int) * (P : Int) + ((k % P : Nat) : Int) := by\n"
       << "    have hc := congrArg (fun n : Nat => (n : Int)) hnat\n"
       << "    simp only [Int.natCast_add, Int.natCast_mul] at hc\n"
       << "    exact hc.symm\n"
       << "  have hlt : k % P < P := Nat.mod_lt k hP\n"
       << "  have hm : emod (k : Int) (P : Int) = ((k % P : Nat) : Int) :=\n"
       << "    emod_unique_rem (k : Int) ((k % P : Nat) : Int) ((k / P : Nat) : Int) (P : Int)\n"
       << "      (by omega) (by omega) (by omega) hdm\n"
       << "  refine ⟨?_, hm⟩\n"
       << "  have hid := ediv_emod_identity (k : Int) (P : Int) (by omega)\n"
       << "  rw [hm] at hid\n"
       << "  have hmul : (P : Int) * (ediv (k : Int) (P : Int) - ((k / P : Nat) : Int)) = 0 := by\n"
       << "    rw [Int.mul_sub, Int.mul_comm (P : Int) ((k / P : Nat) : Int)]; omega\n"
       << "  rcases Int.mul_eq_zero.mp hmul with hp0 | hd0 <;> omega\n\n"
       << "private theorem " << pfx << "_step_lit (idx v : Int) (env : Slots16) (tk d : Nat)\n"
       << "    (hb : ¬ (" << tick_bound << " ≤ tk))\n"
       << "    (hn : getNode? " << odef << ".nodes idx = some { op := .lit, aux := 0, organId := -1, litVal := v, c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) :\n"
       << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env tk (d + 1) = .ok (Value.scalar v, tk + 1) := by\n"
       << "  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, hn]\n\n"
       << "private theorem " << pfx << "_step_var (idx : Int) (slot : Nat) (env : Slots16) (tk d : Nat) (v : Value)\n"
       << "    (hb : ¬ (" << tick_bound << " ≤ tk)) (hs : slot < 16) (hget : getSlot env slot = v)\n"
       << "    (hn : getNode? " << odef << ".nodes idx = some { op := .var, aux := slot, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) :\n"
       << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env tk (d + 1) = .ok (v, tk + 1) := by\n"
       << "  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, hn, hs, hget]\n\n"
       << "private theorem " << pfx << "_step_proj (idx c0 : Int) (comp : Nat) (env : Slots16) (tk t1 d : Nat) (tv : Value)\n"
       << "    (hb : ¬ (" << tick_bound << " ≤ tk)) (hc : comp ≤ 3)\n"
       << "    (hn : getNode? " << odef << ".nodes idx = some { op := .proj, aux := comp, organId := -1, litVal := 0, c0 := c0, c1 := -1, c2 := -1, c3 := -1 })\n"
       << "    (h0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " c0 env (tk + 1) d = .ok (tv, t1)) :\n"
       << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env tk (d + 1) = .ok (Value.scalar (tv.proj comp), t1) := by\n"
       << "  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, hn, hc, Bind.bind, Except.bind, h0]\n\n"
       << "private theorem " << pfx << "_step_let (idx c0 c1 : Int) (slot : Nat) (env : Slots16) (tk t1 t2 d : Nat) (vv vr : Value)\n"
       << "    (hb : ¬ (" << tick_bound << " ≤ tk)) (hsl : ¬ (16 ≤ slot))\n"
       << "    (hn : getNode? " << odef << ".nodes idx = some { op := .letBind, aux := slot, organId := -1, litVal := 0, c0 := c0, c1 := c1, c2 := -1, c3 := -1 })\n"
       << "    (h0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " c0 env (tk + 1) d = .ok (vv, t1))\n"
       << "    (h1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " c1 (setSlot env slot vv) t1 d = .ok (vr, t2)) :\n"
       << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env tk (d + 1) = .ok (vr, t2) := by\n"
       << "  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, hn, hsl, Bind.bind, Except.bind, h0, h1]\n\n"
       << "private theorem " << pfx << "_step_alu2 (idx c0 c1 : Int) (aux : Nat) (aop : AluOp) (env : Slots16) (tk t1 t2 d : Nat) (va vb r : Int)\n"
       << "    (hb : ¬ (" << tick_bound << " ≤ tk))\n"
       << "    (hn : getNode? " << odef << ".nodes idx = some { op := .alu2, aux := aux, organId := -1, litVal := 0, c0 := c0, c1 := c1, c2 := -1, c3 := -1 })\n"
       << "    (haop : aluOfNat aux = some aop)\n"
       << "    (h0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " c0 env (tk + 1) d = .ok (Value.scalar va, t1))\n"
       << "    (h1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " c1 env t1 d = .ok (Value.scalar vb, t2))\n"
       << "    (halu : evalAlu2 aop va vb = .ok r) :\n"
       << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env tk (d + 1) = .ok (Value.scalar r, t2) := by\n"
       << "  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, hn, haop, Bind.bind, Except.bind, h0, h1]\n"
       << "  have hl0 : (Value.scalar va).lane0 = va := rfl\n"
       << "  have hl1 : (Value.scalar vb).lane0 = vb := rfl\n"
       << "  rw [hl0, hl1, halu]\n\n"
       << "private theorem " << pfx << "_add_ok (a b : Int) (h : inI128 (a + b) = true) : evalAlu2 .add a b = .ok (a + b) := by\n"
       << "  unfold evalAlu2 checkedAdd; dsimp only; rw [h]; rfl\n"
       << "private theorem " << pfx << "_sub_ok (a b : Int) (h : inI128 (a - b) = true) : evalAlu2 .sub a b = .ok (a - b) := by\n"
       << "  unfold evalAlu2 checkedSub; dsimp only; rw [h]; rfl\n"
       << "private theorem " << pfx << "_mul_ok (a b : Int) (h : inI128 (a * b) = true) : evalAlu2 .mul a b = .ok (a * b) := by\n"
       << "  unfold evalAlu2 checkedMul; dsimp only; rw [h]; rfl\n"
       << "private theorem " << pfx << "_div_ok (a b : Int) (hneq : ¬ (a = i128Min ∧ b = -1)) : evalAlu2 .div a b = .ok (ediv a b) := by\n"
       << "  unfold evalAlu2 checkedEdiv; simp only [hneq, ↓reduceIte]\n"
       << "private theorem " << pfx << "_mod_ok (a b : Int) (hneq : ¬ (a = i128Min ∧ b = -1)) : evalAlu2 .mod a b = .ok (emod a b) := by\n"
       << "  unfold evalAlu2 checkedEmod; simp only [hneq, ↓reduceIte]\n"
       << "private theorem " << pfx << "_xor_ok (a b : Int) : evalAlu2 .bitXor a b = .ok (bitXor128 a b) := rfl\n"
       << "private theorem " << pfx << "_lt_ok (a b : Int) : evalAlu2 .lt a b = .ok (if a < b then 1 else 0) := rfl\n\n";

    // Family 5 fast-path for T01 and T03 (`ForRange` induction)
    if ((spec.task_spec_id == "P1_T01_NONLINEAR" || spec.task_spec_id == "P1_T03_NONSEP") &&
        org.ast.root >= 0 && org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::ForRange) {
        const auto& fr = org.ast.nodes[static_cast<size_t>(org.ast.root)];
        const bool is_t01 = (spec.task_spec_id == "P1_T01_NONLINEAR");
        const std::string init_expr = is_t01 ? "1" : "0";
        const uint64_t step_ticks = is_t01 ? 10ULL : 8ULL;
        const uint64_t init_ticks = 4ULL;
        if (is_t01) {
            os << "private theorem " << pfx << "_t01_range (n : Nat) :\n"
               << "    0 ≤ specT01NonlinearMod997 n ∧ specT01NonlinearMod997 n < 997 := by\n"
               << "  induction n with\n"
               << "  | zero => decide\n"
               << "  | succ m _ =>\n"
               << "    simp only [specT01NonlinearMod997]\n"
               << "    have hrg := emod_in_half_open_range (specT01NonlinearMod997 m * specT01NonlinearMod997 m + ((m : Int) + 1) + 1) 997 (by decide)\n"
               << "    have hna : Int.ofNat (997 : Int).natAbs = 997 := by decide\n"
               << "    omega\n\n";
        } else {
            os << "private theorem " << pfx << "_t03_range (n : Nat) (hn : n ≤ " << proved_domain_hi << ") :\n"
               << "    0 ≤ specT03NonsepXorSum n ∧ specT03NonsepXorSum n ≤ 17 * (n : Int) := by\n"
               << "  induction n with\n"
               << "  | zero => decide\n"
               << "  | succ m ih =>\n"
               << "    have ihm := ih (by omega)\n"
               << "    simp only [specT03NonsepXorSum]\n"
               << "    have hrg := emod_in_half_open_range (bitXor128 ((m : Int) + 1) 5) 17 (by decide)\n"
               << "    have hna : Int.ofNat (17 : Int).natAbs = 17 := by decide\n"
               << "    omega\n\n";
        }
        os << "private def " << pfx << "Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=\n"
           << "  evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e tk 23\n\n"
           << "private theorem " << pfx << "Step_eq (x n : Int) (done : Nat) (hdom : done < " << proved_domain_hi << ") :\n"
           << "    " << pfx << "Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar ("
           << spec.spec_fn_name << " done))) ((" << init_ticks << " + " << step_ticks << " * done) + 1) =\n"
           << "      .ok (Value.scalar (" << spec.spec_fn_name << " (done + 1)), " << init_ticks << " + " << step_ticks << " * (done + 1)) := by\n"
           << "  let e := setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar (" << spec.spec_fn_name << " done))\n"
           << "  have hs2 : getSlot e 2 = Value.scalar ((done : Int) + 1) := rfl\n"
           << "  have hs3 : getSlot e 3 = Value.scalar (" << spec.spec_fn_name << " done) := rfl\n"
           << "  have hv2 : 2 < 16 := by decide\n"
           << "  have hv3 : 3 < 16 := by decide\n";
        if (is_t01) {
            int32_t c_mod = fr.ch[3];
            int32_t c_tot = org.ast.nodes[static_cast<size_t>(c_mod)].ch[0];
            int32_t c_m997 = org.ast.nodes[static_cast<size_t>(c_mod)].ch[1];
            int32_t c_ss = org.ast.nodes[static_cast<size_t>(c_tot)].ch[0];
            int32_t c_ip1 = org.ast.nodes[static_cast<size_t>(c_tot)].ch[1];
            int32_t c_vs0 = org.ast.nodes[static_cast<size_t>(c_ss)].ch[0];
            int32_t c_vs1 = org.ast.nodes[static_cast<size_t>(c_ss)].ch[1];
            int32_t c_vi = org.ast.nodes[static_cast<size_t>(c_ip1)].ch[0];
            int32_t c_l1 = org.ast.nodes[static_cast<size_t>(c_ip1)].ch[1];
            os << "  have hrg := " << pfx << "_t01_range done\n"
               << "  have hsq_hi : specT01NonlinearMod997 done * specT01NonlinearMod997 done ≤ 996 * 996 :=\n"
               << "    Int.mul_le_mul (by omega : specT01NonlinearMod997 done ≤ 996) (by omega : specT01NonlinearMod997 done ≤ 996) hrg.1 (by decide : (0 : Int) ≤ 996)\n"
               << "  have hsq_nn : 0 ≤ specT01NonlinearMod997 done * specT01NonlinearMod997 done := Int.mul_nonneg hrg.1 hrg.1\n"
               << "  have hm128 : inI128 (specT01NonlinearMod997 done * specT01NonlinearMod997 done) = true := " << pfx << "_inI128_bounds 0 (996 * 996) hsq_nn hsq_hi rfl rfl\n"
               << "  have ha128 : inI128 ((done : Int) + 1 + 1) = true := " << pfx << "_inI128_bounds 0 1000 (by omega) (by omega) rfl rfl\n"
               << "  have ht128 : inI128 (specT01NonlinearMod997 done * specT01NonlinearMod997 done + ((done : Int) + 1 + 1)) = true :=\n"
               << "    " << pfx << "_inI128_bounds 0 (996 * 996 + 1000) (by omega) (by omega) rfl rfl\n"
               << "  have hvs0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs0 << " e (4 + 10 * done + 4) 20 = .ok (Value.scalar (specT01NonlinearMod997 done), 4 + 10 * done + 5) :=\n"
               << "    " << pfx << "_step_var " << c_vs0 << " 3 e (4 + 10 * done + 4) 19 (Value.scalar (specT01NonlinearMod997 done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs0 << "\n"
               << "  have hvs1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs1 << " e (4 + 10 * done + 5) 20 = .ok (Value.scalar (specT01NonlinearMod997 done), 4 + 10 * done + 6) :=\n"
               << "    " << pfx << "_step_var " << c_vs1 << " 3 e (4 + 10 * done + 5) 19 (Value.scalar (specT01NonlinearMod997 done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs1 << "\n"
               << "  have hss : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ss << " e (4 + 10 * done + 3) 21 =\n"
               << "      .ok (Value.scalar (specT01NonlinearMod997 done * specT01NonlinearMod997 done), 4 + 10 * done + 6) :=\n"
               << "    " << pfx << "_step_alu2 " << c_ss << " " << c_vs0 << " " << c_vs1 << " 2 .mul e (4 + 10 * done + 3) (4 + 10 * done + 5) (4 + 10 * done + 6) 20 _ _ _ (by omega) "
               << pfx << "_n" << c_ss << " rfl hvs0 hvs1 (" << pfx << "_mul_ok _ _ hm128)\n"
               << "  have hvi : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi << " e (4 + 10 * done + 7) 20 = .ok (Value.scalar ((done : Int) + 1), 4 + 10 * done + 8) :=\n"
               << "    " << pfx << "_step_var " << c_vi << " 2 e (4 + 10 * done + 7) 19 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
               << "  have hl1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l1 << " e (4 + 10 * done + 8) 20 = .ok (Value.scalar 1, 4 + 10 * done + 9) :=\n"
               << "    " << pfx << "_step_lit " << c_l1 << " 1 e (4 + 10 * done + 8) 19 (by omega) " << pfx << "_n" << c_l1 << "\n"
               << "  have hip1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ip1 << " e (4 + 10 * done + 6) 21 =\n"
               << "      .ok (Value.scalar ((done : Int) + 1 + 1), 4 + 10 * done + 9) :=\n"
               << "    " << pfx << "_step_alu2 " << c_ip1 << " " << c_vi << " " << c_l1 << " 0 .add e (4 + 10 * done + 6) (4 + 10 * done + 8) (4 + 10 * done + 9) 20 _ _ _ (by omega) "
               << pfx << "_n" << c_ip1 << " rfl hvi hl1 (" << pfx << "_add_ok _ _ ha128)\n"
               << "  have htot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_tot << " e (4 + 10 * done + 2) 22 =\n"
               << "      .ok (Value.scalar (specT01NonlinearMod997 done * specT01NonlinearMod997 done + ((done : Int) + 1 + 1)), 4 + 10 * done + 9) :=\n"
               << "    " << pfx << "_step_alu2 " << c_tot << " " << c_ss << " " << c_ip1 << " 0 .add e (4 + 10 * done + 2) (4 + 10 * done + 6) (4 + 10 * done + 9) 21 _ _ _ (by omega) "
               << pfx << "_n" << c_tot << " rfl hss hip1 (" << pfx << "_add_ok _ _ ht128)\n"
               << "  have hm9 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_m997 << " e (4 + 10 * done + 9) 22 =\n"
               << "      .ok (Value.scalar 997, 4 + 10 * (done + 1)) :=\n"
               << "    " << pfx << "_step_lit " << c_m997 << " 997 e (4 + 10 * done + 9) 21 (by omega) " << pfx << "_n" << c_m997 << "\n"
               << "  have hneq : ¬ (specT01NonlinearMod997 done * specT01NonlinearMod997 done + ((done : Int) + 1 + 1) = i128Min ∧ (997 : Int) = -1) := by\n"
               << "    intro hc; exact absurd hc.2 (by decide)\n"
               << "  unfold " << pfx << "Step\n"
               << "  have hstep := " << pfx << "_step_alu2 " << c_mod << " " << c_tot << " " << c_m997 << " 4 .mod e ((4 + 10 * done) + 1) (4 + 10 * done + 9) (4 + 10 * (done + 1)) 22 _ _ _ (by omega) "
               << pfx << "_n" << c_mod << " rfl htot hm9 (" << pfx << "_mod_ok _ _ hneq)\n"
               << "  have heq : emod (specT01NonlinearMod997 done * specT01NonlinearMod997 done + ((done : Int) + 1 + 1)) 997 = specT01NonlinearMod997 (done + 1) := by\n"
               << "    simp only [specT01NonlinearMod997, Int.add_assoc]\n"
               << "  rw [heq] at hstep; exact hstep\n\n";
        } else {
            int32_t c_step = fr.ch[3];
            int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_step)].ch[0];
            int32_t c_md = org.ast.nodes[static_cast<size_t>(c_step)].ch[1];
            int32_t c_xr = org.ast.nodes[static_cast<size_t>(c_md)].ch[0];
            int32_t c_l17 = org.ast.nodes[static_cast<size_t>(c_md)].ch[1];
            int32_t c_vi = org.ast.nodes[static_cast<size_t>(c_xr)].ch[0];
            int32_t c_l5 = org.ast.nodes[static_cast<size_t>(c_xr)].ch[1];
            os << "  have hrg := " << pfx << "_t03_range done (by omega)\n"
               << "  have hmod_rg := emod_in_half_open_range (bitXor128 ((done : Int) + 1) 5) 17 (by decide)\n"
               << "  have hna17 : Int.ofNat (17 : Int).natAbs = 17 := by decide\n"
               << "  have ha128 : inI128 (specT03NonsepXorSum done + emod (bitXor128 ((done : Int) + 1) 5) 17) = true :=\n"
               << "    " << pfx << "_inI128_bounds 0 (17 * 105 + 17) (by omega) (by omega) rfl rfl\n"
               << "  have hvi : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi << " e (4 + 8 * done + 5) 20 = .ok (Value.scalar ((done : Int) + 1), 4 + 8 * done + 6) :=\n"
               << "    " << pfx << "_step_var " << c_vi << " 2 e (4 + 8 * done + 5) 19 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
               << "  have hl5 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l5 << " e (4 + 8 * done + 6) 20 = .ok (Value.scalar 5, 4 + 8 * done + 7) :=\n"
               << "    " << pfx << "_step_lit " << c_l5 << " 5 e (4 + 8 * done + 6) 19 (by omega) " << pfx << "_n" << c_l5 << "\n"
               << "  have hxr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_xr << " e (4 + 8 * done + 4) 21 = .ok (Value.scalar (bitXor128 ((done : Int) + 1) 5), 4 + 8 * done + 7) :=\n"
               << "    " << pfx << "_step_alu2 " << c_xr << " " << c_vi << " " << c_l5 << " 6 .bitXor e (4 + 8 * done + 4) (4 + 8 * done + 6) (4 + 8 * done + 7) 20 _ _ _ (by omega) "
               << pfx << "_n" << c_xr << " rfl hvi hl5 (" << pfx << "_xor_ok _ _)\n"
               << "  have hl17 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l17 << " e (4 + 8 * done + 7) 21 = .ok (Value.scalar 17, 4 + 8 * (done + 1)) :=\n"
               << "    " << pfx << "_step_lit " << c_l17 << " 17 e (4 + 8 * done + 7) 20 (by omega) " << pfx << "_n" << c_l17 << "\n"
               << "  have hneq : ¬ (bitXor128 ((done : Int) + 1) 5 = i128Min ∧ (17 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
               << "  have hmd : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_md << " e (4 + 8 * done + 3) 22 = .ok (Value.scalar (emod (bitXor128 ((done : Int) + 1) 5) 17), 4 + 8 * (done + 1)) :=\n"
               << "    " << pfx << "_step_alu2 " << c_md << " " << c_xr << " " << c_l17 << " 4 .mod e (4 + 8 * done + 3) (4 + 8 * done + 7) (4 + 8 * (done + 1)) 21 _ _ _ (by omega) "
               << pfx << "_n" << c_md << " rfl hxr hl17 (" << pfx << "_mod_ok _ _ hneq)\n"
               << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (4 + 8 * done + 2) 22 = .ok (Value.scalar (specT03NonsepXorSum done), 4 + 8 * done + 3) :=\n"
               << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 8 * done + 2) 21 (Value.scalar (specT03NonsepXorSum done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
               << "  unfold " << pfx << "Step\n"
               << "  exact " << pfx << "_step_alu2 " << c_step << " " << c_vs << " " << c_md << " 0 .add e ((4 + 8 * done) + 1) (4 + 8 * done + 3) (4 + 8 * (done + 1)) 22 _ _ _ (by omega) "
               << pfx << "_n" << c_step << " rfl hvs hmd (" << pfx << "_add_ok _ _ ha128)\n\n";
        }
        os << "private theorem " << pfx << "_loop_inv (x n : Int) (rem done : Nat) (hdom : done + rem ≤ " << proved_domain_hi << ") :\n"
           << "    runForLoop " << pfx << "Step 2 (bindArgs [Value.scalar x] n) " << tick_bound << " rem ((done : Int) + 1)\n"
           << "      (Value.scalar (" << spec.spec_fn_name << " done)) (" << init_ticks << " + " << step_ticks << " * done) =\n"
           << "      .ok (Value.scalar (" << spec.spec_fn_name << " (done + rem)), " << init_ticks << " + " << step_ticks << " * (done + rem)) := by\n"
           << "  induction rem generalizing done with\n"
           << "  | zero => rw [Nat.add_zero]; rfl\n"
           << "  | succ m ih =>\n"
           << "    have hb0 : ¬ (" << tick_bound << " ≤ " << init_ticks << " + " << step_ticks << " * done) := by omega\n"
           << "    have hstep := " << pfx << "Step_eq x n done (by omega)\n"
           << "    have hcur : ((done : Int) + 1) + 1 = ((done + 1 : Nat) : Int) + 1 := by omega\n"
           << "    have hadj : (done + 1) + m = done + (m + 1) := by omega\n"
           << "    rw [runForLoop]; simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur]\n"
           << "    rw [ih (done + 1) (by omega), hadj]\n\n"
           << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
           << "  have _ := hk\n"
           << "  by_cases hk0 : k = 0\n"
           << "  · subst hk0; decide\n"
           << "  · have hc1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[0] << " (bindArgs [Value.scalar (k : Int)] 0) 1 23 = .ok (Value.scalar 1, 2) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 1) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[0] << "]\n"
           << "    have hc2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[1] << " (bindArgs [Value.scalar (k : Int)] 0) 2 23 = .ok (Value.scalar (k : Int), 3) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 2) by decide, show (0 : Nat) < 16 by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[1] << "]; rfl\n"
           << "    have hc0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[2] << " (bindArgs [Value.scalar (k : Int)] 0) 3 23 = .ok (Value.scalar " << init_expr << ", 4) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 3) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[2] << "]\n"
           << "    have hinv := " << pfx << "_loop_inv (k : Int) 0 k 0 (by omega)\n"
           << "    simp only [Int.natCast_zero, Nat.mul_zero, Nat.add_zero, Nat.zero_add] at hinv\n"
           << "    have hcnt : ((k : Int) - 1 + 1).toNat = k := by omega\n"
           << "    have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 =\n"
           << "        .ok (Value.scalar (" << spec.spec_fn_name << " k), " << init_ticks << " + " << step_ticks << " * k) := by\n"
           << "      rw [evalNode.eq_2]\n"
           << "      simp only [Nat.reduceAdd, show ¬ (" << tick_bound << " ≤ 0) by decide, show ¬ ((15 : Nat) ≤ 2) by decide, ↓reduceIte, "
           << pfx << "_n" << org.ast.root << ", hc1, hc2, hc0, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, "
           << "show ¬ ((k : Int) < 1) by omega, hcnt]\n"
           << "      exact hinv\n";
        if (is_t01) {
            os << "    have hrgk := " << pfx << "_t01_range k\n"
               << "    have hs64 : inSafeI64 (" << spec.spec_fn_name << " k) = true := " << pfx << "_inSafeI64_bounds 0 997 hrgk.1 (by omega) rfl rfl\n";
        } else {
            os << "    have hrgk := " << pfx << "_t03_range k hk\n"
               << "    have hs64 : inSafeI64 (" << spec.spec_fn_name << " k) = true := " << pfx << "_inSafeI64_bounds 0 (17 * 105) hrgk.1 (by omega) rfl rfl\n";
        }
        os << "    unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "    change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 >>= _) = _\n"
           << "    rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 5 fast-path for T02 (`ForRange` + Select non-convex Xor min, bounded `k ≤ 35`)
    if (spec.task_spec_id == "P1_T02_NONCONVEX" &&
        org.ast.root >= 0 && org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::ForRange) {
        const auto& fr = org.ast.nodes[static_cast<size_t>(org.ast.root)];
        int32_t c_sel = fr.ch[3];
        int32_t c_lt = org.ast.nodes[static_cast<size_t>(c_sel)].ch[0];
        int32_t c_x13_t = org.ast.nodes[static_cast<size_t>(c_sel)].ch[1];
        int32_t c_vs_s = org.ast.nodes[static_cast<size_t>(c_sel)].ch[2];
        int32_t c_x13 = org.ast.nodes[static_cast<size_t>(c_lt)].ch[0];
        int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_lt)].ch[1];
        int32_t c_mul7 = org.ast.nodes[static_cast<size_t>(c_x13)].ch[0];
        int32_t c_l13 = org.ast.nodes[static_cast<size_t>(c_x13)].ch[1];
        int32_t c_vi = org.ast.nodes[static_cast<size_t>(c_mul7)].ch[0];
        int32_t c_l7 = org.ast.nodes[static_cast<size_t>(c_mul7)].ch[1];
        int32_t c_mul7_t = org.ast.nodes[static_cast<size_t>(c_x13_t)].ch[0];
        int32_t c_l13_t = org.ast.nodes[static_cast<size_t>(c_x13_t)].ch[1];
        int32_t c_vi_t = org.ast.nodes[static_cast<size_t>(c_mul7_t)].ch[0];
        int32_t c_l7_t = org.ast.nodes[static_cast<size_t>(c_mul7_t)].ch[1];
        os << "private def " << pfx << "Prev : Nat → Int\n"
           << "  | 0 => 13\n"
           << "  | n + 1 => specT02NonconvexXorMin n\n\n"
           << "private def " << pfx << "Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=\n"
           << "  evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_sel << " e tk 23\n\n"
           << "private theorem " << pfx << "Step_eq (x n : Int) (done : Nat) (tk : Nat)\n"
           << "    (hdom : done ≤ " << proved_domain_hi << ") (htk : tk + 16 ≤ " << tick_bound << ") :\n"
           << "    ∃ t1, t1 ≤ tk + 16 ∧ " << pfx << "Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar (done : Int))) (2 + 1) (Value.scalar (" << pfx << "Prev done))) (tk + 1) =\n"
           << "      .ok (Value.scalar (" << pfx << "Prev (done + 1)), t1) := by\n"
           << "  let e := setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar (done : Int))) (2 + 1) (Value.scalar (" << pfx << "Prev done))\n"
           << "  have hs2 : getSlot e 2 = Value.scalar (done : Int) := rfl\n"
           << "  have hs3 : getSlot e 3 = Value.scalar (" << pfx << "Prev done) := rfl\n"
           << "  have hv2 : (2 : Nat) < 16 := by decide\n"
           << "  have hv3 : (3 : Nat) < 16 := by decide\n"
           << "  have hm128 : inI128 ((done : Int) * 7) = true := " << pfx << "_inI128_bounds 0 1000 (by omega) (by omega) rfl rfl\n"
           << "  have hvi1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi << " e (tk + 5) 19 = .ok (Value.scalar (done : Int), tk + 6) :=\n"
           << "    " << pfx << "_step_var " << c_vi << " 2 e (tk + 5) 18 (Value.scalar (done : Int)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
           << "  have hl7_1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l7 << " e (tk + 6) 19 = .ok (Value.scalar 7, tk + 7) :=\n"
           << "    " << pfx << "_step_lit " << c_l7 << " 7 e (tk + 6) 18 (by omega) " << pfx << "_n" << c_l7 << "\n"
           << "  have hm7_1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_mul7 << " e (tk + 4) 20 = .ok (Value.scalar ((done : Int) * 7), tk + 7) :=\n"
           << "    " << pfx << "_step_alu2 " << c_mul7 << " " << c_vi << " " << c_l7 << " 2 .mul e (tk + 4) (tk + 6) (tk + 7) 19 _ _ _ (by omega) "
           << pfx << "_n" << c_mul7 << " rfl hvi1 hl7_1 (" << pfx << "_mul_ok _ _ hm128)\n"
           << "  have hl13_1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l13 << " e (tk + 7) 20 = .ok (Value.scalar 13, tk + 8) :=\n"
           << "    " << pfx << "_step_lit " << c_l13 << " 13 e (tk + 7) 19 (by omega) " << pfx << "_n" << c_l13 << "\n"
           << "  have hx13_1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_x13 << " e (tk + 3) 21 = .ok (Value.scalar (bitXor128 ((done : Int) * 7) 13), tk + 8) :=\n"
           << "    " << pfx << "_step_alu2 " << c_x13 << " " << c_mul7 << " " << c_l13 << " 6 .bitXor e (tk + 3) (tk + 7) (tk + 8) 20 _ _ _ (by omega) "
           << pfx << "_n" << c_x13 << " rfl hm7_1 hl13_1 (" << pfx << "_xor_ok _ _)\n"
           << "  have hvs_1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (tk + 8) 21 = .ok (Value.scalar (" << pfx << "Prev done), tk + 9) :=\n"
           << "    " << pfx << "_step_var " << c_vs << " 3 e (tk + 8) 20 (Value.scalar (" << pfx << "Prev done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
           << "  have hlt : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_lt << " e (tk + 2) 22 =\n"
           << "      .ok (Value.scalar (if bitXor128 ((done : Int) * 7) 13 < " << pfx << "Prev done then 1 else 0), tk + 9) :=\n"
           << "    " << pfx << "_step_alu2 " << c_lt << " " << c_x13 << " " << c_vs << " 8 .lt e (tk + 2) (tk + 8) (tk + 9) 21 _ _ _ (by omega) "
           << pfx << "_n" << c_lt << " rfl hx13_1 hvs_1 (" << pfx << "_lt_ok _ _)\n"
           << "  have hnext : (if bitXor128 ((done : Int) * 7) 13 < " << pfx << "Prev done then bitXor128 ((done : Int) * 7) 13 else " << pfx << "Prev done) = " << pfx << "Prev (done + 1) := by\n"
           << "    cases done with\n"
           << "    | zero => decide\n"
           << "    | succ m => rfl\n"
           << "  by_cases hcond : bitXor128 ((done : Int) * 7) 13 < " << pfx << "Prev done\n"
           << "  · have hvi2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi_t << " e (tk + 11) 20 = .ok (Value.scalar (done : Int), tk + 12) :=\n"
           << "      " << pfx << "_step_var " << c_vi_t << " 2 e (tk + 11) 19 (Value.scalar (done : Int)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi_t << "\n"
           << "    have hl7_2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l7_t << " e (tk + 12) 20 = .ok (Value.scalar 7, tk + 13) :=\n"
           << "      " << pfx << "_step_lit " << c_l7_t << " 7 e (tk + 12) 19 (by omega) " << pfx << "_n" << c_l7_t << "\n"
           << "    have hm7_2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_mul7_t << " e (tk + 10) 21 = .ok (Value.scalar ((done : Int) * 7), tk + 13) :=\n"
           << "      " << pfx << "_step_alu2 " << c_mul7_t << " " << c_vi_t << " " << c_l7_t << " 2 .mul e (tk + 10) (tk + 12) (tk + 13) 20 _ _ _ (by omega) "
           << pfx << "_n" << c_mul7_t << " rfl hvi2 hl7_2 (" << pfx << "_mul_ok _ _ hm128)\n"
           << "    have hl13_2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l13_t << " e (tk + 13) 21 = .ok (Value.scalar 13, tk + 14) :=\n"
           << "      " << pfx << "_step_lit " << c_l13_t << " 13 e (tk + 13) 20 (by omega) " << pfx << "_n" << c_l13_t << "\n"
           << "    have hx13_2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_x13_t << " e (tk + 9) 22 = .ok (Value.scalar (bitXor128 ((done : Int) * 7) 13), tk + 14) :=\n"
           << "      " << pfx << "_step_alu2 " << c_x13_t << " " << c_mul7_t << " " << c_l13_t << " 6 .bitXor e (tk + 9) (tk + 13) (tk + 14) 21 _ _ _ (by omega) "
           << pfx << "_n" << c_x13_t << " rfl hm7_2 hl13_2 (" << pfx << "_xor_ok _ _)\n"
           << "    refine ⟨tk + 14, by omega, ?_⟩\n"
           << "    unfold " << pfx << "Step\n"
           << "    change evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_sel << " e (tk + 1) 23 = _\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_sel << ", show ¬ (" << tick_bound << " ≤ tk + 1) by omega, hlt, " << pfx << "_scalar_lane0, hcond, " << pfx << "_one_ne_zero, Bind.bind, Except.bind, ↓reduceIte, hx13_2]\n"
           << "    simp only [hcond, ↓reduceIte] at hnext; rw [← hnext]\n"
           << "  · have hvs2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs_s << " e (tk + 9) 22 = .ok (Value.scalar (" << pfx << "Prev done), tk + 10) :=\n"
           << "      " << pfx << "_step_var " << c_vs_s << " 3 e (tk + 9) 21 (Value.scalar (" << pfx << "Prev done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs_s << "\n"
           << "    refine ⟨tk + 10, by omega, ?_⟩\n"
           << "    unfold " << pfx << "Step\n"
           << "    change evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_sel << " e (tk + 1) 23 = _\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_sel << ", show ¬ (" << tick_bound << " ≤ tk + 1) by omega, hlt, " << pfx << "_scalar_lane0, hcond, " << pfx << "_zero_ne_zero, Bind.bind, Except.bind, ↓reduceIte, hvs2]\n"
           << "    simp only [hcond, ↓reduceIte] at hnext; rw [← hnext]\n\n"
           << "private theorem " << pfx << "_loop_inv (x n : Int) (rem done : Nat) (hdom : done + rem ≤ " << (proved_domain_hi + 1ULL) << ") (tk : Nat) (htk : tk + 16 * rem ≤ " << tick_bound << ") :\n"
           << "    ∃ t', t' ≤ tk + 16 * rem ∧ runForLoop " << pfx << "Step 2 (bindArgs [Value.scalar x] n) " << tick_bound << " rem (done : Int) (Value.scalar (" << pfx << "Prev done)) tk =\n"
           << "      .ok (Value.scalar (" << pfx << "Prev (done + rem)), t') := by\n"
           << "  induction rem generalizing done tk with\n"
           << "  | zero => exact ⟨tk, by omega, by rw [Nat.add_zero]; rfl⟩\n"
           << "  | succ m ih =>\n"
           << "    have hb0 : ¬ (" << tick_bound << " ≤ tk) := by omega\n"
           << "    rcases " << pfx << "Step_eq x n done tk (by omega) (by omega) with ⟨t1, ht1, hstep⟩\n"
           << "    have hcur : (done : Int) + 1 = ((done + 1 : Nat) : Int) := by omega\n"
           << "    rcases ih (done + 1) (by omega) t1 (by omega) with ⟨t2, ht2, hrec⟩\n"
           << "    refine ⟨t2, by omega, ?_⟩\n"
           << "    rw [runForLoop]; simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur, hrec]\n"
           << "    rw [show (done + 1) + m = done + (m + 1) by omega]\n\n"
           << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
           << "  have _ := hk\n"
           << "  have hc1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[0] << " (bindArgs [Value.scalar (k : Int)] 0) 1 23 = .ok (Value.scalar 0, 2) := by\n"
           << "    rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 1) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[0] << "]\n"
           << "  have hc2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[1] << " (bindArgs [Value.scalar (k : Int)] 0) 2 23 = .ok (Value.scalar (k : Int), 3) := by\n"
           << "    rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 2) by decide, show (0 : Nat) < 16 by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[1] << "]; rfl\n"
           << "  have hc0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[2] << " (bindArgs [Value.scalar (k : Int)] 0) 3 23 = .ok (Value.scalar 13, 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 3) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[2] << "]\n"
           << "  rcases " << pfx << "_loop_inv (k : Int) 0 (k + 1) 0 (by omega) 4 (by omega) with ⟨t_end, _, hinv⟩\n"
           << "  rw [Nat.zero_add] at hinv\n"
           << "  have hcnt : ((k : Int) - 0 + 1).toNat = k + 1 := by omega\n"
           << "  have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 =\n"
           << "      .ok (Value.scalar (specT02NonconvexXorMin k), t_end) := by\n"
           << "    rw [evalNode.eq_2]\n"
           << "    simp only [Nat.reduceAdd, show ¬ (" << tick_bound << " ≤ 0) by decide, show ¬ ((15 : Nat) ≤ 2) by decide, ↓reduceIte, "
           << pfx << "_n" << org.ast.root << ", hc1, hc2, hc0, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, show ¬ ((k : Int) < 0) by omega, hcnt]\n"
           << "    exact hinv\n"
           << "  have hrg : 0 ≤ specT02NonconvexXorMin k ∧ specT02NonconvexXorMin k ≤ 13 := by\n"
           << "    have hd : ";
        for (uint64_t v = 0; v <= proved_domain_hi; ++v) {
            if (v > 0) os << " ∨ ";
            os << "k = " << v;
        }
        os << " := by omega\n"
           << "    rcases hd with ";
        for (uint64_t v = 0; v <= proved_domain_hi; ++v) {
            if (v > 0) os << " | ";
            os << "rfl";
        }
        os << " <;> exact ⟨by decide, by decide⟩\n"
           << "  have hs64 : inSafeI64 (specT02NonconvexXorMin k) = true := " << pfx << "_inSafeI64_bounds 0 13 hrg.1 hrg.2 rfl rfl\n"
           << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 >>= _) = _\n"
           << "  rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 1: Finite bounded domains (`<= 128`) via bisection-split + kernel `decide`
    if (proved_domain_hi <= 128ULL) {
        os << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
           << "  have _ := hk\n";
        lean_tpl_detail::emit_disjunctive_cases_decide(os, 0ULL, proved_domain_hi, "  ");
        return os.str();
    }

    // Family 2: Piecewise threshold clamp AST: Select(v0 <= C, v0, C)
    if (org.ast.nodes.size() == 4 && org.ast.root == 3 && org.ast.nodes[3].op == AstOp::Select &&
        org.ast.nodes[2].op == AstOp::Alu2 && org.ast.nodes[2].aux == static_cast<uint8_t>(AluOp::Le) &&
        org.ast.nodes[1].op == AstOp::Lit && org.ast.nodes[0].op == AstOp::Var) {
        const int64_t C = org.ast.nodes[1].lit_val;
        const std::string clamp_rw = (spec.task_spec_id == "P1_U01_QUARTIC_SAFE")
                                         ? "  rw [specU01QuarticArgmin_clamp]\n"
                                         : (spec.task_spec_id == "P1_U02_QUARTIC_OVERSCALE")
                                               ? "  rw [specU02OverscaleArgmin_clamp]\n"
                                               : "  unfold specW01Clamp10\n";
        os << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
           << "  have _ := hk\n"
           << "  let env := bindArgs [Value.scalar (k : Int)] 0\n"
           << "  have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n"
           << "  have hn0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 0 env 2 22 = .ok (Value.scalar (k : Int), 3) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n0, hs0, show ¬ (" << tick_bound << " ≤ 2) by decide, show (0 : Nat) < 16 by decide, ↓reduceIte]\n"
           << "  have hn1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 1 env 3 22 = .ok (Value.scalar " << C << ", 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n1, show ¬ (" << tick_bound << " ≤ 3) by decide, ↓reduceIte]\n"
           << "  have hn2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 2 env 1 23 = .ok (Value.scalar (if (k : Int) ≤ " << C << " then 1 else 0), 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n2, show ¬ (" << tick_bound << " ≤ 1) by decide, aluOfNat, hn0, hn1, " << pfx << "_scalar_lane0, evalAlu2, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "  have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 3 env 0 24 = .ok (Value.scalar (if (k : Int) ≤ " << C << " then (k : Int) else " << C << "), 5) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n3, show ¬ (" << tick_bound << " ≤ 0) by decide, hn2, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "    by_cases hle : (k : Int) ≤ " << C << "\n"
           << "    · simp only [hle, ↓reduceIte, " << pfx << "_one_ne_zero]\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n0, hs0, show ¬ (" << tick_bound << " ≤ 4) by decide, show (0 : Nat) < 16 by decide, ↓reduceIte]\n"
           << "    · simp only [hle, ↓reduceIte, " << pfx << "_zero_ne_zero]\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n1, show ¬ (" << tick_bound << " ≤ 4) by decide, ↓reduceIte]\n"
           << "  have hs64 : inSafeI64 (if (k : Int) ≤ " << C << " then (k : Int) else " << C << ") = true := by\n"
           << "    by_cases hle : (k : Int) ≤ " << C << "\n"
           << "    · simp only [hle, ↓reduceIte]; exact " << pfx << "_inSafeI64_bounds 0 " << C << " (by omega) hle rfl rfl\n"
           << "    · simp only [hle, ↓reduceIte]; exact " << pfx << "_inSafeI64_bounds 0 " << C << " (by decide) (by decide) rfl rfl\n"
           << clamp_rw
           << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 3 env 0 24 >>= _) = _\n"
           << "  rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 3: Universal mod-11 modular inverse lookup (W02) — parametric Select-step lemmas (O(1) evalNode.eq_2)
    if (spec.task_spec_id == "P1_W02_INV11" && org.ast.root >= 0 &&
        org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::Let) {
        const auto& letn = org.ast.nodes[static_cast<size_t>(org.ast.root)];
        os << "private theorem " << pfx << "_sel_hit_gen\n"
           << "    (cur_sel eq_idx tv_idx pv_idx vr_idx kr_idx j_val tv_val : Int) (d : Nat)\n"
           << "    (h_sel : getNode? " << odef << ".nodes cur_sel = some { op := .select, aux := 0, organId := -1, litVal := 0, c0 := eq_idx, c1 := tv_idx, c2 := pv_idx, c3 := -1 })\n"
           << "    (h_eq  : getNode? " << odef << ".nodes eq_idx  = some { op := .alu2, aux := 10, organId := -1, litVal := 0, c0 := vr_idx, c1 := kr_idx, c2 := -1, c3 := -1 })\n"
           << "    (h_vr  : getNode? " << odef << ".nodes vr_idx  = some { op := .var, aux := 4, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 })\n"
           << "    (h_kr  : getNode? " << odef << ".nodes kr_idx  = some { op := .lit, aux := 0, organId := -1, litVal := j_val, c0 := -1, c1 := -1, c2 := -1, c3 := -1 })\n"
           << "    (h_tv  : getNode? " << odef << ".nodes tv_idx  = some { op := .lit, aux := 0, organId := -1, litVal := tv_val, c0 := -1, c1 := -1, c2 := -1, c3 := -1 })\n"
           << "    (e : Slots16) (hs4 : getSlot e 4 = Value.scalar j_val) (tk : Nat) (htk : tk + 8 ≤ " << tick_bound << ") :\n"
           << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " cur_sel e tk (d + 3) = .ok (Value.scalar tv_val, tk + 5) := by\n"
           << "  have hv4 : (4 : Nat) < 16 := by decide\n"
           << "  have hvr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " vr_idx e (tk + 2) (d + 1) = .ok (Value.scalar j_val, tk + 3) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_vr, show ¬ (" << tick_bound << " ≤ tk + 2) by omega, hv4, hs4, ↓reduceIte]\n"
           << "  have hkr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " kr_idx e (tk + 3) (d + 1) = .ok (Value.scalar j_val, tk + 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_kr, show ¬ (" << tick_bound << " ≤ tk + 3) by omega, ↓reduceIte]\n"
           << "  have heq : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " eq_idx e (tk + 1) (d + 2) = .ok (Value.scalar 1, tk + 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_eq, show ¬ (" << tick_bound << " ≤ tk + 1) by omega, aluOfNat, hvr, hkr, " << pfx << "_scalar_lane0, evalAlu2, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "  have htv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " tv_idx e (tk + 4) (d + 2) = .ok (Value.scalar tv_val, tk + 5) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_tv, show ¬ (" << tick_bound << " ≤ tk + 4) by omega, ↓reduceIte]\n"
           << "  rw [evalNode.eq_2]; simp only [h_sel, show ¬ (" << tick_bound << " ≤ tk) by omega, heq, " << pfx << "_scalar_lane0, " << pfx << "_one_ne_zero, Bind.bind, Except.bind, ↓reduceIte, htv]\n\n"
           << "private theorem " << pfx << "_sel_miss_gen\n"
           << "    (cur_sel eq_idx tv_idx pv_idx vr_idx kr_idx j_val : Int) (d : Nat)\n"
           << "    (h_sel : getNode? " << odef << ".nodes cur_sel = some { op := .select, aux := 0, organId := -1, litVal := 0, c0 := eq_idx, c1 := tv_idx, c2 := pv_idx, c3 := -1 })\n"
           << "    (h_eq  : getNode? " << odef << ".nodes eq_idx  = some { op := .alu2, aux := 10, organId := -1, litVal := 0, c0 := vr_idx, c1 := kr_idx, c2 := -1, c3 := -1 })\n"
           << "    (h_vr  : getNode? " << odef << ".nodes vr_idx  = some { op := .var, aux := 4, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 })\n"
           << "    (h_kr  : getNode? " << odef << ".nodes kr_idx  = some { op := .lit, aux := 0, organId := -1, litVal := j_val, c0 := -1, c1 := -1, c2 := -1, c3 := -1 })\n"
           << "    (r : Nat) (hne : (r : Int) ≠ j_val) (e : Slots16) (hs4 : getSlot e 4 = Value.scalar (r : Int)) (tk : Nat) (htk : tk + 8 ≤ " << tick_bound << ") :\n"
           << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " cur_sel e tk (d + 3) = evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " pv_idx e (tk + 4) (d + 2) := by\n"
           << "  have hv4 : (4 : Nat) < 16 := by decide\n"
           << "  have hvr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " vr_idx e (tk + 2) (d + 1) = .ok (Value.scalar (r : Int), tk + 3) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_vr, show ¬ (" << tick_bound << " ≤ tk + 2) by omega, hv4, hs4, ↓reduceIte]\n"
           << "  have hkr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " kr_idx e (tk + 3) (d + 1) = .ok (Value.scalar j_val, tk + 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_kr, show ¬ (" << tick_bound << " ≤ tk + 3) by omega, ↓reduceIte]\n"
           << "  have heq : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " eq_idx e (tk + 1) (d + 2) = .ok (Value.scalar 0, tk + 4) := by\n"
           << "    rw [evalNode.eq_2]; simp only [h_eq, show ¬ (" << tick_bound << " ≤ tk + 1) by omega, aluOfNat, hvr, hkr, " << pfx << "_scalar_lane0, evalAlu2, hne, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "  rw [evalNode.eq_2]; simp only [h_sel, show ¬ (" << tick_bound << " ≤ tk) by omega, heq, " << pfx << "_scalar_lane0, " << pfx << "_zero_ne_zero, Bind.bind, Except.bind, ↓reduceIte]\n\n";
        int32_t cur_sel = letn.ch[1];
        uint32_t cur_dep = 23u;
        uint32_t tk_off = 0u;
        int step_idx = 0;
        struct SelStepInfo {
            int32_t cur_sel, eq_idx, tv_idx, pv_idx, vr_idx, kr_idx;
            int64_t j_val, tv_val;
            int sfx;
            uint32_t cur_dep, tk_off;
        };
        std::vector<SelStepInfo> steps;
        while (cur_sel >= 0 && static_cast<size_t>(cur_sel) < org.ast.nodes.size() &&
               org.ast.nodes[static_cast<size_t>(cur_sel)].op == AstOp::Select) {
            const auto& sn = org.ast.nodes[static_cast<size_t>(cur_sel)];
            int32_t eq_idx = sn.ch[0];
            int32_t tv_idx = sn.ch[1];
            int32_t pv_idx = sn.ch[2];
            const auto& eqn = org.ast.nodes[static_cast<size_t>(eq_idx)];
            int32_t vr_idx = eqn.ch[0];
            int32_t kr_idx = eqn.ch[1];
            int64_t j_val = org.ast.nodes[static_cast<size_t>(kr_idx)].lit_val;
            int64_t tv_val = org.ast.nodes[static_cast<size_t>(tv_idx)].lit_val;
            steps.push_back({cur_sel, eq_idx, tv_idx, pv_idx, vr_idx, kr_idx, j_val, tv_val, step_idx, cur_dep, tk_off});
            ++step_idx;
            cur_sel = pv_idx;
            cur_dep -= 1u;
            tk_off += 4u;
        }
        int64_t bot_val = org.ast.nodes[static_cast<size_t>(cur_sel)].lit_val;
        os << "private theorem " << pfx << "_inv11_eval (r : Nat) (hr : r < 11) (e : Slots16)\n"
           << "    (hs4 : getSlot e 4 = Value.scalar (r : Int)) :\n"
           << "    ∃ t', t' ≤ 59 ∧ evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
           << letn.ch[1] << " e 4 23 = .ok (Value.scalar (invMod11Nat r), t') := by\n"
           << "  have hc : r = 0 ∨ r = 1 ∨ r = 2 ∨ r = 3 ∨ r = 4 ∨ r = 5 ∨ r = 6 ∨ r = 7 ∨ r = 8 ∨ r = 9 ∨ r = 10 := by omega\n"
           << "  rcases hc with rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl\n";
        for (int target_r = 0; target_r <= 10; ++target_r) {
            os << "  ·\n";
            std::string cur_chain;
            for (const auto& stp : steps) {
                uint32_t tk_c = 4u + stp.tk_off;
                if (stp.j_val == target_r) {
                    const std::string hnm = "hhit_" + std::to_string(stp.sfx);
                    os << "    have " << hnm << " := " << pfx << "_sel_hit_gen "
                       << stp.cur_sel << " " << stp.eq_idx << " " << stp.tv_idx << " " << stp.pv_idx << " "
                       << stp.vr_idx << " " << stp.kr_idx << " " << stp.j_val << " " << stp.tv_val << " " << (stp.cur_dep - 3u)
                       << " " << pfx << "_n" << stp.cur_sel << " " << pfx << "_n" << stp.eq_idx << " " << pfx << "_n" << stp.vr_idx
                       << " " << pfx << "_n" << stp.kr_idx << " " << pfx << "_n" << stp.tv_idx
                       << " e hs4 " << tk_c << " (by decide)\n"
                       << "    exact ⟨" << (tk_c + 5u) << ", by decide, "
                       << (cur_chain.empty() ? hnm : (cur_chain + ".trans " + hnm)) << "⟩\n";
                    break;
                }
                const std::string mnm = "hm_" + std::to_string(stp.sfx);
                os << "    have " << mnm << " := " << pfx << "_sel_miss_gen "
                   << stp.cur_sel << " " << stp.eq_idx << " " << stp.tv_idx << " " << stp.pv_idx << " "
                   << stp.vr_idx << " " << stp.kr_idx << " " << stp.j_val << " " << (stp.cur_dep - 3u)
                   << " " << pfx << "_n" << stp.cur_sel << " " << pfx << "_n" << stp.eq_idx << " " << pfx << "_n" << stp.vr_idx
                   << " " << pfx << "_n" << stp.kr_idx
                   << " " << target_r << " (by decide) e hs4 " << tk_c << " (by decide)\n";
                if (cur_chain.empty()) cur_chain = mnm;
                else {
                    const std::string cnm = "hc_" + std::to_string(stp.sfx);
                    os << "    have " << cnm << " := " << cur_chain << ".trans " << mnm << "\n";
                    cur_chain = cnm;
                }
            }
            if (target_r == 0) {
                uint32_t tk_c = 4u + tk_off;
                os << "    have hbot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << cur_sel
                   << " e " << tk_c << " " << cur_dep << " = .ok (Value.scalar " << bot_val << ", " << (tk_c + 1u) << ") := by\n"
                   << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << cur_sel << ", show ¬ (" << tick_bound << " ≤ " << tk_c << ") by decide, ↓reduceIte]\n"
                   << "    exact ⟨" << (tk_c + 1u) << ", by decide, "
                   << (cur_chain.empty() ? std::string("hbot") : (cur_chain + ".trans hbot")) << "⟩\n";
            }
        }
        os << "\ntheorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
           << "  have _ := hk\n"
           << "  have hlt : k % 11 < 11 := Nat.mod_lt k (by decide)\n"
           << "  have hkm : ((k % 11 : Nat) : Int) = emod (k : Int) 11 := (" << pfx << "_nat_ediv_emod k 11 (by decide)).2.symm\n"
           << "  have hneq : ¬ ((k : Int) = i128Min ∧ (11 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
           << "  let env := bindArgs [Value.scalar (k : Int)] 0\n"
           << "  have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n"
           << "  have ha0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 0 env 2 22 = .ok (Value.scalar (k : Int), 3) :=\n"
           << "    " << pfx << "_step_var 0 0 env 2 21 (Value.scalar (k : Int)) (by decide) (by decide) hs0 " << pfx << "_n0\n"
           << "  have ha1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 1 env 3 22 = .ok (Value.scalar 11, 4) :=\n"
           << "    " << pfx << "_step_lit 1 11 env 3 21 (by decide) " << pfx << "_n1\n"
           << "  have hm2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " 2 env 1 23 = .ok (Value.scalar ((k % 11 : Nat) : Int), 4) := by\n"
           << "    rw [hkm]\n"
           << "    exact " << pfx << "_step_alu2 2 0 1 4 .mod env 1 3 4 22 _ _ _ (by decide) " << pfx << "_n2 rfl ha0 ha1 (" << pfx << "_mod_ok _ _ hneq)\n"
           << "  have hs4_env : getSlot (setSlot env 4 (Value.scalar ((k % 11 : Nat) : Int))) 4 = Value.scalar ((k % 11 : Nat) : Int) := rfl\n"
           << "  rcases " << pfx << "_inv11_eval (k % 11) hlt (setSlot env 4 (Value.scalar ((k % 11 : Nat) : Int))) hs4_env with ⟨t_end, _, hsel⟩\n"
           << "  have hlet : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root
           << " env 0 24 = .ok (Value.scalar (invMod11Nat (k % 11)), t_end) :=\n"
           << "    " << pfx << "_step_let " << org.ast.root << " 2 " << letn.ch[1] << " 4 env 0 4 t_end 23 _ _ (by decide) (by decide) "
           << pfx << "_n" << org.ast.root << " hm2 hsel\n"
           << "  have hrg : 0 ≤ invMod11Nat (k % 11) ∧ invMod11Nat (k % 11) ≤ 10 := by\n"
           << "    have hc : k % 11 = 0 ∨ k % 11 = 1 ∨ k % 11 = 2 ∨ k % 11 = 3 ∨ k % 11 = 4 ∨ k % 11 = 5 ∨ k % 11 = 6 ∨ k % 11 = 7 ∨ k % 11 = 8 ∨ k % 11 = 9 ∨ k % 11 = 10 := by omega\n"
           << "    rcases hc with h | h | h | h | h | h | h | h | h | h | h <;> (rw [h]; exact ⟨by decide, by decide⟩)\n"
           << "  have hs64 : inSafeI64 (invMod11Nat (k % 11)) = true := " << pfx << "_inSafeI64_bounds 0 10 hrg.1 hrg.2 rfl rfl\n"
           << "  rw [specW02TotalInv11, invMod11Nat_mod11]\n"
           << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 >>= _) = _\n"
           << "  rw [hlet]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 4: Generic Straight-Line Var(0)/Lit/Alu2 Arithmetic & Period-Fold DAGs
    if ((spec.task_spec_id == "P1_CF01_OPT" || spec.task_spec_id == "P1_CF02_OPT" ||
         spec.task_spec_id == "P1_CF03_OPT" || spec.task_spec_id == "P1_U03_CUBIC_TELE" ||
         spec.task_spec_id == "P1_S04D_EMP" || spec.task_spec_id == "P1_S04D_OPT" ||
         spec.task_spec_id == "P1_CF05_OPT" || spec.task_spec_id == "P1_U04_MOD16_PERIOD") &&
        org.ast.root >= 0 && org.ast.nodes[static_cast<size_t>(org.ast.root)].op != AstOp::ForRange) {
        std::ostringstream body;
        body << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
             << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
             << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
             << "  have _ := hk\n";
        if (spec.task_spec_id == "P1_CF05_OPT") {
            body << "  have hmod_lt : k % 8 < 8 := Nat.mod_lt k (by decide)\n";
        } else if (spec.task_spec_id == "P1_U04_MOD16_PERIOD") {
            body << "  have hmod_lt : k % 16 < 16 := Nat.mod_lt k (by decide)\n";
        }
        body << "  let env := bindArgs [Value.scalar (k : Int)] 0\n"
             << "  have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n";
        uint32_t sc = 0;
        auto info = lean_tpl_detail::emit_straight_line_eval(
            body, org.ast, org.ast.root, odef, pfx, tick_bound, 0ULL, 24u, proved_domain_hi, sc);
        if (info.ok) {
            std::string root_rw;
            std::string safe_lo_prf = "(by omega)";
            std::string safe_hi_prf = "(by omega)";
            std::string safe_max_str = lean_tpl_detail::i128_to_str(info.hi);
            if (spec.task_spec_id == "P1_CF01_OPT") {
                body << "  have hcl : " << info.lean_expr << " = specCF01TriSum k := specCF01TriSum_closed k\n";
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_max_str = lean_tpl_detail::i128_to_str(info.hi);
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            } else if (spec.task_spec_id == "P1_CF02_OPT") {
                body << "  have hcl : " << info.lean_expr << " = specCF02OddSqSum k := (specCF02OddSqSum_closed k).symm\n";
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            } else if (spec.task_spec_id == "P1_CF03_OPT") {
                body << "  have hcl : " << info.lean_expr << " = specCF03TeleDiff k := by\n"
                     << "    rw [specCF03TeleDiff_closed]\n"
                     << "    repeat first | rw [Int.mul_add] | rw [Int.add_mul] | rw [Int.mul_one] | rw [Int.one_mul] | rw [Int.mul_assoc]\n"
                     << "    omega\n";
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            } else if (spec.task_spec_id == "P1_U03_CUBIC_TELE") {
                body << "  have hcl : " << info.lean_expr << " = specU03CubicTeleDiff k := by\n"
                     << "    rw [specU03CubicTeleDiff_closed]\n"
                     << "    repeat first | rw [Int.mul_add] | rw [Int.add_mul] | rw [Int.mul_one] | rw [Int.one_mul] | rw [Int.mul_assoc]\n"
                     << "    omega\n";
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            } else if (spec.task_spec_id == "P1_S04D_EMP" || spec.task_spec_id == "P1_S04D_OPT") {
                body << "  have hcl : " << info.lean_expr << " = specS04dDegenerate k := rfl\n"
                     << "  have hrg := emod_in_half_open_range ((k : Int) * 5) 11 (by decide)\n"
                     << "  have hna11 : Int.ofNat (11 : Int).natAbs = 11 := by decide\n";
                safe_max_str = "11";
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact hrg.1)";
                safe_hi_prf = "(by rw [← hcl]; omega)";
            } else if (spec.task_spec_id == "P1_CF05_OPT") {
                body << "  have htri := specCF01TriSum_closed (k % 8)\n"
                     << "  have hcl : " << info.lean_expr << " = specCF05PeriodMod8 k := by\n"
                     << "    rw [htri, specCF05PeriodMod8_closed k]; omega\n";
                safe_max_str = lean_tpl_detail::i128_to_str(info.hi);
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            } else if (spec.task_spec_id == "P1_U04_MOD16_PERIOD") {
                body << "  have htri := specCF01TriSum_closed (k % 16)\n"
                     << "  have hcl : " << info.lean_expr << " = specU04Mod16PeriodSum k := by\n"
                     << "    rw [htri, specU04Mod16PeriodSum_closed k]; omega\n";
                safe_max_str = lean_tpl_detail::i128_to_str(info.hi);
                root_rw = "  rw [hcl] at " + info.fact_name + "\n";
                safe_lo_prf = "(by rw [← hcl]; exact " + info.lo_fact + ")";
                safe_hi_prf = "(by rw [← hcl]; exact " + info.hi_fact + ")";
            }
            body << root_rw
                 << "  have hs64 : inSafeI64 (" << spec.spec_fn_name << " k) = true :=\n"
                 << "    " << pfx << "_inSafeI64_bounds 0 " << safe_max_str << " "
                 << safe_lo_prf << " " << safe_hi_prf << " rfl rfl\n"
                 << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
                 << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 >>= _) = _\n"
                 << "  rw [" << info.fact_name << "]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
            os << body.str();
            return os.str();
        }
    }

    // Family 5a: Inductive Scalar ForRange Loops (`CF01_EMP`, `CF02_EMP`, `CF03_EMP`, `CF05_EMP`, `S04D_EMP`)
    if (spec.task_spec_id == "P1_CF01_EMP" || spec.task_spec_id == "P1_CF02_EMP" ||
        spec.task_spec_id == "P1_CF03_EMP" || spec.task_spec_id == "P1_CF05_EMP" ||
        spec.task_spec_id == "P1_S04D_EMP") {
        const auto& fr = org.ast.nodes[static_cast<size_t>(org.ast.root)];
        if (fr.op == AstOp::ForRange) {
            const uint64_t step_ticks = (spec.task_spec_id == "P1_CF01_EMP") ? 4ULL :
                                        (spec.task_spec_id == "P1_CF02_EMP") ? 8ULL :
                                        (spec.task_spec_id == "P1_CF03_EMP") ? 14ULL : 6ULL;
            const uint64_t init_ticks = 4ULL;
            os << "private def " << pfx << "Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=\n"
               << "  evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e tk 23\n\n"
               << "private theorem " << pfx << "Step_eq (x n : Int) (done : Nat) (hdom : done < " << proved_domain_hi << ") :\n"
               << "    " << pfx << "Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar (" << spec.spec_fn_name << " done))) ((" << init_ticks << " + " << step_ticks << " * done) + 1) =\n"
               << "      .ok (Value.scalar (" << spec.spec_fn_name << " (done + 1)), " << init_ticks << " + " << step_ticks << " * (done + 1)) := by\n"
               << "  let e := setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar (" << spec.spec_fn_name << " done))\n"
               << "  have hs2 : getSlot e 2 = Value.scalar ((done : Int) + 1) := rfl\n"
               << "  have hs3 : getSlot e 3 = Value.scalar (" << spec.spec_fn_name << " done) := rfl\n"
               << "  have hv2 : 2 < 16 := by decide\n"
               << "  have hv3 : 3 < 16 := by decide\n";
            if (spec.task_spec_id == "P1_CF01_EMP") {
                int32_t c_vs = org.ast.nodes[static_cast<size_t>(fr.ch[3])].ch[0];
                int32_t c_vi = org.ast.nodes[static_cast<size_t>(fr.ch[3])].ch[1];
                os << "  have h2m : 2 * specCF01TriSum (done + 1) = ((done + 1 : Nat) : Int) * (((done + 1 : Nat) : Int) + 1) := specCF01TriSum_two_mul (done + 1)\n"
                   << "  have hnn : 0 ≤ specCF01TriSum (done + 1) := specCF01TriSum_nonneg (done + 1)\n"
                   << "  have hbd : ((done + 1 : Nat) : Int) * (((done + 1 : Nat) : Int) + 1) ≤ " << proved_domain_hi << " * " << (proved_domain_hi + 1ULL) << " :=\n"
                   << "    Int.mul_le_mul (by omega : ((done + 1 : Nat) : Int) ≤ " << proved_domain_hi << ") (by omega : ((done + 1 : Nat) : Int) + 1 ≤ " << (proved_domain_hi + 1ULL) << ") (by omega : (0 : Int) ≤ ((done + 1 : Nat) : Int) + 1) (by decide : (0 : Int) ≤ " << proved_domain_hi << ")\n"
                   << "  have hs128 : inI128 (specCF01TriSum (done + 1)) = true :=\n"
                   << "    " << pfx << "_inI128_bounds 0 " << (proved_domain_hi * (proved_domain_hi + 1ULL)) << " hnn (by omega) rfl rfl\n"
                   << "  have heq : specCF01TriSum done + ((done : Int) + 1) = specCF01TriSum (done + 1) := rfl\n"
                   << "  have hadd128 : inI128 (specCF01TriSum done + ((done : Int) + 1)) = true := by rw [heq]; exact hs128\n"
                   << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs
                   << " e (4 + 4 * done + 2) 22 = .ok (Value.scalar (specCF01TriSum done), 4 + 4 * done + 3) :=\n"
                   << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 4 * done + 2) 21 (Value.scalar (specCF01TriSum done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
                   << "  have hvi : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi
                   << " e (4 + 4 * done + 3) 22 = .ok (Value.scalar ((done : Int) + 1), 4 + 4 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_var " << c_vi << " 2 e (4 + 4 * done + 3) 21 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
                   << "  unfold " << pfx << "Step\n"
                   << "  have hstep := " << pfx << "_step_alu2 " << fr.ch[3] << " " << c_vs << " " << c_vi << " 0 .add e ((4 + 4 * done) + 1) (4 + 4 * done + 3) (4 + 4 * (done + 1)) 22 _ _ _ (by omega) "
                   << pfx << "_n" << fr.ch[3] << " rfl hvs hvi (" << pfx << "_add_ok _ _ hadd128)\n"
                   << "  rw [heq] at hstep; exact hstep\n\n";
            } else if (spec.task_spec_id == "P1_CF02_EMP") {
                int32_t c_step = fr.ch[3];
                int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_step)].ch[0];
                int32_t c_odd = org.ast.nodes[static_cast<size_t>(c_step)].ch[1];
                int32_t c_twoi = org.ast.nodes[static_cast<size_t>(c_odd)].ch[0];
                int32_t c_l1 = org.ast.nodes[static_cast<size_t>(c_odd)].ch[1];
                int32_t c_l2 = org.ast.nodes[static_cast<size_t>(c_twoi)].ch[0];
                int32_t c_vi = org.ast.nodes[static_cast<size_t>(c_twoi)].ch[1];
                os << "  have hcl_d := specCF02OddSqSum_closed done\n"
                   << "  have hsq_nn : 0 ≤ (done : Int) * (done : Int) := Int.mul_nonneg (Int.natCast_nonneg done) (Int.natCast_nonneg done)\n"
                   << "  have hsq_bd : (done : Int) * (done : Int) ≤ " << (proved_domain_hi * proved_domain_hi) << " := Int.mul_le_mul (by omega : (done : Int) ≤ " << proved_domain_hi << ") (by omega : (done : Int) ≤ " << proved_domain_hi << ") (by omega : (0 : Int) ≤ (done : Int)) (by decide : (0 : Int) ≤ " << proved_domain_hi << ")\n"
                   << "  have hm128 : inI128 (2 * ((done : Int) + 1)) = true := " << pfx << "_inI128_bounds 0 25000 (by omega) (by omega) rfl rfl\n"
                   << "  have hs128 : inI128 (2 * ((done : Int) + 1) - 1) = true := " << pfx << "_inI128_bounds 0 25000 (by omega) (by omega) rfl rfl\n"
                   << "  have ha128 : inI128 (specCF02OddSqSum done + (2 * ((done : Int) + 1) - 1)) = true :=\n"
                   << "    " << pfx << "_inI128_bounds 0 " << (proved_domain_hi * proved_domain_hi + 25000ULL) << " (by rw [hcl_d]; omega) (by rw [hcl_d]; omega) rfl rfl\n"
                   << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (4 + 8 * done + 2) 22 = .ok (Value.scalar (specCF02OddSqSum done), 4 + 8 * done + 3) :=\n"
                   << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 8 * done + 2) 21 (Value.scalar (specCF02OddSqSum done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
                   << "  have hl2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l2 << " e (4 + 8 * done + 5) 20 = .ok (Value.scalar 2, 4 + 8 * done + 6) :=\n"
                   << "    " << pfx << "_step_lit " << c_l2 << " 2 e (4 + 8 * done + 5) 19 (by omega) " << pfx << "_n" << c_l2 << "\n"
                   << "  have hvi : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi << " e (4 + 8 * done + 6) 20 = .ok (Value.scalar ((done : Int) + 1), 4 + 8 * done + 7) :=\n"
                   << "    " << pfx << "_step_var " << c_vi << " 2 e (4 + 8 * done + 6) 19 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
                   << "  have htwo : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_twoi << " e (4 + 8 * done + 4) 21 = .ok (Value.scalar (2 * ((done : Int) + 1)), 4 + 8 * done + 7) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_twoi << " " << c_l2 << " " << c_vi << " 2 .mul e (4 + 8 * done + 4) (4 + 8 * done + 6) (4 + 8 * done + 7) 20 _ _ _ (by omega) "
                   << pfx << "_n" << c_twoi << " rfl hl2 hvi (" << pfx << "_mul_ok _ _ hm128)\n"
                   << "  have hl1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l1 << " e (4 + 8 * done + 7) 21 = .ok (Value.scalar 1, 4 + 8 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_lit " << c_l1 << " 1 e (4 + 8 * done + 7) 20 (by omega) " << pfx << "_n" << c_l1 << "\n"
                   << "  have hodd : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_odd << " e (4 + 8 * done + 3) 22 = .ok (Value.scalar (2 * ((done : Int) + 1) - 1), 4 + 8 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_odd << " " << c_twoi << " " << c_l1 << " 1 .sub e (4 + 8 * done + 3) (4 + 8 * done + 7) (4 + 8 * (done + 1)) 21 _ _ _ (by omega) "
                   << pfx << "_n" << c_odd << " rfl htwo hl1 (" << pfx << "_sub_ok _ _ hs128)\n"
                   << "  unfold " << pfx << "Step\n"
                   << "  have hstep := " << pfx << "_step_alu2 " << c_step << " " << c_vs << " " << c_odd << " 0 .add e ((4 + 8 * done) + 1) (4 + 8 * done + 3) (4 + 8 * (done + 1)) 22 _ _ _ (by omega) "
                   << pfx << "_n" << c_step << " rfl hvs hodd (" << pfx << "_add_ok _ _ ha128)\n"
                   << "  have heq : specCF02OddSqSum done + (2 * ((done : Int) + 1) - 1) = specCF02OddSqSum (done + 1) := by\n"
                   << "    simp only [specCF02OddSqSum]; omega\n"
                   << "  rw [heq] at hstep; exact hstep\n\n";
            } else if (spec.task_spec_id == "P1_CF03_EMP") {
                int32_t c_step = fr.ch[3];
                int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_step)].ch[0];
                int32_t c_df = org.ast.nodes[static_cast<size_t>(c_step)].ch[1];
                int32_t c_sq1 = org.ast.nodes[static_cast<size_t>(c_df)].ch[0];
                int32_t c_sq0 = org.ast.nodes[static_cast<size_t>(c_df)].ch[1];
                int32_t c_ip1A = org.ast.nodes[static_cast<size_t>(c_sq1)].ch[0];
                int32_t c_ip1B = org.ast.nodes[static_cast<size_t>(c_sq1)].ch[1];
                int32_t c_viA = org.ast.nodes[static_cast<size_t>(c_ip1A)].ch[0];
                int32_t c_l1A = org.ast.nodes[static_cast<size_t>(c_ip1A)].ch[1];
                int32_t c_viB = org.ast.nodes[static_cast<size_t>(c_ip1B)].ch[0];
                int32_t c_l1B = org.ast.nodes[static_cast<size_t>(c_ip1B)].ch[1];
                int32_t c_vi0 = org.ast.nodes[static_cast<size_t>(c_sq0)].ch[0];
                int32_t c_vi1 = org.ast.nodes[static_cast<size_t>(c_sq0)].ch[1];
                os << "  have hcl_d := specCF03TeleDiff_closed done\n"
                   << "  have he2 : ((done : Int) + 1 + 1) = (done : Int) + 2 := by omega\n"
                   << "  have hsq_nn : 0 ≤ ((done : Int) + 1) * ((done : Int) + 1) := Int.mul_nonneg (by omega) (by omega)\n"
                   << "  have hsq2_nn : 0 ≤ ((done : Int) + 2) * ((done : Int) + 2) := Int.mul_nonneg (by omega) (by omega)\n"
                   << "  have hsq_p : (((done : Int) + 1) * ((done : Int) + 1)) ≤ 4004001 := Int.le_trans (Int.mul_le_mul (by omega : (done : Int) + 1 ≤ 2001) (by omega : (done : Int) + 1 ≤ 2001) (by omega : (0 : Int) ≤ (done : Int) + 1) (by decide : (0 : Int) ≤ 2001)) (by decide)\n"
                   << "  have hsq_n : (((done : Int) + 2) * ((done : Int) + 2)) ≤ 4008004 := Int.le_trans (Int.mul_le_mul (by omega : (done : Int) + 2 ≤ 2002) (by omega : (done : Int) + 2 ≤ 2002) (by omega : (0 : Int) ≤ (done : Int) + 2) (by decide : (0 : Int) ≤ 2002)) (by decide)\n"
                   << "  have hi128_1 : inI128 (((done : Int) + 1) + 1) = true := " << pfx << "_inI128_bounds 0 2005 (by omega) (by omega) rfl rfl\n"
                   << "  have hi128_2 : inI128 ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1)) = true := " << pfx << "_inI128_bounds 0 4020025 (by rw [he2]; exact hsq2_nn) (by rw [he2]; omega) rfl rfl\n"
                   << "  have hi128_3 : inI128 (((done : Int) + 1) * ((done : Int) + 1)) = true := " << pfx << "_inI128_bounds 0 4004001 hsq_nn hsq_p rfl rfl\n"
                   << "  have hi128_4 : inI128 ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1) - ((done : Int) + 1) * ((done : Int) + 1)) = true :=\n"
                   << "    " << pfx << "_inI128_bounds (-4004001) 4020025 (by rw [he2]; omega) (by rw [he2]; omega) rfl rfl\n"
                   << "  have hi128_5 : inI128 (specCF03TeleDiff done + ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1) - ((done : Int) + 1) * ((done : Int) + 1))) = true :=\n"
                   << "    " << pfx << "_inI128_bounds (-4004001) 8030000 (by rw [hcl_d, he2]; omega) (by rw [hcl_d, he2]; omega) rfl rfl\n"
                   << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (4 + 14 * done + 2) 22 = .ok (Value.scalar (specCF03TeleDiff done), 4 + 14 * done + 3) :=\n"
                   << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 14 * done + 2) 21 (Value.scalar (specCF03TeleDiff done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
                   << "  have hviA : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_viA << " e (4 + 14 * done + 6) 19 = .ok (Value.scalar ((done : Int) + 1), 4 + 14 * done + 7) :=\n"
                   << "    " << pfx << "_step_var " << c_viA << " 2 e (4 + 14 * done + 6) 18 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_viA << "\n"
                   << "  have hl1A : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l1A << " e (4 + 14 * done + 7) 19 = .ok (Value.scalar 1, 4 + 14 * done + 8) :=\n"
                   << "    " << pfx << "_step_lit " << c_l1A << " 1 e (4 + 14 * done + 7) 18 (by omega) " << pfx << "_n" << c_l1A << "\n"
                   << "  have hipA : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ip1A << " e (4 + 14 * done + 5) 20 = .ok (Value.scalar (((done : Int) + 1) + 1), 4 + 14 * done + 8) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_ip1A << " " << c_viA << " " << c_l1A << " 0 .add e (4 + 14 * done + 5) (4 + 14 * done + 7) (4 + 14 * done + 8) 19 _ _ _ (by omega) "
                   << pfx << "_n" << c_ip1A << " rfl hviA hl1A (" << pfx << "_add_ok _ _ hi128_1)\n"
                   << "  have hviB : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_viB << " e (4 + 14 * done + 9) 19 = .ok (Value.scalar ((done : Int) + 1), 4 + 14 * done + 10) :=\n"
                   << "    " << pfx << "_step_var " << c_viB << " 2 e (4 + 14 * done + 9) 18 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_viB << "\n"
                   << "  have hl1B : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l1B << " e (4 + 14 * done + 10) 19 = .ok (Value.scalar 1, 4 + 14 * done + 11) :=\n"
                   << "    " << pfx << "_step_lit " << c_l1B << " 1 e (4 + 14 * done + 10) 18 (by omega) " << pfx << "_n" << c_l1B << "\n"
                   << "  have hipB : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ip1B << " e (4 + 14 * done + 8) 20 = .ok (Value.scalar (((done : Int) + 1) + 1), 4 + 14 * done + 11) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_ip1B << " " << c_viB << " " << c_l1B << " 0 .add e (4 + 14 * done + 8) (4 + 14 * done + 10) (4 + 14 * done + 11) 19 _ _ _ (by omega) "
                   << pfx << "_n" << c_ip1B << " rfl hviB hl1B (" << pfx << "_add_ok _ _ hi128_1)\n"
                   << "  have hsq1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_sq1 << " e (4 + 14 * done + 4) 21 =\n"
                   << "      .ok (Value.scalar ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1)), 4 + 14 * done + 11) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_sq1 << " " << c_ip1A << " " << c_ip1B << " 2 .mul e (4 + 14 * done + 4) (4 + 14 * done + 8) (4 + 14 * done + 11) 20 _ _ _ (by omega) "
                   << pfx << "_n" << c_sq1 << " rfl hipA hipB (" << pfx << "_mul_ok _ _ hi128_2)\n"
                   << "  have hvi0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi0 << " e (4 + 14 * done + 12) 20 = .ok (Value.scalar ((done : Int) + 1), 4 + 14 * done + 13) :=\n"
                   << "    " << pfx << "_step_var " << c_vi0 << " 2 e (4 + 14 * done + 12) 19 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi0 << "\n"
                   << "  have hvi1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi1 << " e (4 + 14 * done + 13) 20 = .ok (Value.scalar ((done : Int) + 1), 4 + 14 * done + 14) :=\n"
                   << "    " << pfx << "_step_var " << c_vi1 << " 2 e (4 + 14 * done + 13) 19 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi1 << "\n"
                   << "  have hsq0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_sq0 << " e (4 + 14 * done + 11) 21 =\n"
                   << "      .ok (Value.scalar (((done : Int) + 1) * ((done : Int) + 1)), 4 + 14 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_sq0 << " " << c_vi0 << " " << c_vi1 << " 2 .mul e (4 + 14 * done + 11) (4 + 14 * done + 13) (4 + 14 * (done + 1)) 20 _ _ _ (by omega) "
                   << pfx << "_n" << c_sq0 << " rfl hvi0 hvi1 (" << pfx << "_mul_ok _ _ hi128_3)\n"
                   << "  have hdf : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_df << " e (4 + 14 * done + 3) 22 =\n"
                   << "      .ok (Value.scalar ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1) - ((done : Int) + 1) * ((done : Int) + 1)), 4 + 14 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_df << " " << c_sq1 << " " << c_sq0 << " 1 .sub e (4 + 14 * done + 3) (4 + 14 * done + 11) (4 + 14 * (done + 1)) 21 _ _ _ (by omega) "
                   << pfx << "_n" << c_df << " rfl hsq1 hsq0 (" << pfx << "_sub_ok _ _ hi128_4)\n"
                   << "  unfold " << pfx << "Step\n"
                   << "  have hstep := " << pfx << "_step_alu2 " << c_step << " " << c_vs << " " << c_df << " 0 .add e ((4 + 14 * done) + 1) (4 + 14 * done + 3) (4 + 14 * (done + 1)) 22 _ _ _ (by omega) "
                   << pfx << "_n" << c_step << " rfl hvs hdf (" << pfx << "_add_ok _ _ hi128_5)\n"
                   << "  have heq : specCF03TeleDiff done + ((((done : Int) + 1) + 1) * (((done : Int) + 1) + 1) - ((done : Int) + 1) * ((done : Int) + 1)) = specCF03TeleDiff (done + 1) := by\n"
                   << "    simp only [specCF03TeleDiff, he2]\n"
                   << "  rw [heq] at hstep; exact hstep\n\n";
            } else if (spec.task_spec_id == "P1_S04D_EMP") {
                int32_t c_step = fr.ch[3];
                int32_t c_add = org.ast.nodes[static_cast<size_t>(c_step)].ch[0];
                int32_t c_m11 = org.ast.nodes[static_cast<size_t>(c_step)].ch[1];
                int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_add)].ch[0];
                int32_t c_l5 = org.ast.nodes[static_cast<size_t>(c_add)].ch[1];
                os << "  have hrg_d := emod_in_half_open_range ((done : Int) * 5) 11 (by decide)\n"
                   << "  have hna11 : Int.ofNat (11 : Int).natAbs = 11 := by decide\n"
                   << "  have ha128 : inI128 (specS04dDegenerate done + 5) = true :=\n"
                   << "    " << pfx << "_inI128_bounds 0 20 (by unfold specS04dDegenerate; omega) (by unfold specS04dDegenerate; omega) rfl rfl\n"
                   << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (4 + 6 * done + 3) 21 = .ok (Value.scalar (specS04dDegenerate done), 4 + 6 * done + 4) :=\n"
                   << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 6 * done + 3) 20 (Value.scalar (specS04dDegenerate done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
                   << "  have hl5 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l5 << " e (4 + 6 * done + 4) 21 = .ok (Value.scalar 5, 4 + 6 * done + 5) :=\n"
                   << "    " << pfx << "_step_lit " << c_l5 << " 5 e (4 + 6 * done + 4) 20 (by omega) " << pfx << "_n" << c_l5 << "\n"
                   << "  have hadd : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_add << " e (4 + 6 * done + 2) 22 = .ok (Value.scalar (specS04dDegenerate done + 5), 4 + 6 * done + 5) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_add << " " << c_vs << " " << c_l5 << " 0 .add e (4 + 6 * done + 2) (4 + 6 * done + 4) (4 + 6 * done + 5) 21 _ _ _ (by omega) "
                   << pfx << "_n" << c_add << " rfl hvs hl5 (" << pfx << "_add_ok _ _ ha128)\n"
                   << "  have hm11 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_m11 << " e (4 + 6 * done + 5) 22 = .ok (Value.scalar 11, 4 + 6 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_lit " << c_m11 << " 11 e (4 + 6 * done + 5) 21 (by omega) " << pfx << "_n" << c_m11 << "\n"
                   << "  have hneq : ¬ (specS04dDegenerate done + 5 = i128Min ∧ (11 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
                   << "  unfold " << pfx << "Step\n"
                   << "  have hstep := " << pfx << "_step_alu2 " << c_step << " " << c_add << " " << c_m11 << " 4 .mod e ((4 + 6 * done) + 1) (4 + 6 * done + 5) (4 + 6 * (done + 1)) 22 _ _ _ (by omega) "
                   << pfx << "_n" << c_step << " rfl hadd hm11 (" << pfx << "_mod_ok _ _ hneq)\n"
                   << "  have heq : emod (specS04dDegenerate done + 5) 11 = specS04dDegenerate (done + 1) := by\n"
                   << "    unfold specS04dDegenerate\n"
                   << "    rw [emod_add_left_id ((done : Int) * 5) 5 11 (by decide)]\n"
                   << "    rw [show ((done : Int) * 5 + 5) = (((done + 1 : Nat) : Int) * 5) by omega]\n"
                   << "  rw [heq] at hstep; exact hstep\n\n";
            } else { // P1_CF05_EMP
                int32_t c_step = fr.ch[3];
                int32_t c_vs = org.ast.nodes[static_cast<size_t>(c_step)].ch[0];
                int32_t c_r = org.ast.nodes[static_cast<size_t>(c_step)].ch[1];
                int32_t c_vi = org.ast.nodes[static_cast<size_t>(c_r)].ch[0];
                int32_t c_pv = org.ast.nodes[static_cast<size_t>(c_r)].ch[1];
                os << "  have hcl_d := specCF05PeriodMod8_closed done\n"
                   << "  have hnt := specCF01TriSum_nonneg (done % 8)\n"
                   << "  have h2t := specCF01TriSum_two_mul (done % 8)\n"
                   << "  have hml : done % 8 < 8 := Nat.mod_lt done (by decide)\n"
                   << "  have hpr : ((done % 8 : Nat) : Int) * (((done % 8 : Nat) : Int) + 1) ≤ 7 * 8 := Int.mul_le_mul (by omega : ((done % 8 : Nat) : Int) ≤ 7) (by omega : ((done % 8 : Nat) : Int) + 1 ≤ 8) (by omega : (0 : Int) ≤ ((done % 8 : Nat) : Int) + 1) (by decide : (0 : Int) ≤ 7)\n"
                   << "  have hrm := emod_in_half_open_range ((done : Int) + 1) 8 (by decide)\n"
                   << "  have hna8 : Int.ofNat (8 : Int).natAbs = 8 := by decide\n"
                   << "  have ha128 : inI128 (specCF05PeriodMod8 done + emod ((done : Int) + 1) 8) = true :=\n"
                   << "    " << pfx << "_inI128_bounds 0 20000 (by rw [hcl_d]; omega) (by rw [hcl_d]; omega) rfl rfl\n"
                   << "  have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs << " e (4 + 6 * done + 2) 22 = .ok (Value.scalar (specCF05PeriodMod8 done), 4 + 6 * done + 3) :=\n"
                   << "    " << pfx << "_step_var " << c_vs << " 3 e (4 + 6 * done + 2) 21 (Value.scalar (specCF05PeriodMod8 done)) (by omega) hv3 hs3 " << pfx << "_n" << c_vs << "\n"
                   << "  have hvi : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vi << " e (4 + 6 * done + 4) 21 = .ok (Value.scalar ((done : Int) + 1), 4 + 6 * done + 5) :=\n"
                   << "    " << pfx << "_step_var " << c_vi << " 2 e (4 + 6 * done + 4) 20 (Value.scalar ((done : Int) + 1)) (by omega) hv2 hs2 " << pfx << "_n" << c_vi << "\n"
                   << "  have hpv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_pv << " e (4 + 6 * done + 5) 21 = .ok (Value.scalar 8, 4 + 6 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_lit " << c_pv << " 8 e (4 + 6 * done + 5) 20 (by omega) " << pfx << "_n" << c_pv << "\n"
                   << "  have hneq : ¬ ((done : Int) + 1 = i128Min ∧ (8 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
                   << "  have hr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_r << " e (4 + 6 * done + 3) 22 =\n"
                   << "      .ok (Value.scalar (emod ((done : Int) + 1) 8), 4 + 6 * (done + 1)) :=\n"
                   << "    " << pfx << "_step_alu2 " << c_r << " " << c_vi << " " << c_pv << " 4 .mod e (4 + 6 * done + 3) (4 + 6 * done + 5) (4 + 6 * (done + 1)) 21 _ _ _ (by omega) "
                   << pfx << "_n" << c_r << " rfl hvi hpv (" << pfx << "_mod_ok _ _ hneq)\n"
                   << "  unfold " << pfx << "Step\n"
                   << "  have hstep := " << pfx << "_step_alu2 " << c_step << " " << c_vs << " " << c_r << " 0 .add e ((4 + 6 * done) + 1) (4 + 6 * done + 3) (4 + 6 * (done + 1)) 22 _ _ _ (by omega) "
                   << pfx << "_n" << c_step << " rfl hvs hr (" << pfx << "_add_ok _ _ ha128)\n"
                   << "  have heq : specCF05PeriodMod8 done + emod ((done : Int) + 1) 8 = specCF05PeriodMod8 (done + 1) := rfl\n"
                   << "  rw [heq] at hstep; exact hstep\n\n";
            }
            os << "private theorem " << pfx << "_loop_inv (x n : Int) (rem done : Nat) (hdom : done + rem ≤ " << proved_domain_hi << ") :\n"
               << "    runForLoop " << pfx << "Step 2 (bindArgs [Value.scalar x] n) " << tick_bound << " rem ((done : Int) + 1)\n"
               << "      (Value.scalar (" << spec.spec_fn_name << " done)) (" << init_ticks << " + " << step_ticks << " * done) =\n"
               << "      .ok (Value.scalar (" << spec.spec_fn_name << " (done + rem)), " << init_ticks << " + " << step_ticks << " * (done + rem)) := by\n"
               << "  induction rem generalizing done with\n"
               << "  | zero => rw [Nat.add_zero]; rfl\n"
               << "  | succ m ih =>\n"
               << "    have hb0 : ¬ (" << tick_bound << " ≤ " << init_ticks << " + " << step_ticks << " * done) := by omega\n"
               << "    have hstep := " << pfx << "Step_eq x n done (by omega)\n"
               << "    have hcur : ((done : Int) + 1) + 1 = ((done + 1 : Nat) : Int) + 1 := by omega\n"
               << "    have hadj : (done + 1) + m = done + (m + 1) := by omega\n"
               << "    rw [runForLoop]; simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur]\n"
               << "    rw [ih (done + 1) (by omega), hadj]\n\n"
               << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
               << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
               << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) := by\n"
               << "  have _ := hk\n"
               << "  by_cases hk0 : k = 0\n"
               << "  · subst hk0; decide\n"
               << "  · have hc1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[0] << " (bindArgs [Value.scalar (k : Int)] 0) 1 23 = .ok (Value.scalar 1, 2) := by\n"
               << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 1) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[0] << "]\n"
               << "    have hc2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[1] << " (bindArgs [Value.scalar (k : Int)] 0) 2 23 = .ok (Value.scalar (k : Int), 3) := by\n"
               << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 2) by decide, show (0 : Nat) < 16 by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[1] << "]; rfl\n"
               << "    have hc0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[2] << " (bindArgs [Value.scalar (k : Int)] 0) 3 23 = .ok (Value.scalar 0, 4) := by\n"
               << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 3) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[2] << "]\n"
               << "    have hinv := " << pfx << "_loop_inv (k : Int) 0 k 0 (by omega)\n"
               << "    simp only [Int.natCast_zero, Nat.mul_zero, Nat.add_zero, Nat.zero_add] at hinv\n"
               << "    have hcnt : ((k : Int) - 1 + 1).toNat = k := by omega\n"
               << "    have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 = .ok (Value.scalar (" << spec.spec_fn_name << " k), " << init_ticks << " + " << step_ticks << " * k) := by\n"
               << "      rw [evalNode.eq_2]; simp only [Nat.reduceAdd, show ¬ (" << tick_bound << " ≤ 0) by decide, show ¬ ((15 : Nat) ≤ 2) by decide, ↓reduceIte, " << pfx << "_n" << org.ast.root << ", hc1, hc2, hc0, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, show ¬ ((k : Int) < 1) by omega, hcnt]\n"
               << "      exact hinv\n";
            if (spec.task_spec_id == "P1_CF01_EMP") {
                os << "    have h2m : 2 * specCF01TriSum k = (k : Int) * ((k : Int) + 1) := specCF01TriSum_two_mul k\n"
                   << "    have hnn : 0 ≤ specCF01TriSum k := specCF01TriSum_nonneg k\n"
                   << "    have hbd : (k : Int) * ((k : Int) + 1) ≤ " << proved_domain_hi << " * " << (proved_domain_hi + 1ULL) << " := Int.mul_le_mul (by omega : (k : Int) ≤ " << proved_domain_hi << ") (by omega : (k : Int) + 1 ≤ " << (proved_domain_hi + 1ULL) << ") (by omega : (0 : Int) ≤ (k : Int) + 1) (by decide : (0 : Int) ≤ " << proved_domain_hi << ")\n"
                   << "    have hs64 : inSafeI64 (specCF01TriSum k) = true := " << pfx << "_inSafeI64_bounds 0 " << (proved_domain_hi * (proved_domain_hi + 1ULL)) << " hnn (by omega) rfl rfl\n";
            } else if (spec.task_spec_id == "P1_CF02_EMP") {
                os << "    have hcl := specCF02OddSqSum_closed k\n"
                   << "    have hsq : (k : Int) * (k : Int) ≤ " << (proved_domain_hi * proved_domain_hi) << " := Int.mul_le_mul (by omega : (k : Int) ≤ " << proved_domain_hi << ") (by omega : (k : Int) ≤ " << proved_domain_hi << ") (by omega : (0 : Int) ≤ (k : Int)) (by decide : (0 : Int) ≤ " << proved_domain_hi << ")\n"
                   << "    have hnn : 0 ≤ specCF02OddSqSum k := by rw [hcl]; exact Int.mul_nonneg (by omega) (by omega)\n"
                   << "    have hs64 : inSafeI64 (specCF02OddSqSum k) = true := " << pfx << "_inSafeI64_bounds 0 " << (proved_domain_hi * proved_domain_hi) << " hnn (by rw [hcl]; exact hsq) rfl rfl\n";
            } else if (spec.task_spec_id == "P1_CF03_EMP") {
                os << "    have hcl := specCF03TeleDiff_closed k\n"
                   << "    have h1 : 1 * 1 ≤ ((k : Int) + 1) * ((k : Int) + 1) := Int.le_trans (by decide) (Int.mul_le_mul (by omega : (1 : Int) ≤ (k : Int) + 1) (by omega : (1 : Int) ≤ (k : Int) + 1) (by decide : (0 : Int) ≤ 1) (by omega : (0 : Int) ≤ (k : Int) + 1))\n"
                   << "    have hsq : ((k : Int) + 1) * ((k : Int) + 1) ≤ " << ((proved_domain_hi + 1ULL) * (proved_domain_hi + 1ULL)) << " := Int.le_trans (Int.mul_le_mul (by omega : (k : Int) + 1 ≤ " << (proved_domain_hi + 1ULL) << ") (by omega : (k : Int) + 1 ≤ " << (proved_domain_hi + 1ULL) << ") (by omega : (0 : Int) ≤ (k : Int) + 1) (by decide : (0 : Int) ≤ " << (proved_domain_hi + 1ULL) << ")) (by decide)\n"
                   << "    have hs64 : inSafeI64 (specCF03TeleDiff k) = true := " << pfx << "_inSafeI64_bounds 0 " << ((proved_domain_hi + 1ULL) * (proved_domain_hi + 1ULL)) << " (by rw [hcl]; omega) (by rw [hcl]; omega) rfl rfl\n";
            } else if (spec.task_spec_id == "P1_S04D_EMP") {
                os << "    have hrg := emod_in_half_open_range ((k : Int) * 5) 11 (by decide)\n"
                   << "    have hna11 : Int.ofNat (11 : Int).natAbs = 11 := by decide\n"
                   << "    have hs64 : inSafeI64 (specS04dDegenerate k) = true := " << pfx << "_inSafeI64_bounds 0 11 (by unfold specS04dDegenerate; omega) (by unfold specS04dDegenerate; omega) rfl rfl\n";
            } else {
                os << "    have hcl := specCF05PeriodMod8_closed k\n"
                   << "    have hnt := specCF01TriSum_nonneg (k % 8)\n"
                   << "    have h2t := specCF01TriSum_two_mul (k % 8)\n"
                   << "    have hml : k % 8 < 8 := Nat.mod_lt k (by decide)\n"
                   << "    have hpr : ((k % 8 : Nat) : Int) * (((k % 8 : Nat) : Int) + 1) ≤ 7 * 8 := Int.mul_le_mul (by omega : ((k % 8 : Nat) : Int) ≤ 7) (by omega : ((k % 8 : Nat) : Int) + 1 ≤ 8) (by omega : (0 : Int) ≤ ((k % 8 : Nat) : Int) + 1) (by decide : (0 : Int) ≤ 7)\n"
                   << "    have hs64 : inSafeI64 (specCF05PeriodMod8 k) = true := " << pfx << "_inSafeI64_bounds 0 20000 (by rw [hcl]; omega) (by rw [hcl]; omega) rfl rfl\n";
            }
            os << "    unfold evalProgram; simp only [List.take, List.map, List.length]\n"
               << "    change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " (bindArgs [Value.scalar (k : Int)] 0) 0 24 >>= _) = _\n"
               << "    rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
            return os.str();
        }
    }

    // Family 5b: Tuple(2) ForRange Fibonacci mod 10007 (`P1_CF06_EMP`)
    if (spec.task_spec_id == "P1_CF06_EMP" && org.ast.root >= 0 &&
        org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::Proj) {
        int32_t fr_idx = org.ast.nodes[static_cast<size_t>(org.ast.root)].ch[0];
        const auto& fr = org.ast.nodes[static_cast<size_t>(fr_idx)];
        int32_t c_nxt = fr.ch[3];
        int32_t c_init = fr.ch[2];
        int32_t c_l0 = org.ast.nodes[static_cast<size_t>(c_init)].ch[0];
        int32_t c_l1_init = org.ast.nodes[static_cast<size_t>(c_init)].ch[1];
        int32_t c_b_top = org.ast.nodes[static_cast<size_t>(c_nxt)].ch[0];
        int32_t c_abm = org.ast.nodes[static_cast<size_t>(c_nxt)].ch[1];
        int32_t c_ab = org.ast.nodes[static_cast<size_t>(c_abm)].ch[0];
        int32_t c_mv = org.ast.nodes[static_cast<size_t>(c_abm)].ch[1];
        int32_t c_a = org.ast.nodes[static_cast<size_t>(c_ab)].ch[0];
        int32_t c_b2 = org.ast.nodes[static_cast<size_t>(c_ab)].ch[1];
        int32_t c_vs_top = org.ast.nodes[static_cast<size_t>(c_b_top)].ch[0];
        int32_t c_vs_a = org.ast.nodes[static_cast<size_t>(c_a)].ch[0];
        int32_t c_vs_b = org.ast.nodes[static_cast<size_t>(c_b2)].ch[0];
        const uint64_t init_ticks = 7ULL;
        const uint64_t step_ticks = 11ULL;
        os << "private theorem " << pfx << "_pair_range (n : Nat) :\n"
           << "    0 ≤ (specCF06Pair n).1 ∧ (specCF06Pair n).1 < 10007 ∧ 0 ≤ (specCF06Pair n).2 ∧ (specCF06Pair n).2 < 10007 := by\n"
           << "  induction n with\n"
           << "  | zero => exact ⟨by decide, by decide, by decide, by decide⟩\n"
           << "  | succ m ih =>\n"
           << "    simp only [specCF06Pair]\n"
           << "    have hrg := emod_in_half_open_range ((specCF06Pair m).1 + (specCF06Pair m).2) 10007 (by decide)\n"
           << "    have hna : Int.ofNat (10007 : Int).natAbs = 10007 := by decide\n"
           << "    omega\n\n"
           << "private def " << pfx << "Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=\n"
           << "  evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_nxt << " e tk 22\n\n"
           << "private theorem " << pfx << "Step_eq (x n : Int) (done : Nat) (hdom : done < " << proved_domain_hi << ") :\n"
           << "    " << pfx << "Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1)\n"
           << "      (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0)) ((" << init_ticks << " + " << step_ticks << " * done) + 1) =\n"
           << "      .ok (Value.of4 2 (specCF06Pair (done + 1)).1 (specCF06Pair (done + 1)).2 0 0, " << init_ticks << " + " << step_ticks << " * (done + 1)) := by\n"
           << "  let e := setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1)\n"
           << "      (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0)\n"
           << "  have hs3 : getSlot e 3 = Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0 := rfl\n"
           << "  have hv3 : (3 : Nat) < 16 := by decide\n"
           << "  have hrg := " << pfx << "_pair_range done\n"
           << "  have ha128 : inI128 ((specCF06Pair done).1 + (specCF06Pair done).2) = true :=\n"
           << "    " << pfx << "_inI128_bounds 0 20014 (by omega) (by omega) rfl rfl\n"
           << "  have hneq : ¬ ((specCF06Pair done).1 + (specCF06Pair done).2 = i128Min ∧ (10007 : Int) = -1) := by\n"
           << "    intro hc; exact absurd hc.2 (by decide)\n"
           << "  have hb1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_b_top << " e (7 + 11 * done + 2) 21 =\n"
           << "      .ok (Value.scalar (specCF06Pair done).2, 7 + 11 * done + 4) := by\n"
           << "    have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs_top << " e (7 + 11 * done + 3) 20 =\n"
           << "        .ok (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0, 7 + 11 * done + 4) :=\n"
           << "      " << pfx << "_step_var " << c_vs_top << " 3 e (7 + 11 * done + 3) 19 (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0) (by omega) hv3 hs3 " << pfx << "_n" << c_vs_top << "\n"
           << "    exact " << pfx << "_step_proj " << c_b_top << " " << c_vs_top << " 1 e (7 + 11 * done + 2) (7 + 11 * done + 4) 20 _ (by omega) (by decide) "
           << pfx << "_n" << c_b_top << " hvs\n"
           << "  have ha : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_a << " e (7 + 11 * done + 6) 19 =\n"
           << "      .ok (Value.scalar (specCF06Pair done).1, 7 + 11 * done + 8) := by\n"
           << "    have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs_a << " e (7 + 11 * done + 7) 18 = .ok (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0, 7 + 11 * done + 8) :=\n"
           << "      " << pfx << "_step_var " << c_vs_a << " 3 e (7 + 11 * done + 7) 17 (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0) (by omega) hv3 hs3 " << pfx << "_n" << c_vs_a << "\n"
           << "    exact " << pfx << "_step_proj " << c_a << " " << c_vs_a << " 0 e (7 + 11 * done + 6) (7 + 11 * done + 8) 18 _ (by omega) (by decide) "
           << pfx << "_n" << c_a << " hvs\n"
           << "  have hb2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_b2 << " e (7 + 11 * done + 8) 19 =\n"
           << "      .ok (Value.scalar (specCF06Pair done).2, 7 + 11 * done + 10) := by\n"
           << "    have hvs : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_vs_b << " e (7 + 11 * done + 9) 18 = .ok (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0, 7 + 11 * done + 10) :=\n"
           << "      " << pfx << "_step_var " << c_vs_b << " 3 e (7 + 11 * done + 9) 17 (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0) (by omega) hv3 hs3 " << pfx << "_n" << c_vs_b << "\n"
           << "    exact " << pfx << "_step_proj " << c_b2 << " " << c_vs_b << " 1 e (7 + 11 * done + 8) (7 + 11 * done + 10) 18 _ (by omega) (by decide) "
           << pfx << "_n" << c_b2 << " hvs\n"
           << "  have hab : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ab << " e (7 + 11 * done + 5) 20 =\n"
           << "      .ok (Value.scalar ((specCF06Pair done).1 + (specCF06Pair done).2), 7 + 11 * done + 10) :=\n"
           << "    " << pfx << "_step_alu2 " << c_ab << " " << c_a << " " << c_b2 << " 0 .add e (7 + 11 * done + 5) (7 + 11 * done + 8) (7 + 11 * done + 10) 19 _ _ _ (by omega) "
           << pfx << "_n" << c_ab << " rfl ha hb2 (" << pfx << "_add_ok _ _ ha128)\n"
           << "  have hmv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_mv << " e (7 + 11 * done + 10) 20 = .ok (Value.scalar 10007, 7 + 11 * (done + 1)) :=\n"
           << "    " << pfx << "_step_lit " << c_mv << " 10007 e (7 + 11 * done + 10) 19 (by omega) " << pfx << "_n" << c_mv << "\n"
           << "  have habm : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_abm << " e (7 + 11 * done + 4) 21 =\n"
           << "      .ok (Value.scalar (emod ((specCF06Pair done).1 + (specCF06Pair done).2) 10007), 7 + 11 * (done + 1)) :=\n"
           << "    " << pfx << "_step_alu2 " << c_abm << " " << c_ab << " " << c_mv << " 4 .mod e (7 + 11 * done + 4) (7 + 11 * done + 10) (7 + 11 * (done + 1)) 20 _ _ _ (by omega) "
           << pfx << "_n" << c_abm << " rfl hab hmv (" << pfx << "_mod_ok _ _ hneq)\n"
           << "  unfold " << pfx << "Step\n"
           << "  change evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_nxt << " e (7 + 11 * done + 1) 22 = _\n"
           << "  rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_nxt << ", show ¬ (" << tick_bound << " ≤ 7 + 11 * done + 1) by omega, hb1, habm, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "  rfl\n\n"
           << "private theorem " << pfx << "_loop_inv (x n : Int) (rem done : Nat) (hdom : done + rem ≤ " << proved_domain_hi << ") :\n"
           << "    runForLoop " << pfx << "Step 2 (bindArgs [Value.scalar x] n) " << tick_bound << " rem ((done : Int) + 1)\n"
           << "      (Value.of4 2 (specCF06Pair done).1 (specCF06Pair done).2 0 0) (" << init_ticks << " + " << step_ticks << " * done) =\n"
           << "      .ok (Value.of4 2 (specCF06Pair (done + rem)).1 (specCF06Pair (done + rem)).2 0 0, " << init_ticks << " + " << step_ticks << " * (done + rem)) := by\n"
           << "  induction rem generalizing done with\n"
           << "  | zero => rw [Nat.add_zero]; rfl\n"
           << "  | succ m ih =>\n"
           << "    have hb0 : ¬ (" << tick_bound << " ≤ " << init_ticks << " + " << step_ticks << " * done) := by omega\n"
           << "    have hstep := " << pfx << "Step_eq x n done (by omega)\n"
           << "    have hcur : ((done : Int) + 1) + 1 = ((done + 1 : Nat) : Int) + 1 := by omega\n"
           << "    have hadj : (done + 1) + m = done + (m + 1) := by omega\n"
           << "    rw [runForLoop]; simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur]\n"
           << "    rw [ih (done + 1) (by omega), hadj]\n\n"
           << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (specCF06FibQuot k)) := by\n"
           << "  have _ := hk\n"
           << "  by_cases hk0 : k = 0\n"
           << "  · subst hk0; decide\n"
           << "  · let env := bindArgs [Value.scalar (k : Int)] 0\n"
           << "    have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n"
           << "    have hc1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[0] << " env 2 22 = .ok (Value.scalar 1, 3) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 2) by decide, ↓reduceIte, " << pfx << "_n" << fr.ch[0] << "]\n"
           << "    have hc2 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[1] << " env 3 22 = .ok (Value.scalar (k : Int), 4) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 3) by decide, show (0 : Nat) < 16 by decide, hs0, ↓reduceIte, " << pfx << "_n" << fr.ch[1] << "]\n"
           << "    have hc_init : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init << " env 4 22 = .ok (Value.of4 2 0 1 0 0, 7) := by\n"
           << "      have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l0 << " env 5 21 = .ok (Value.scalar 0, 6) := by\n"
           << "        rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 5) by decide, ↓reduceIte, " << pfx << "_n" << c_l0 << "]\n"
           << "      have hl1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_l1_init << " env 6 21 = .ok (Value.scalar 1, 7) := by\n"
           << "        rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 6) by decide, ↓reduceIte, " << pfx << "_n" << c_l1_init << "]\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 4) by decide, ↓reduceIte, " << pfx << "_n" << c_init << ", hl0, hl1, " << pfx << "_scalar_lane0, Bind.bind, Except.bind]; rfl\n"
           << "    have hinv := " << pfx << "_loop_inv (k : Int) 0 k 0 (by omega)\n"
           << "    simp only [Int.natCast_zero, Nat.mul_zero, Nat.add_zero, Nat.zero_add] at hinv\n"
           << "    have hcnt : ((k : Int) - 1 + 1).toNat = k := by omega\n"
           << "    have hfr : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr_idx << " env 1 23 =\n"
           << "        .ok (Value.of4 2 (specCF06Pair k).1 (specCF06Pair k).2 0 0, " << init_ticks << " + " << step_ticks << " * k) := by\n"
           << "      rw [evalNode.eq_2]; simp only [Nat.reduceAdd, show ¬ (" << tick_bound << " ≤ 1) by decide, show ¬ ((15 : Nat) ≤ 2) by decide, ↓reduceIte, " << pfx << "_n" << fr_idx << ", hc1, hc2, hc_init, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, show ¬ ((k : Int) < 1) by omega, hcnt]\n"
           << "      exact hinv\n"
           << "    have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 =\n"
           << "        .ok (Value.scalar (specCF06FibQuot k), " << init_ticks << " + " << step_ticks << " * k) := by\n"
           << "      rw [evalNode.eq_2]; simp only [show ¬ (" << tick_bound << " ≤ 0) by decide, ↓reduceIte, " << pfx << "_n" << org.ast.root << ", hfr, Bind.bind, Except.bind]; rfl\n"
           << "    have hrg := " << pfx << "_pair_range k\n"
           << "    have hs64 : inSafeI64 (specCF06FibQuot k) = true := " << pfx << "_inSafeI64_bounds 0 10007 (by unfold specCF06FibQuot; omega) (by unfold specCF06FibQuot; omega) rfl rfl\n"
           << "    unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "    change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 >>= _) = _\n"
           << "    rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 6: Period Quotient + CallOrgan Bounded Loop (`P1_S04C_OPT`)
    if (spec.task_spec_id == "P1_S04C_OPT" && org.ast.root >= 0 &&
        org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::Alu2 &&
        org.ast.nodes[static_cast<size_t>(org.ast.root)].aux == static_cast<uint8_t>(AluOp::Mod) &&
        org.ast.nodes.size() >= 18) {
        int32_t root_mod = org.ast.root;
        int32_t c_tot = org.ast.nodes[static_cast<size_t>(root_mod)].ch[0];
        int32_t c_pv_root = org.ast.nodes[static_cast<size_t>(root_mod)].ch[1];
        int32_t c_qpart = org.ast.nodes[static_cast<size_t>(c_tot)].ch[0];
        int32_t c_rems = org.ast.nodes[static_cast<size_t>(c_tot)].ch[1];
        int32_t c_cd = org.ast.nodes[static_cast<size_t>(c_qpart)].ch[0];
        int32_t c_q = org.ast.nodes[static_cast<size_t>(c_qpart)].ch[1];
        const auto& fr = org.ast.nodes[static_cast<size_t>(c_rems)];
        int32_t c_xv = org.ast.nodes[static_cast<size_t>(c_q)].ch[0];
        int32_t c_pv_q = org.ast.nodes[static_cast<size_t>(c_q)].ch[1];
        int32_t c_r = fr.ch[1];
        int32_t c_xv_r = org.ast.nodes[static_cast<size_t>(c_r)].ch[0];
        int32_t c_pv_r = org.ast.nodes[static_cast<size_t>(c_r)].ch[1];
        const auto& fr_step = org.ast.nodes[static_cast<size_t>(fr.ch[3])];
        int32_t s_add = fr_step.ch[0];
        int32_t s_pv = fr_step.ch[1];
        int32_t s_vs = org.ast.nodes[static_cast<size_t>(s_add)].ch[0];
        int32_t s_call = org.ast.nodes[static_cast<size_t>(s_add)].ch[1];
        int32_t s_denom = org.ast.nodes[static_cast<size_t>(s_call)].ch[0];
        int32_t s_vi = org.ast.nodes[static_cast<size_t>(s_denom)].ch[0];
        int32_t s_vi1 = org.ast.nodes[static_cast<size_t>(s_denom)].ch[1];
        int32_t s_vi_b = org.ast.nodes[static_cast<size_t>(s_vi1)].ch[0];
        int32_t s_l1_b = org.ast.nodes[static_cast<size_t>(s_vi1)].ch[1];

        os << "private theorem " << pfx << "_s04c_rem_loop (r : Nat) (hr : r < 11) :\n"
           << "    ∃ t', t' ≤ 700 ∧\n"
           << "      (if (r : Int) < 1 then .ok (Value.scalar 0, 13)\n"
           << "       else runForLoop (fun e tk => evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e tk 21)\n"
           << "              2 mkEmptySlots " << tick_bound << " ((r : Int) - 1 + 1).toNat 1 (Value.scalar 0) 13) =\n"
           << "        .ok (Value.scalar (specS04cRaw r), t') := by\n"
           << "  have hc : r = 0 ∨ r = 1 ∨ r = 2 ∨ r = 3 ∨ r = 4 ∨ r = 5 ∨ r = 6 ∨ r = 7 ∨ r = 8 ∨ r = 9 ∨ r = 10 := by omega\n"
           << "  rcases hc with h | h | h | h | h | h | h | h | h | h | h <;> (subst h; exact ⟨_, by decide, rfl⟩)\n\n"
           << "private theorem " << pfx << "_body_23_eq (e1 e2 : Slots16) (h2 : getSlot e1 2 = getSlot e2 2)\n"
           << "    (h3 : getSlot e1 3 = getSlot e2 3) (tk : Nat) :\n"
           << "    evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e1 tk 21 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e2 tk 21 := by\n"
           << "  have hvs (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vs << " e1 t 19 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vs << " e2 t 19 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_vs << ", h3]\n"
           << "  have hvi (d : Nat) (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi << " e1 t (d + 1) =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi << " e2 t (d + 1) := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_vi << ", h2]\n"
           << "  have hvib (d : Nat) (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi_b << " e1 t (d + 1) =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi_b << " e2 t (d + 1) := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_vi_b << ", h2]\n"
           << "  have hl1b (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_l1_b << " e1 t 16 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_l1_b << " e2 t 16 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_l1_b << "]\n"
           << "  have hvi1 (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi1 << " e1 t 17 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi1 << " e2 t 17 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_vi1 << "]\n"
           << "    by_cases hb : " << tick_bound << " ≤ t\n"
           << "    · simp only [hb, ↓reduceIte]\n"
           << "    · simp only [hb, ↓reduceIte, hvib 15 (t + 1)]; cases evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi_b << " e2 (t + 1) 16 with\n"
           << "      | error _ => rfl\n"
           << "      | ok p => simp only [Bind.bind, Except.bind, hl1b p.2]\n"
           << "  have hden (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_denom << " e1 t 18 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_denom << " e2 t 18 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_denom << "]\n"
           << "    by_cases hb : " << tick_bound << " ≤ t\n"
           << "    · simp only [hb, ↓reduceIte]\n"
           << "    · simp only [hb, ↓reduceIte, hvi 16 (t + 1)]; cases evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vi << " e2 (t + 1) 17 with\n"
           << "      | error _ => rfl\n"
           << "      | ok p => simp only [Bind.bind, Except.bind, hvi1 p.2]\n"
           << "  have hcal (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_call << " e1 t 19 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_call << " e2 t 19 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_call << "]\n"
           << "    by_cases hb : " << tick_bound << " ≤ t\n"
           << "    · simp only [hb, ↓reduceIte]\n"
           << "    · simp only [hb, ↓reduceIte]; split\n"
           << "      · rfl\n"
           << "      · simp only [hden (t + 1)]; rfl\n"
           << "  have hadd (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_add << " e1 t 20 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_add << " e2 t 20 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_add << "]\n"
           << "    by_cases hb : " << tick_bound << " ≤ t\n"
           << "    · simp only [hb, ↓reduceIte]\n"
           << "    · simp only [hb, ↓reduceIte, hvs (t + 1)]; cases evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_vs << " e2 (t + 1) 19 with\n"
           << "      | error _ => rfl\n"
           << "      | ok p => simp only [Bind.bind, Except.bind, hcal p.2]\n"
           << "  have hpv (t : Nat) : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_pv << " e1 t 20 =\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_pv << " e2 t 20 := by\n"
           << "    rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << s_pv << "]\n"
           << "    (try exact rfl)\n"
           << "  rw [evalNode.eq_2, evalNode.eq_2]; simp only [" << pfx << "_n" << fr.ch[3] << "]\n"
           << "  by_cases hb : " << tick_bound << " ≤ tk\n"
           << "  · simp only [hb, ↓reduceIte]\n"
           << "  · simp only [hb, ↓reduceIte, hadd (tk + 1)]; cases evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << s_add << " e2 (tk + 1) 20 with\n"
           << "    | error _ => rfl\n"
           << "    | ok p => simp only [Bind.bind, Except.bind, hpv p.2]\n\n"
           << "private theorem " << pfx << "_loop_swap (x : Int) (rem : Nat) (curI : Int) (vs : Value) (tk : Nat) :\n"
           << "    runForLoop (fun e t => evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e t 21)\n"
           << "      2 (bindArgs [Value.scalar x] 0) " << tick_bound << " rem curI vs tk =\n"
           << "    runForLoop (fun e t => evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " e t 21)\n"
           << "      2 mkEmptySlots " << tick_bound << " rem curI vs tk := by\n"
           << "  induction rem generalizing curI vs tk with\n"
           << "  | zero => rfl\n"
           << "  | succ m ih =>\n"
           << "    rw [runForLoop, runForLoop]\n"
           << "    by_cases hb : " << tick_bound << " ≤ tk\n"
           << "    · simp only [hb, ↓reduceIte]\n"
           << "    · simp only [hb, ↓reduceIte, Bind.bind, Except.bind]\n"
           << "      have hst : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << "\n"
           << "          (setSlot (setSlot (bindArgs [Value.scalar x] 0) 2 (Value.scalar curI)) 3 vs) (tk + 1) 21 =\n"
           << "          evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << "\n"
           << "          (setSlot (setSlot mkEmptySlots 2 (Value.scalar curI)) 3 vs) (tk + 1) 21 :=\n"
           << "        " << pfx << "_body_23_eq _ _ rfl rfl (tk + 1)\n"
           << "      rw [hst]; cases evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[3] << " (setSlot (setSlot mkEmptySlots 2 (Value.scalar curI)) 3 vs) (tk + 1) 21 with\n"
           << "      | error _ => rfl\n"
           << "      | ok p => exact ih (curI + 1) p.1 p.2\n\n"
           << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (specS04cFullPeriod k)) := by\n"
           << "  have _ := hk\n"
           << "  have hlt : k % 11 < 11 := Nat.mod_lt k (by decide)\n"
           << "  have hqd : ediv (k : Int) 11 = ((k / 11 : Nat) : Int) := (" << pfx << "_nat_ediv_emod k 11 (by decide)).1\n"
           << "  have hrm : emod (k : Int) 11 = ((k % 11 : Nat) : Int) := (" << pfx << "_nat_ediv_emod k 11 (by decide)).2\n"
           << "  have hneq1 : ¬ ((k : Int) = i128Min ∧ (11 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
           << "  let env := bindArgs [Value.scalar (k : Int)] 0\n"
           << "  have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n"
           << "  have hq : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_q << " env 4 21 = .ok (Value.scalar ((k / 11 : Nat) : Int), 7) := by\n"
           << "    have hxv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_xv << " env 5 20 = .ok (Value.scalar (k : Int), 6) :=\n"
           << "      " << pfx << "_step_var " << c_xv << " 0 env 5 19 (Value.scalar (k : Int)) (by decide) (by decide) hs0 " << pfx << "_n" << c_xv << "\n"
           << "    have hpv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_pv_q << " env 6 20 = .ok (Value.scalar 11, 7) :=\n"
           << "      " << pfx << "_step_lit " << c_pv_q << " 11 env 6 19 (by decide) " << pfx << "_n" << c_pv_q << "\n"
           << "    rw [← hqd]\n"
           << "    exact " << pfx << "_step_alu2 " << c_q << " " << c_xv << " " << c_pv_q << " 3 .div env 4 6 7 20 _ _ _ (by decide) "
           << pfx << "_n" << c_q << " rfl hxv hpv (" << pfx << "_div_ok _ _ hneq1)\n"
           << "  have hcd : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cd << " env 3 21 = .ok (Value.scalar 2, 4) :=\n"
           << "    " << pfx << "_step_lit " << c_cd << " 2 env 3 20 (by decide) " << pfx << "_n" << c_cd << "\n"
           << "  have hqp128 : inI128 (2 * ((k / 11 : Nat) : Int)) = true :=\n"
           << "    " << pfx << "_inI128_bounds 0 2000000000000 (by omega) (by omega) rfl rfl\n"
           << "  have hqp : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_qpart << " env 2 22 = .ok (Value.scalar (2 * ((k / 11 : Nat) : Int)), 7) :=\n"
           << "    " << pfx << "_step_alu2 " << c_qpart << " " << c_cd << " " << c_q << " 2 .mul env 2 4 7 21 _ _ _ (by decide) "
           << pfx << "_n" << c_qpart << " rfl hcd hq (" << pfx << "_mul_ok _ _ hqp128)\n"
           << "  have hr_node : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_r << " env 9 21 = .ok (Value.scalar ((k % 11 : Nat) : Int), 12) := by\n"
           << "    have hxv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_xv_r << " env 10 20 = .ok (Value.scalar (k : Int), 11) :=\n"
           << "      " << pfx << "_step_var " << c_xv_r << " 0 env 10 19 (Value.scalar (k : Int)) (by decide) (by decide) hs0 " << pfx << "_n" << c_xv_r << "\n"
           << "    have hpv : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_pv_r << " env 11 20 = .ok (Value.scalar 11, 12) :=\n"
           << "      " << pfx << "_step_lit " << c_pv_r << " 11 env 11 19 (by decide) " << pfx << "_n" << c_pv_r << "\n"
           << "    rw [← hrm]\n"
           << "    exact " << pfx << "_step_alu2 " << c_r << " " << c_xv_r << " " << c_pv_r << " 4 .mod env 9 11 12 20 _ _ _ (by decide) "
           << pfx << "_n" << c_r << " rfl hxv hpv (" << pfx << "_mod_ok _ _ hneq1)\n"
           << "  have hl1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[0] << " env 8 21 = .ok (Value.scalar 1, 9) :=\n"
           << "    " << pfx << "_step_lit " << fr.ch[0] << " 1 env 8 20 (by decide) " << pfx << "_n" << fr.ch[0] << "\n"
           << "  have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << fr.ch[2] << " env 12 21 = .ok (Value.scalar 0, 13) :=\n"
           << "    " << pfx << "_step_lit " << fr.ch[2] << " 0 env 12 20 (by decide) " << pfx << "_n" << fr.ch[2] << "\n"
           << "  rcases " << pfx << "_s04c_rem_loop (k % 11) hlt with ⟨t_rem, ht_rem, hloop⟩\n"
           << "  have hrem_node : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_rems << " env 7 22 = .ok (Value.scalar (specS04cRaw (k % 11)), t_rem) := by\n"
           << "    rw [evalNode.eq_2]; simp only [Nat.reduceAdd, show ¬ (" << tick_bound << " ≤ 7) by decide, show ¬ ((15 : Nat) ≤ 2) by decide, ↓reduceIte, " << pfx << "_n" << c_rems << ", hl1, hr_node, hl0, " << pfx << "_scalar_lane0, Bind.bind, Except.bind, env, " << pfx << "_loop_swap]\n"
           << "    exact hloop\n"
           << "  have hraw_rg := specS04cRaw_in_range (k % 11)\n";
        (void)s_vi_b;
        os << "  have htot128 : inI128 (2 * ((k / 11 : Nat) : Int) + specS04cRaw (k % 11)) = true :=\n"
           << "    " << pfx << "_inI128_bounds 0 2000000000020 (by omega) (by omega) rfl rfl\n"
           << "  have htot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_tot << " env 1 23 =\n"
           << "      .ok (Value.scalar (2 * ((k / 11 : Nat) : Int) + specS04cRaw (k % 11)), t_rem) :=\n"
           << "    " << pfx << "_step_alu2 " << c_tot << " " << c_qpart << " " << c_rems << " 0 .add env 1 7 t_rem 22 _ _ _ (by decide) "
           << pfx << "_n" << c_tot << " rfl hqp hrem_node (" << pfx << "_add_ok _ _ htot128)\n"
           << "  have hpv_root : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_pv_root << " env t_rem 23 = .ok (Value.scalar 11, t_rem + 1) :=\n"
           << "    " << pfx << "_step_lit " << c_pv_root << " 11 env t_rem 22 (by omega) " << pfx << "_n" << c_pv_root << "\n"
           << "  have hneq2 : ¬ (2 * ((k / 11 : Nat) : Int) + specS04cRaw (k % 11) = i128Min ∧ (11 : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n"
           << "  have hroot : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << root_mod << " env 0 24 =\n"
           << "      .ok (Value.scalar (specS04cFullPeriod k), t_rem + 1) := by\n"
           << "    rw [specS04c_period_closed k]\n"
           << "    exact " << pfx << "_step_alu2 " << root_mod << " " << c_tot << " " << c_pv_root << " 4 .mod env 0 t_rem (t_rem + 1) 23 _ _ _ (by decide) "
           << pfx << "_n" << root_mod << " rfl htot hpv_root (" << pfx << "_mod_ok _ _ hneq2)\n"
           << "  have hrg_res := emod_in_half_open_range (2 * ((k / 11 : Nat) : Int) + specS04cRaw (k % 11)) 11 (by decide)\n"
           << "  have hna11 : Int.ofNat (11 : Int).natAbs = 11 := by decide\n"
           << "  have hs64 : inSafeI64 (specS04cFullPeriod k) = true :=\n"
           << "    " << pfx << "_inSafeI64_bounds 0 11 (by rw [specS04c_period_closed k]; exact hrg_res.1) (by rw [specS04c_period_closed k]; omega) rfl rfl\n"
           << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << root_mod << " env 0 24 >>= _) = _\n"
           << "  rw [hroot]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Family 7: 2D Quotient Binary Exponentiation WhileLoop (`P1_CF06_OPT`)
    if (spec.task_spec_id == "P1_CF06_OPT" && org.ast.root >= 0 &&
        org.ast.nodes[static_cast<size_t>(org.ast.root)].op == AstOp::Proj) {
        int32_t wl_idx = org.ast.nodes[static_cast<size_t>(org.ast.root)].ch[0];
        const auto& wl = org.ast.nodes[static_cast<size_t>(wl_idx)];
        int32_t c_cond = wl.ch[0];
        int32_t c_init = wl.ch[1];
        int32_t c_step = wl.ch[2];
        int32_t c_var = wl.ch[3];
        os << "private def " << pfx << "Pack (b : Int × Int) : Int := b.1 * 10007 + b.2\n\n"
           << "private def " << pfx << "State (e : Nat) (acc b : Int × Int) : Value :=\n"
           << "  Value.of4 4 (e : Int) acc.1 acc.2 (" << pfx << "Pack b)\n\n"
           << "private def " << pfx << "FibPow (b : Int × Int) : Nat → Int × Int\n"
           << "  | 0 => (1, 0)\n"
           << "  | n + 1 => fibQuotMulMod (" << pfx << "FibPow b n) b\n\n"
           << "private theorem " << pfx << "_pair_red_r (x : Int × Int) (hx0 : 0 ≤ x.1) (hx1 : x.1 < 10007)\n"
           << "    (hy0 : 0 ≤ x.2) (hy1 : x.2 < 10007) : fibQuotMulMod x (1, 0) = x := by\n"
           << "  have hm1 : emod (x.1 * 1 + x.2 * 0) 10007 = x.1 :=\n"
           << "    emod_unique_rem _ x.1 0 10007 (by decide) hx0 hx1 (by omega)\n"
           << "  have hm2 : emod ((x.1 + x.2) * (1 + 0) - x.1 * 1) 10007 = x.2 :=\n"
           << "    emod_unique_rem _ x.2 0 10007 (by decide) hy0 hy1 (by omega)\n"
           << "  simp only [fibQuotMulMod, hm1, hm2]\n\n"
           << "private theorem " << pfx << "_pair_red_l (b : Int × Int) :\n"
           << "    fibQuotMulMod (1, 0) b = (emod b.1 10007, emod b.2 10007) := by\n"
           << "  simp only [fibQuotMulMod_eq, Int.one_mul, Int.zero_mul, Int.add_zero]\n\n"
           << "private theorem " << pfx << "_mul_mod (x y : Int × Int) :\n"
           << "    fibQuotMulMod (emod x.1 10007, emod x.2 10007) y = fibQuotMulMod x y ∧\n"
           << "    fibQuotMulMod x (emod y.1 10007, emod y.2 10007) = fibQuotMulMod x y := by\n"
           << "  simp only [fibQuotMulMod_eq]\n"
           << "  have hL1 : emod (emod x.1 10007 * y.1 + emod x.2 10007 * y.2) 10007 = emod (x.1 * y.1 + x.2 * y.2) 10007 := by\n"
           << "    rw [← emod_add_left_id _ (emod x.2 10007 * y.2) 10007 (by decide), emod_mul_left_id x.1 y.1 10007 (by decide),\n"
           << "        emod_add_left_id _ _ 10007 (by decide), ← emod_add_right_id (x.1 * y.1) (emod x.2 10007 * y.2) 10007 (by decide),\n"
           << "        emod_mul_left_id x.2 y.2 10007 (by decide), emod_add_right_id _ _ 10007 (by decide)]\n"
           << "  have hL2 : emod (emod x.1 10007 * y.2 + emod x.2 10007 * y.1 + emod x.2 10007 * y.2) 10007 =\n"
           << "      emod (x.1 * y.2 + x.2 * y.1 + x.2 * y.2) 10007 := by\n"
           << "    rw [← emod_add_left_id _ (emod x.2 10007 * y.2) 10007 (by decide),\n"
           << "        ← emod_add_left_id (emod x.1 10007 * y.2) (emod x.2 10007 * y.1) 10007 (by decide),\n"
           << "        emod_mul_left_id x.1 y.2 10007 (by decide),\n"
           << "        emod_add_left_id (x.1 * y.2) (emod x.2 10007 * y.1) 10007 (by decide),\n"
           << "        ← emod_add_right_id (x.1 * y.2) (emod x.2 10007 * y.1) 10007 (by decide),\n"
           << "        emod_mul_left_id x.2 y.1 10007 (by decide),\n"
           << "        emod_add_right_id (x.1 * y.2) (x.2 * y.1) 10007 (by decide),\n"
           << "        emod_add_left_id (x.1 * y.2 + x.2 * y.1) (emod x.2 10007 * y.2) 10007 (by decide),\n"
           << "        ← emod_add_right_id (x.1 * y.2 + x.2 * y.1) (emod x.2 10007 * y.2) 10007 (by decide),\n"
           << "        emod_mul_left_id x.2 y.2 10007 (by decide),\n"
           << "        emod_add_right_id (x.1 * y.2 + x.2 * y.1) (x.2 * y.2) 10007 (by decide)]\n"
           << "  have hR1 : emod (x.1 * emod y.1 10007 + x.2 * emod y.2 10007) 10007 = emod (x.1 * y.1 + x.2 * y.2) 10007 := by\n"
           << "    rw [← emod_add_left_id _ (x.2 * emod y.2 10007) 10007 (by decide), emod_mul_right_id x.1 y.1 10007 (by decide),\n"
           << "        emod_add_left_id _ _ 10007 (by decide), ← emod_add_right_id (x.1 * y.1) _ 10007 (by decide),\n"
           << "        emod_mul_right_id x.2 y.2 10007 (by decide), emod_add_right_id _ _ 10007 (by decide)]\n"
           << "  have hR2 : emod (x.1 * emod y.2 10007 + x.2 * emod y.1 10007 + x.2 * emod y.2 10007) 10007 =\n"
           << "      emod (x.1 * y.2 + x.2 * y.1 + x.2 * y.2) 10007 := by\n"
           << "    rw [← emod_add_left_id _ (x.2 * emod y.2 10007) 10007 (by decide),\n"
           << "        ← emod_add_left_id (x.1 * emod y.2 10007) (x.2 * emod y.1 10007) 10007 (by decide),\n"
           << "        emod_mul_right_id x.1 y.2 10007 (by decide),\n"
           << "        emod_add_left_id (x.1 * y.2) (x.2 * emod y.1 10007) 10007 (by decide),\n"
           << "        ← emod_add_right_id (x.1 * y.2) (x.2 * emod y.1 10007) 10007 (by decide),\n"
           << "        emod_mul_right_id x.2 y.1 10007 (by decide),\n"
           << "        emod_add_right_id (x.1 * y.2) (x.2 * y.1) 10007 (by decide),\n"
           << "        emod_add_left_id (x.1 * y.2 + x.2 * y.1) (x.2 * emod y.2 10007) 10007 (by decide),\n"
           << "        ← emod_add_right_id (x.1 * y.2 + x.2 * y.1) (x.2 * emod y.2 10007) 10007 (by decide),\n"
           << "        emod_mul_right_id x.2 y.2 10007 (by decide),\n"
           << "        emod_add_right_id (x.1 * y.2 + x.2 * y.1) (x.2 * y.2) 10007 (by decide)]\n"
           << "  exact ⟨Prod.ext hL1 hL2, Prod.ext hR1 hR2⟩\n\n"
           << "private theorem " << pfx << "_mul_assoc (x y z : Int × Int) :\n"
           << "    fibQuotMulMod (fibQuotMulMod x y) z = fibQuotMulMod x (fibQuotMulMod y z) := by\n"
           << "  have h1 := (" << pfx << "_mul_mod (x.1 * y.1 + x.2 * y.2, x.1 * y.2 + x.2 * y.1 + x.2 * y.2) z).1\n"
           << "  have h2 := (" << pfx << "_mul_mod x (y.1 * z.1 + y.2 * z.2, y.1 * z.2 + y.2 * z.1 + y.2 * z.2)).2\n"
           << "  have hx := fibQuotMulMod_eq x y; have hy := fibQuotMulMod_eq y z\n"
           << "  rw [hx, h1, hy, h2]; simp only [fibQuotMulMod_eq]\n"
           << "  have e1 : (x.1 * y.1 + x.2 * y.2) * z.1 + (x.1 * y.2 + x.2 * y.1 + x.2 * y.2) * z.2 =\n"
           << "      x.1 * (y.1 * z.1 + y.2 * z.2) + x.2 * (y.1 * z.2 + y.2 * z.1 + y.2 * z.2) := by\n"
           << "    simp only [Int.add_mul, Int.mul_add, Int.mul_assoc]; omega\n"
           << "  have e2 : (x.1 * y.1 + x.2 * y.2) * z.2 + (x.1 * y.2 + x.2 * y.1 + x.2 * y.2) * z.1 + (x.1 * y.2 + x.2 * y.1 + x.2 * y.2) * z.2 =\n"
           << "      x.1 * (y.1 * z.2 + y.2 * z.1 + y.2 * z.2) + x.2 * (y.1 * z.1 + y.2 * z.2) + x.2 * (y.1 * z.2 + y.2 * z.1 + y.2 * z.2) := by\n"
           << "    simp only [Int.add_mul, Int.mul_add, Int.mul_assoc]; omega\n"
           << "  rw [e1, e2]\n\n"
           << "private theorem " << pfx << "_mul_range (x y : Int × Int) :\n"
           << "    0 ≤ (fibQuotMulMod x y).1 ∧ (fibQuotMulMod x y).1 < 10007 ∧\n"
           << "    0 ≤ (fibQuotMulMod x y).2 ∧ (fibQuotMulMod x y).2 < 10007 := by\n"
           << "  simp only [fibQuotMulMod]\n"
           << "  have h1 := emod_in_half_open_range (x.1 * y.1 + x.2 * y.2) 10007 (by decide)\n"
           << "  have h2 := emod_in_half_open_range ((x.1 + x.2) * (y.1 + y.2) - x.1 * y.1) 10007 (by decide)\n"
           << "  have hna : Int.ofNat (10007 : Int).natAbs = 10007 := by decide\n"
           << "  omega\n\n"
           << "private theorem " << pfx << "_pow_add (b : Int × Int) (m n : Nat) :\n"
           << "    " << pfx << "FibPow b (m + n) = fibQuotMulMod (" << pfx << "FibPow b m) (" << pfx << "FibPow b n) := by\n"
           << "  induction n with\n"
           << "  | zero =>\n"
           << "    rw [Nat.add_zero]; simp only [" << pfx << "FibPow]\n"
           << "    cases m with\n"
           << "    | zero => simp only [" << pfx << "FibPow, fibQuotMulMod]; decide\n"
           << "    | succ m' =>\n"
           << "      simp only [" << pfx << "FibPow]\n"
           << "      have hrg := " << pfx << "_mul_range (" << pfx << "FibPow b m') b\n"
           << "      exact (" << pfx << "_pair_red_r _ hrg.1 hrg.2.1 hrg.2.2.1 hrg.2.2.2).symm\n"
           << "  | succ j ih =>\n"
           << "    rw [← Nat.add_assoc, " << pfx << "FibPow, ih, " << pfx << "FibPow, " << pfx << "_mul_assoc]\n\n"
           << "private theorem " << pfx << "_pow_twice (b : Int × Int) (n : Nat) :\n"
           << "    " << pfx << "FibPow (fibQuotMulMod b b) n = " << pfx << "FibPow b (2 * n) := by\n"
           << "  induction n with\n"
           << "  | zero => rfl\n"
           << "  | succ m ih =>\n"
           << "    have h2m : 2 * (m + 1) = 2 * m + 2 := by omega\n"
           << "    have hb2 : " << pfx << "FibPow b 2 = fibQuotMulMod b b := by\n"
           << "      simp only [" << pfx << "FibPow, " << pfx << "_pair_red_l]\n"
           << "      exact (" << pfx << "_mul_mod b b).1\n"
           << "    rw [h2m, " << pfx << "FibPow, ih, " << pfx << "_pow_add b (2 * m) 2, hb2]\n\n"
           << "private theorem " << pfx << "_fib_pair_eq (n : Nat) :\n"
           << "    specCF06Pair n = ((" << pfx << "FibPow (0, 1) n).2, emod ((" << pfx << "FibPow (0, 1) n).1 + (" << pfx << "FibPow (0, 1) n).2) 10007) := by\n"
           << "  induction n with\n"
           << "  | zero => decide\n"
           << "  | succ m ih =>\n"
           << "    simp only [specCF06Pair, ih, " << pfx << "FibPow, fibQuotMulMod_eq, Int.mul_zero, Int.mul_one, Int.zero_add, Int.add_zero]\n"
           << "    have hb : 0 ≤ (" << pfx << "FibPow (0, 1) m).2 ∧ (" << pfx << "FibPow (0, 1) m).2 < 10007 := by\n"
           << "      cases m with\n"
           << "      | zero => exact ⟨by decide, by decide⟩\n"
           << "      | succ m' => exact ⟨(" << pfx << "_mul_range _ _).2.2.1, (" << pfx << "_mul_range _ _).2.2.2⟩\n"
           << "    have hm1 : emod (" << pfx << "FibPow (0, 1) m).2 10007 = (" << pfx << "FibPow (0, 1) m).2 :=\n"
           << "      emod_unique_rem _ _ 0 10007 (by decide) hb.1 hb.2 (by omega)\n"
           << "    rw [hm1]\n\n";
        os << "private theorem " << pfx << "_unpack_pack (b : Int × Int) (_hb0 : 0 ≤ b.1) (_hb1 : b.1 < 10007)\n"
           << "    (hc0 : 0 ≤ b.2) (hc1 : b.2 < 10007) :\n"
           << "    ediv (" << pfx << "Pack b) 10007 = b.1 ∧ emod (" << pfx << "Pack b) 10007 = b.2 := by\n"
           << "  have hm : emod (" << pfx << "Pack b) 10007 = b.2 :=\n"
           << "    emod_unique_rem _ b.2 b.1 10007 (by decide) hc0 hc1 (by unfold " << pfx << "Pack; rfl)\n"
           << "  refine ⟨?_, hm⟩\n"
           << "  have hid := ediv_emod_identity (" << pfx << "Pack b) 10007 (by decide)\n"
           << "  rw [hm] at hid\n"
           << "  generalize ediv (" << pfx << "Pack b) 10007 = q at hid ⊢\n"
           << "  unfold " << pfx << "Pack at hid\n"
           << "  omega\n\n";

        // Now let's emit the exact step evaluation lemma for `c_step` (`Let 4 b0 (Let 5 b1 ntup)`)
        // Wait: inside step, we can prove `evalNode ... c_step (setSlot env 2 (State e acc b)) tk 22` by naming the subnodes dynamically!
        // Let's inspect `c_step`: Let(4, b0, Let(5, b1, ntup)), where ntup = Tuple(4, {ne, na0, na1, nbp}).
        int32_t c_let4 = c_step;
        int32_t c_b0 = org.ast.nodes[static_cast<size_t>(c_let4)].ch[0];
        int32_t c_let5 = org.ast.nodes[static_cast<size_t>(c_let4)].ch[1];
        int32_t c_b1 = org.ast.nodes[static_cast<size_t>(c_let5)].ch[0];
        int32_t c_ntup = org.ast.nodes[static_cast<size_t>(c_let5)].ch[1];
        int32_t c_ne = org.ast.nodes[static_cast<size_t>(c_ntup)].ch[0];
        int32_t c_na0 = org.ast.nodes[static_cast<size_t>(c_ntup)].ch[1];
        int32_t c_na1 = org.ast.nodes[static_cast<size_t>(c_ntup)].ch[2];
        int32_t c_nbp = org.ast.nodes[static_cast<size_t>(c_ntup)].ch[3];
        int32_t c_init_v0 = org.ast.nodes[static_cast<size_t>(c_init)].ch[0];
        int32_t c_init_l1a = org.ast.nodes[static_cast<size_t>(c_init)].ch[1];
        int32_t c_init_l0 = org.ast.nodes[static_cast<size_t>(c_init)].ch[2];
        int32_t c_init_l1b = org.ast.nodes[static_cast<size_t>(c_init)].ch[3];
        int32_t c_cond_l0 = org.ast.nodes[static_cast<size_t>(c_cond)].ch[0];
        int32_t c_cond_ce = org.ast.nodes[static_cast<size_t>(c_cond)].ch[1];
        int32_t c_ce_ws = org.ast.nodes[static_cast<size_t>(c_var)].ch[0];

        // Recursive symbolic-tick straight-line evaluator for e0/e1/e2 expressions over {Lit, Var(2,4,5), Proj, Alu2}
        struct SymRes {
            std::string expr;
            std::string fact;
            std::string tk_out;
            std::string lo_fact;
            std::string hi_fact;
            __int128    lo{0};
            __int128    hi{0};
            bool        exact_const{false};
        };
        uint32_t sym_seq = 0;
        std::function<SymRes(std::ostringstream&, int32_t, const std::string&, uint32_t, const std::string&, const std::string&)> emit_sym;
        emit_sym = [&](std::ostringstream& sb, int32_t nidx, const std::string& tk_in, uint32_t dep,
                       const std::string& env_nm, const std::string& ind) -> SymRes {
            const auto& nd = org.ast.nodes[static_cast<size_t>(nidx)];
            const std::string fn = pfx + "_w" + std::to_string(sym_seq++);
            if (nd.op == AstOp::Lit) {
                std::string le = "(" + std::to_string(nd.lit_val) + " : Int)";
                std::string to = "(" + tk_in + " + 1)";
                const std::string blo = fn + "_lo";
                const std::string bhi = fn + "_hi";
                sb << ind << "have " << blo << " : " << le << " ≤ " << le << " := Int.le_refl " << le << "\n"
                   << ind << "have " << bhi << " : " << le << " ≤ " << le << " := Int.le_refl " << le << "\n"
                   << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << to << ") :=\n"
                   << ind << "  " << pfx << "_step_lit " << nidx << " " << le << " " << env_nm << " " << tk_in << " " << (dep - 1) << " (by omega) " << pfx << "_n" << nidx << "\n";
                return {le, fn, to, blo, bhi, nd.lit_val, nd.lit_val, true};
            }
            if (nd.op == AstOp::Var) {
                std::string vs = (nd.aux == 2) ? ("(" + pfx + "State e acc b)")
                                 : (nd.aux == 4) ? "(Value.scalar b.1)"
                                                 : "(Value.scalar b.2)";
                std::string hs = env_nm + "_" + std::to_string(static_cast<unsigned>(nd.aux));
                std::string to = "(" + tk_in + " + 1)";
                sb << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (" << vs << ", " << to << ") :=\n"
                   << ind << "  " << pfx << "_step_var " << nidx << " " << static_cast<unsigned>(nd.aux) << " " << env_nm << " " << tk_in << " " << (dep - 1)
                   << " " << vs << " (by omega) (by decide) " << hs << " " << pfx << "_n" << nidx << "\n";
                if (nd.aux == 4) {
                    const std::string blo = fn + "_lo";
                    const std::string bhi = fn + "_hi";
                    sb << ind << "have " << blo << " : 0 ≤ b.1 := hc0\n"
                       << ind << "have " << bhi << " : b.1 ≤ 10006 := by omega\n";
                    return {"b.1", fn, to, blo, bhi, 0, 10006, false};
                }
                if (nd.aux == 5) {
                    const std::string blo = fn + "_lo";
                    const std::string bhi = fn + "_hi";
                    sb << ind << "have " << blo << " : 0 ≤ b.2 := hd0\n"
                       << ind << "have " << bhi << " : b.2 ≤ 10006 := by omega\n";
                    return {"b.2", fn, to, blo, bhi, 0, 10006, false};
                }
                return {"", fn, to, "", "", 0, 0, false};
            }
            if (nd.op == AstOp::Proj) {
                auto ch = emit_sym(sb, nd.ch[0], "(" + tk_in + " + 1)", dep - 1, env_nm, ind);
                std::string le = (nd.aux == 0) ? "(e : Int)"
                                 : (nd.aux == 1) ? "acc.1"
                                 : (nd.aux == 2) ? "acc.2"
                                                 : ("(" + pfx + "Pack b)");
                __int128 lo_v = 0;
                __int128 hi_v = (nd.aux == 0) ? static_cast<__int128>(proved_domain_hi)
                                : (nd.aux <= 2) ? 10006 : (10006LL * 10007LL + 10006LL);
                sb << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                   << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << ch.tk_out << ") :=\n"
                   << ind << "  " << pfx << "_step_proj " << nidx << " " << nd.ch[0] << " " << static_cast<unsigned>(nd.aux) << " "
                   << env_nm << " " << tk_in << " " << ch.tk_out << " " << (dep - 1) << " (" << pfx << "State e acc b) (by omega) (by decide) "
                   << pfx << "_n" << nidx << " " << ch.fact << "\n";
                const std::string blo = fn + "_lo";
                const std::string bhi = fn + "_hi";
                if (nd.aux == 0) {
                    sb << ind << "have " << blo << " : 0 ≤ (e : Int) := Int.natCast_nonneg e\n"
                       << ind << "have " << bhi << " : (e : Int) ≤ " << lean_tpl_detail::i128_to_str(hi_v) << " := by omega\n";
                    return {le, fn, ch.tk_out, blo, bhi, lo_v, hi_v, false};
                }
                if (nd.aux == 1) {
                    sb << ind << "have " << blo << " : 0 ≤ acc.1 := ha0\n"
                       << ind << "have " << bhi << " : acc.1 ≤ 10006 := by omega\n";
                    return {le, fn, ch.tk_out, blo, bhi, lo_v, hi_v, false};
                }
                if (nd.aux == 2) {
                    sb << ind << "have " << blo << " : 0 ≤ acc.2 := hb0\n"
                       << ind << "have " << bhi << " : acc.2 ≤ 10006 := by omega\n";
                    return {le, fn, ch.tk_out, blo, bhi, lo_v, hi_v, false};
                }
                return {le, fn, ch.tk_out, "hpack_lo", "hpack_hi", lo_v, hi_v, false};
            }
            if (nd.op == AstOp::Alu2) {
                auto c0 = emit_sym(sb, nd.ch[0], "(" + tk_in + " + 1)", dep - 1, env_nm, ind);
                auto c1 = emit_sym(sb, nd.ch[1], c0.tk_out, dep - 1, env_nm, ind);
                AluOp aop = static_cast<AluOp>(nd.aux);
                const std::string blo = fn + "_lo";
                const std::string bhi = fn + "_hi";
                const std::string bi = fn + "_i128";
                if (aop == AluOp::Add || aop == AluOp::Sub) {
                    const bool is_add = (aop == AluOp::Add);
                    __int128 lo_v = is_add ? (c0.lo + c1.lo) : (c0.lo - c1.hi);
                    __int128 hi_v = is_add ? (c0.hi + c1.hi) : (c0.hi - c1.lo);
                    std::string le = "(" + c0.expr + (is_add ? " + " : " - ") + c1.expr + ")";
                    std::string lo_arg = (lo_v < 0) ? ("(" + lean_tpl_detail::i128_to_str(lo_v) + ")") : lean_tpl_detail::i128_to_str(lo_v);
                    std::string hi_arg = (hi_v < 0) ? ("(" + lean_tpl_detail::i128_to_str(hi_v) + ")") : lean_tpl_detail::i128_to_str(hi_v);
                    sb << ind << "have " << blo << " : " << lean_tpl_detail::i128_to_str(lo_v) << " ≤ " << le << " := by\n"
                       << ind << "  have _ := " << c0.lo_fact << "; have _ := " << (is_add ? c1.lo_fact : c1.hi_fact) << "; omega\n"
                       << ind << "have " << bhi << " : " << le << " ≤ " << lean_tpl_detail::i128_to_str(hi_v) << " := by\n"
                       << ind << "  have _ := " << c0.hi_fact << "; have _ := " << (is_add ? c1.hi_fact : c1.lo_fact) << "; omega\n"
                       << ind << "have " << bi << " : inI128 " << le << " = true := " << pfx << "_inI128_bounds "
                       << lo_arg << " " << hi_arg << " " << blo << " " << bhi << " rfl rfl\n"
                       << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                       << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << c1.tk_out << ") :=\n"
                       << ind << "  " << pfx << "_step_alu2 " << nidx << " " << nd.ch[0] << " " << nd.ch[1] << " " << (is_add ? 0 : 1) << " " << (is_add ? ".add" : ".sub")
                       << " " << env_nm << " " << tk_in << " " << c0.tk_out << " " << c1.tk_out << " " << (dep - 1) << " _ _ _ (by omega) "
                       << pfx << "_n" << nidx << " rfl " << c0.fact << " " << c1.fact << " (" << pfx << (is_add ? "_add_ok _ _ " : "_sub_ok _ _ ") << bi << ")\n";
                    return {le, fn, c1.tk_out, blo, bhi, lo_v, hi_v, false};
                }
                if (aop == AluOp::Mul) {
                    __int128 hi_v = c0.hi * c1.hi;
                    std::string le = "(" + c0.expr + " * " + c1.expr + ")";
                    sb << ind << "have " << blo << " : 0 ≤ " << le << " := Int.mul_nonneg (by have _ := " << c0.lo_fact << "; omega) (by have _ := " << c1.lo_fact << "; omega)\n"
                       << ind << "have " << bhi << " : " << le << " ≤ " << lean_tpl_detail::i128_to_str(hi_v) << " := by\n"
                       << ind << "  have hc0_hi : " << c0.expr << " ≤ " << lean_tpl_detail::i128_to_str(c0.hi) << " := " << c0.hi_fact << "\n"
                       << ind << "  have hc1_hi : " << c1.expr << " ≤ " << lean_tpl_detail::i128_to_str(c1.hi) << " := " << c1.hi_fact << "\n"
                       << ind << "  have hc1_lo : 0 ≤ " << c1.expr << " := by have _ := " << c1.lo_fact << "; omega\n"
                       << ind << "  have hmp := Int.mul_le_mul hc0_hi hc1_hi hc1_lo (by decide : (0 : Int) ≤ " << lean_tpl_detail::i128_to_str(c0.hi) << ")\n"
                       << ind << "  exact Int.le_trans hmp (by decide : (" << lean_tpl_detail::i128_to_str(c0.hi) << " : Int) * " << lean_tpl_detail::i128_to_str(c1.hi) << " ≤ " << lean_tpl_detail::i128_to_str(hi_v) << ")\n"
                       << ind << "have " << bi << " : inI128 " << le << " = true := " << pfx << "_inI128_bounds 0 "
                       << lean_tpl_detail::i128_to_str(hi_v) << " " << blo << " " << bhi << " rfl rfl\n"
                       << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                       << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << c1.tk_out << ") :=\n"
                       << ind << "  " << pfx << "_step_alu2 " << nidx << " " << nd.ch[0] << " " << nd.ch[1] << " 2 .mul "
                       << env_nm << " " << tk_in << " " << c0.tk_out << " " << c1.tk_out << " " << (dep - 1) << " _ _ _ (by omega) "
                       << pfx << "_n" << nidx << " rfl " << c0.fact << " " << c1.fact << " (" << pfx << "_mul_ok _ _ " << bi << ")\n";
                    return {le, fn, c1.tk_out, blo, bhi, 0, hi_v, false};
                }
                if (aop == AluOp::Div || aop == AluOp::Mod) {
                    const bool is_div = (aop == AluOp::Div);
                    const std::string op_ok = is_div ? (pfx + "_div_ok") : (pfx + "_mod_ok");
                    const std::string aop_s = is_div ? ".div" : ".mod";
                    const unsigned aux_n = is_div ? 3u : 4u;
                    const std::string bneq = fn + "_neq";
                    sb << ind << "have " << bneq << " : ¬ (" << c0.expr << " = i128Min ∧ (" << c1.expr << " : Int) = -1) := by intro hc; exact absurd hc.2 (by decide)\n";
                    if (c0.expr == "(e : Int)" && (c1.expr == "2" || c1.expr == "(2 : Int)")) {
                        std::string le = is_div ? "((e / 2 : Nat) : Int)" : "((e % 2 : Nat) : Int)";
                        __int128 hi_v = is_div ? (static_cast<__int128>(proved_domain_hi) / 2) : 1;
                        sb << ind << "have " << blo << " : 0 ≤ " << le << " := Int.natCast_nonneg _\n"
                           << ind << "have " << bhi << " : " << le << " ≤ " << lean_tpl_detail::i128_to_str(hi_v) << " := by omega\n"
                           << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                           << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << c1.tk_out << ") := by\n"
                           << ind << "  rw [← (" << pfx << "_nat_ediv_emod e 2 (by decide))." << (is_div ? "1" : "2") << "]\n"
                           << ind << "  exact " << pfx << "_step_alu2 " << nidx << " " << nd.ch[0] << " " << nd.ch[1] << " " << aux_n << " " << aop_s << " "
                           << env_nm << " " << tk_in << " " << c0.tk_out << " " << c1.tk_out << " " << (dep - 1) << " _ _ _ (by omega) "
                           << pfx << "_n" << nidx << " rfl " << c0.fact << " " << c1.fact << " (" << op_ok << " _ _ " << bneq << ")\n";
                        return {le, fn, c1.tk_out, blo, bhi, 0, hi_v, false};
                    }
                    if (c0.expr == ("(" + pfx + "Pack b)") && (c1.expr == "10007" || c1.expr == "(10007 : Int)")) {
                        std::string le = is_div ? "b.1" : "b.2";
                        sb << ind << "have " << blo << " : 0 ≤ " << le << " := " << (is_div ? "hc0" : "hd0") << "\n"
                           << ind << "have " << bhi << " : " << le << " ≤ 10006 := by omega\n"
                           << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                           << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << c1.tk_out << ") := by\n"
                           << ind << "  rw [← hun." << (is_div ? "1" : "2") << "]\n"
                           << ind << "  exact " << pfx << "_step_alu2 " << nidx << " " << nd.ch[0] << " " << nd.ch[1] << " " << aux_n << " " << aop_s << " "
                           << env_nm << " " << tk_in << " " << c0.tk_out << " " << c1.tk_out << " " << (dep - 1) << " _ _ _ (by omega) "
                           << pfx << "_n" << nidx << " rfl " << c0.fact << " " << c1.fact << " (" << op_ok << " _ _ " << bneq << ")\n";
                        return {le, fn, c1.tk_out, blo, bhi, 0, 10006, false};
                    }
                    std::string le = "(emod " + c0.expr + " 10007)";
                    sb << ind << "have " << blo << " : 0 ≤ " << le << " := (emod_in_half_open_range _ 10007 (by decide)).1\n"
                       << ind << "have " << bhi << " : " << le << " ≤ 10006 := by\n"
                       << ind << "  have hrg := emod_in_half_open_range " << c0.expr << " 10007 (by decide)\n"
                       << ind << "  have hna : Int.ofNat (10007 : Int).natAbs = 10007 := by decide\n"
                       << ind << "  omega\n"
                       << ind << "have " << fn << " : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " "
                       << nidx << " " << env_nm << " " << tk_in << " " << dep << " = .ok (Value.scalar " << le << ", " << c1.tk_out << ") :=\n"
                       << ind << "  " << pfx << "_step_alu2 " << nidx << " " << nd.ch[0] << " " << nd.ch[1] << " " << aux_n << " " << aop_s << " "
                       << env_nm << " " << tk_in << " " << c0.tk_out << " " << c1.tk_out << " " << (dep - 1) << " _ _ _ (by omega) "
                       << pfx << "_n" << nidx << " rfl " << c0.fact << " " << c1.fact << " (" << op_ok << " _ _ " << bneq << ")\n";
                    return {le, fn, c1.tk_out, blo, bhi, 0, 10006, false};
                }
            }
            return {};
        };

        os << "private theorem " << pfx << "_while_step (x n : Int) (e : Nat) (he_pos : 0 < e) (he_max : e ≤ " << proved_domain_hi << ")\n"
           << "    (acc b : Int × Int) (ha0 : 0 ≤ acc.1) (ha1 : acc.1 < 10007) (hb0 : 0 ≤ acc.2) (hb1 : acc.2 < 10007)\n"
           << "    (hc0 : 0 ≤ b.1) (hc1 : b.1 < 10007) (hd0 : 0 ≤ b.2) (hd1 : b.2 < 10007)\n"
           << "    (tk : Nat) (htk : tk + 87 ≤ " << tick_bound << ") :\n"
           << "    ∃ t', t' ≤ tk + 87 ∧\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_step << "\n"
           << "        (setSlot (bindArgs [Value.scalar x] n) 2 (" << pfx << "State e acc b)) tk 22 =\n"
           << "        .ok (" << pfx << "State (e / 2) (if e % 2 = 1 then fibQuotMulMod acc b else acc) (fibQuotMulMod b b), t') := by\n"
           << "  let e0 := setSlot (bindArgs [Value.scalar x] n) 2 (" << pfx << "State e acc b)\n"
           << "  let e1 := setSlot e0 4 (Value.scalar b.1)\n"
           << "  let e2 := setSlot e1 5 (Value.scalar b.2)\n"
           << "  have e0_2 : getSlot e0 2 = " << pfx << "State e acc b := rfl\n"
           << "  have e1_2 : getSlot e1 2 = " << pfx << "State e acc b := rfl\n"
           << "  have e1_4 : getSlot e1 4 = Value.scalar b.1 := rfl\n"
           << "  have e2_2 : getSlot e2 2 = " << pfx << "State e acc b := rfl\n"
           << "  have e2_4 : getSlot e2 4 = Value.scalar b.1 := rfl\n"
           << "  have e2_5 : getSlot e2 5 = Value.scalar b.2 := rfl\n"
           << "  have hun := " << pfx << "_unpack_pack b hc0 hc1 hd0 hd1\n"
           << "  have hpack_lo : 0 ≤ " << pfx << "Pack b := by unfold " << pfx << "Pack; omega\n"
           << "  have hpack_hi : " << pfx << "Pack b ≤ 10006 * 10007 + 10006 := by unfold " << pfx << "Pack; omega\n";
        auto rb0 = emit_sym(os, c_b0, "(tk + 1)", 21u, "e0", "  ");
        auto rb1 = emit_sym(os, c_b1, "(" + rb0.tk_out + " + 1)", 20u, "e1", "  ");
        std::string tk_tup_in = rb1.tk_out;
        auto r_ne = emit_sym(os, c_ne, "(" + tk_tup_in + " + 1)", 19u, "e2", "  ");

        // Handle c_na0 (`Select(odd, as0, cur_a0)`) with branch helper
        const auto& na0_nd = org.ast.nodes[static_cast<size_t>(c_na0)];
        const auto& na1_nd = org.ast.nodes[static_cast<size_t>(c_na1)];
        auto r_odd0 = emit_sym(os, na0_nd.ch[0], "(" + r_ne.tk_out + " + 1)", 18u, "e2", "  ");
        os << "  have hna0_ex : ∃ t_na0, t_na0 ≤ tk + 41 ∧\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_na0 << " e2 " << r_ne.tk_out << " 19 =\n"
           << "        .ok (Value.scalar (if e % 2 = 1 then (fibQuotMulMod acc b).1 else acc.1), t_na0) := by\n"
           << "    by_cases hpar : e % 2 = 1\n"
           << "    ·\n";
        auto r_as0 = emit_sym(os, na0_nd.ch[1], r_odd0.tk_out, 18u, "e2", "      ");
        os << "      refine ⟨" << r_as0.tk_out << ", by omega, ?_⟩\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_na0 << ", show ¬ (" << tick_bound << " ≤ " << r_ne.tk_out
           << ") by omega, " << r_odd0.fact << ", " << pfx << "_scalar_lane0, Bind.bind, Except.bind, ↓reduceIte, hpar]\n"
           << "      exact " << r_as0.fact << "\n"
           << "    · have hez : ¬ (((e % 2 : Nat) : Int) ≠ 0) := by omega\n";
        auto r_ca0 = emit_sym(os, na0_nd.ch[2], r_odd0.tk_out, 18u, "e2", "      ");
        os << "      refine ⟨" << r_ca0.tk_out << ", by omega, ?_⟩\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_na0 << ", show ¬ (" << tick_bound << " ≤ " << r_ne.tk_out
           << ") by omega, " << r_odd0.fact << ", " << pfx << "_scalar_lane0, hez, Bind.bind, Except.bind, ↓reduceIte, hpar]\n"
           << "      exact " << r_ca0.fact << "\n"
           << "  rcases hna0_ex with ⟨t_na0, ht_na0, hna0⟩\n";

        auto r_odd1 = emit_sym(os, na1_nd.ch[0], "(t_na0 + 1)", 18u, "e2", "  ");
        os << "  have hna1_ex : ∃ t_na1, t_na1 ≤ tk + 62 ∧\n"
           << "      evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_na1 << " e2 t_na0 19 =\n"
           << "        .ok (Value.scalar (if e % 2 = 1 then (fibQuotMulMod acc b).2 else acc.2), t_na1) := by\n"
           << "    by_cases hpar : e % 2 = 1\n"
           << "    ·\n";
        auto r_as1 = emit_sym(os, na1_nd.ch[1], r_odd1.tk_out, 18u, "e2", "      ");
        os << "      refine ⟨" << r_as1.tk_out << ", by omega, ?_⟩\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_na1 << ", show ¬ (" << tick_bound
           << " ≤ t_na0) by omega, " << r_odd1.fact << ", " << pfx << "_scalar_lane0, Bind.bind, Except.bind, ↓reduceIte, hpar]\n"
           << "      exact " << r_as1.fact << "\n"
           << "    · have hez : ¬ (((e % 2 : Nat) : Int) ≠ 0) := by omega\n";
        auto r_ca1 = emit_sym(os, na1_nd.ch[2], r_odd1.tk_out, 18u, "e2", "      ");
        os << "      refine ⟨" << r_ca1.tk_out << ", by omega, ?_⟩\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_na1 << ", show ¬ (" << tick_bound
           << " ≤ t_na0) by omega, " << r_odd1.fact << ", " << pfx << "_scalar_lane0, hez, Bind.bind, Except.bind, ↓reduceIte, hpar]\n"
           << "      exact " << r_ca1.fact << "\n"
           << "  rcases hna1_ex with ⟨t_na1, ht_na1, hna1⟩\n";

        auto r_nbp = emit_sym(os, c_nbp, "t_na1", 19u, "e2", "  ");
        os << "  have hntup : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ntup << " e2 " << tk_tup_in << " 20 =\n"
           << "      .ok (" << pfx << "State (e / 2) (if e % 2 = 1 then fibQuotMulMod acc b else acc) (fibQuotMulMod b b), " << r_nbp.tk_out << ") := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ntup << ", show ¬ (" << tick_bound << " ≤ " << tk_tup_in
           << ") by omega, " << r_ne.fact << ", hna0, hna1, " << r_nbp.fact << ", " << pfx << "_scalar_lane0, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "    by_cases hpar : e % 2 = 1 <;> (simp only [hpar, ↓reduceIte, " << pfx << "State, " << pfx << "Pack, fibQuotMulMod, Value.of4]; rfl)\n"
           << "  have hlet5 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_let5 << " e1 " << rb0.tk_out << " 21 =\n"
           << "      .ok (" << pfx << "State (e / 2) (if e % 2 = 1 then fibQuotMulMod acc b else acc) (fibQuotMulMod b b), " << r_nbp.tk_out << ") :=\n"
           << "    " << pfx << "_step_let " << c_let5 << " " << c_b1 << " " << c_ntup << " 5 e1 " << rb0.tk_out << " " << rb1.tk_out << " " << r_nbp.tk_out
           << " 20 _ _ (by omega) (by decide) " << pfx << "_n" << c_let5 << " " << rb1.fact << " hntup\n"
           << "  refine ⟨" << r_nbp.tk_out << ", by omega, ?_⟩\n"
           << "  exact " << pfx << "_step_let " << c_let4 << " " << c_b0 << " " << c_let5 << " 4 e0 tk " << rb0.tk_out << " " << r_nbp.tk_out
           << " 21 _ _ (by omega) (by decide) " << pfx << "_n" << c_let4 << " " << rb0.fact << " hlet5\n\n";

        os << "private theorem " << pfx << "_while_inv (x n : Int) (lg : Nat) :\n"
           << "    ∀ (e : Nat), e < 2 ^ lg → e ≤ " << proved_domain_hi << " →\n"
           << "      ∀ (acc b : Int × Int), 0 ≤ acc.1 → acc.1 < 10007 → 0 ≤ acc.2 → acc.2 < 10007 →\n"
           << "      0 ≤ b.1 → b.1 < 10007 → 0 ≤ b.2 → b.2 < 10007 →\n"
           << "      ∀ (rem tk : Nat), lg + 1 ≤ rem → tk + 96 * (lg + 1) ≤ " << tick_bound << " →\n"
           << "    ∃ bf t', t' ≤ " << tick_bound << " ∧\n"
           << "      runWhileLoop (fun idx env' t => evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " idx env' t 22)\n"
           << "        2 " << c_cond << " " << c_step << " " << c_var << " true (bindArgs [Value.scalar x] n) " << tick_bound
           << " rem (" << pfx << "State e acc b) tk =\n"
           << "        .ok (" << pfx << "State 0 (fibQuotMulMod acc (" << pfx << "FibPow b e)) bf, t') := by\n"
           << "  induction lg with\n"
           << "  | zero =>\n"
           << "    intro e he_lt he_max acc b ha0 ha1 hb0 hb1 hc0 hc1 hd0 hd1 rem tk hrem htk\n"
           << "    have he0 : e = 0 := by omega\n"
           << "    subst he0\n"
           << "    obtain ⟨r', hr'⟩ := Nat.exists_eq_succ_of_ne_zero (by omega : rem ≠ 0)\n"
           << "    subst hr'\n"
           << "    let e0 := setSlot (bindArgs [Value.scalar x] n) 2 (" << pfx << "State 0 acc b)\n"
           << "    have e0_2 : getSlot e0 2 = " << pfx << "State 0 acc b := rfl\n"
           << "    have hcond0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond << " e0 (tk + 1) 22 = .ok (Value.scalar 0, tk + 5) := by\n"
           << "      have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_l0 << " e0 (tk + 2) 21 = .ok (Value.scalar 0, tk + 3) := by\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_l0 << ", show ¬ (" << tick_bound << " ≤ tk + 2) by omega, ↓reduceIte]\n"
           << "      have hws : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ce_ws << " e0 (tk + 4) 20 = .ok (" << pfx << "State 0 acc b, tk + 5) := by\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ce_ws << ", show ¬ (" << tick_bound << " ≤ tk + 4) by omega, show (2 : Nat) < 16 by decide, e0_2, ↓reduceIte]\n"
           << "      have hce : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_ce << " e0 (tk + 3) 21 = .ok (Value.scalar 0, tk + 5) := by\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_ce << ", show ¬ (" << tick_bound << " ≤ tk + 3) by omega, hws, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond << ", show ¬ (" << tick_bound << " ≤ tk + 1) by omega, aluOfNat, hl0, hce, " << pfx << "_scalar_lane0, evalAlu2, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "    refine ⟨b, tk + 5, by omega, ?_⟩\n"
           << "    rw [runWhileLoop]; simp only [show ¬ (" << tick_bound << " ≤ tk) by omega, ↓reduceIte, e0, hcond0, Bind.bind, Except.bind, " << pfx << "_scalar_lane0]\n"
           << "    rw [" << pfx << "FibPow, " << pfx << "_pair_red_r acc ha0 ha1 hb0 hb1]\n"
           << "  | succ l ih =>\n"
           << "    intro e he_lt he_max acc b ha0 ha1 hb0 hb1 hc0 hc1 hd0 hd1 rem tk hrem htk\n"
           << "    obtain ⟨r', hr'⟩ := Nat.exists_eq_succ_of_ne_zero (by omega : rem ≠ 0)\n"
           << "    subst hr'\n"
           << "    let e0 := setSlot (bindArgs [Value.scalar x] n) 2 (" << pfx << "State e acc b)\n"
           << "    have e0_2 : getSlot e0 2 = " << pfx << "State e acc b := rfl\n"
           << "    by_cases he0 : e = 0\n"
           << "    · subst he0\n"
           << "      have hcond0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond << " e0 (tk + 1) 22 = .ok (Value.scalar 0, tk + 5) := by\n"
           << "        have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_l0 << " e0 (tk + 2) 21 = .ok (Value.scalar 0, tk + 3) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_l0 << ", show ¬ (" << tick_bound << " ≤ tk + 2) by omega, ↓reduceIte]\n"
           << "        have hws : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ce_ws << " e0 (tk + 4) 20 = .ok (" << pfx << "State 0 acc b, tk + 5) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ce_ws << ", show ¬ (" << tick_bound << " ≤ tk + 4) by omega, show (2 : Nat) < 16 by decide, e0_2, ↓reduceIte]\n"
           << "        have hce : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_ce << " e0 (tk + 3) 21 = .ok (Value.scalar 0, tk + 5) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_ce << ", show ¬ (" << tick_bound << " ≤ tk + 3) by omega, hws, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond << ", show ¬ (" << tick_bound << " ≤ tk + 1) by omega, aluOfNat, hl0, hce, " << pfx << "_scalar_lane0, evalAlu2, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "      refine ⟨b, tk + 5, by omega, ?_⟩\n"
           << "      rw [runWhileLoop]; simp only [show ¬ (" << tick_bound << " ≤ tk) by omega, ↓reduceIte, e0, hcond0, Bind.bind, Except.bind, " << pfx << "_scalar_lane0]\n"
           << "      rw [" << pfx << "FibPow, " << pfx << "_pair_red_r acc ha0 ha1 hb0 hb1]\n"
           << "    · have he_pos : 0 < e := Nat.pos_of_ne_zero he0\n"
           << "      have hcond1 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond << " e0 (tk + 1) 22 = .ok (Value.scalar 1, tk + 5) := by\n"
           << "        have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_l0 << " e0 (tk + 2) 21 = .ok (Value.scalar 0, tk + 3) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_l0 << ", show ¬ (" << tick_bound << " ≤ tk + 2) by omega, ↓reduceIte]\n"
           << "        have hws : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ce_ws << " e0 (tk + 4) 20 = .ok (" << pfx << "State e acc b, tk + 5) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ce_ws << ", show ¬ (" << tick_bound << " ≤ tk + 4) by omega, show (2 : Nat) < 16 by decide, e0_2, ↓reduceIte]\n"
           << "        have hce : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_cond_ce << " e0 (tk + 3) 21 = .ok (Value.scalar (e : Int), tk + 5) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond_ce << ", show ¬ (" << tick_bound << " ≤ tk + 3) by omega, hws, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "        have hlt_e : (0 : Int) < (e : Int) := by omega\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_cond << ", show ¬ (" << tick_bound << " ≤ tk + 1) by omega, aluOfNat, hl0, hce, " << pfx << "_scalar_lane0, evalAlu2, hlt_e, Bind.bind, Except.bind, ↓reduceIte]\n"
           << "      have hvb : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_var << " e0 (tk + 5) 22 = .ok (Value.scalar (e : Int), tk + 7) := by\n"
           << "        have hws : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ce_ws << " e0 (tk + 6) 21 = .ok (" << pfx << "State e acc b, tk + 7) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ce_ws << ", show ¬ (" << tick_bound << " ≤ tk + 6) by omega, show (2 : Nat) < 16 by decide, e0_2, ↓reduceIte]\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_var << ", show ¬ (" << tick_bound << " ≤ tk + 5) by omega, hws, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "      rcases " << pfx << "_while_step x n e he_pos he_max acc b ha0 ha1 hb0 hb1 hc0 hc1 hd0 hd1 (tk + 7) (by omega) with ⟨t_stp, ht_stp, hstp⟩\n"
           << "      let acc' := if e % 2 = 1 then fibQuotMulMod acc b else acc\n"
           << "      let b' := fibQuotMulMod b b\n"
           << "      let eNext := setSlot (bindArgs [Value.scalar x] n) 2 (" << pfx << "State (e / 2) acc' b')\n"
           << "      have en_2 : getSlot eNext 2 = " << pfx << "State (e / 2) acc' b' := rfl\n"
           << "      have hva : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_var << " eNext t_stp 22 = .ok (Value.scalar ((e / 2 : Nat) : Int), t_stp + 2) := by\n"
           << "        have hws : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_ce_ws << " eNext (t_stp + 1) 21 = .ok (" << pfx << "State (e / 2) acc' b', t_stp + 2) := by\n"
           << "          rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_ce_ws << ", show ¬ (" << tick_bound << " ≤ t_stp + 1) by omega, show (2 : Nat) < 16 by decide, en_2, ↓reduceIte]\n"
           << "        rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_var << ", show ¬ (" << tick_bound << " ≤ t_stp) by omega, hws, Bind.bind, Except.bind, ↓reduceIte]; rfl\n"
           << "      have hb'_rg := " << pfx << "_mul_range b b\n"
           << "      have hacc'_rg : 0 ≤ acc'.1 ∧ acc'.1 < 10007 ∧ 0 ≤ acc'.2 ∧ acc'.2 < 10007 := by\n"
           << "        dsimp only [acc']; by_cases hp : e % 2 = 1\n"
           << "        · simp only [hp, ↓reduceIte]; exact " << pfx << "_mul_range acc b\n"
           << "        · simp only [hp, ↓reduceIte]; exact ⟨ha0, ha1, hb0, hb1⟩\n"
           << "      have hhalf_lt : e / 2 < 2 ^ l := by\n"
           << "        have hpow : 2 ^ (l + 1) = 2 * 2 ^ l := by rw [Nat.pow_succ, Nat.mul_comm]\n"
           << "        omega\n"
           << "      rcases ih (e / 2) hhalf_lt (by omega) acc' b' hacc'_rg.1 hacc'_rg.2.1 hacc'_rg.2.2.1 hacc'_rg.2.2.2 hb'_rg.1 hb'_rg.2.1 hb'_rg.2.2.1 hb'_rg.2.2.2 r' (t_stp + 2) (by omega) (by omega) with ⟨bf, tf, htf, hrec⟩\n"
           << "      have halg : fibQuotMulMod acc' (" << pfx << "FibPow b' (e / 2)) = fibQuotMulMod acc (" << pfx << "FibPow b e) := by\n"
           << "        dsimp only [acc', b']\n"
           << "        rw [" << pfx << "_pow_twice b (e / 2)]\n"
           << "        by_cases hp : e % 2 = 1\n"
           << "        · simp only [hp, ↓reduceIte, " << pfx << "_mul_assoc]\n"
           << "          have hb_eq : fibQuotMulMod b (" << pfx << "FibPow b (2 * (e / 2))) = fibQuotMulMod (" << pfx << "FibPow b 1) (" << pfx << "FibPow b (2 * (e / 2))) := by\n"
           << "            simp only [" << pfx << "FibPow, " << pfx << "_pair_red_l]; exact (" << pfx << "_mul_mod b _).1.symm\n"
           << "          rw [hb_eq, ← " << pfx << "_pow_add b 1 (2 * (e / 2)), show 1 + 2 * (e / 2) = e by omega]\n"
           << "        · simp only [hp, ↓reduceIte, show 2 * (e / 2) = e by omega]\n"
           << "      rw [halg] at hrec\n"
           << "      refine ⟨bf, tf, htf, ?_⟩\n"
           << "      dsimp only [eNext, acc', b'] at hva\n"
           << "      rw [runWhileLoop]\n"
           << "      simp only [show ¬ (" << tick_bound << " ≤ tk) by omega, ↓reduceIte, e0, hcond1, " << pfx << "_scalar_lane0, hvb, show ¬ ((e : Int) < 0) by omega, hstp, hva, show ((e / 2 : Nat) : Int) < (e : Int) by omega, Bind.bind, Except.bind]\n"
           << "      exact hrec\n\n";

        os << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
           << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
           << " 24 true = .ok (Value.scalar (specCF06FibQuot k)) := by\n"
           << "  have _ := hk\n"
           << "  let env := bindArgs [Value.scalar (k : Int)] 0\n"
           << "  have hs0 : getSlot env 0 = Value.scalar (k : Int) := rfl\n"
           << "  have hinit : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init << " env 2 22 = .ok (" << pfx << "State k (1, 0) (0, 1), 7) := by\n"
           << "    have hv0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init_v0 << " env 3 21 = .ok (Value.scalar (k : Int), 4) := by\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_init_v0 << ", show ¬ (" << tick_bound << " ≤ 3) by decide, show (0 : Nat) < 16 by decide, hs0, ↓reduceIte]\n"
           << "    have hl1a : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init_l1a << " env 4 21 = .ok (Value.scalar 1, 5) := by\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_init_l1a << ", show ¬ (" << tick_bound << " ≤ 4) by decide, ↓reduceIte]\n"
           << "    have hl0 : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init_l0 << " env 5 21 = .ok (Value.scalar 0, 6) := by\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_init_l0 << ", show ¬ (" << tick_bound << " ≤ 5) by decide, ↓reduceIte]\n"
           << "    have hl1b : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << c_init_l1b << " env 6 21 = .ok (Value.scalar 1, 7) := by\n"
           << "      rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_init_l1b << ", show ¬ (" << tick_bound << " ≤ 6) by decide, ↓reduceIte]\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << c_init << ", show ¬ (" << tick_bound << " ≤ 2) by decide, ↓reduceIte, hv0, hl1a, hl0, hl1b, " << pfx << "_scalar_lane0, Bind.bind, Except.bind]; rfl\n"
           << "  have hk_nat : k ≤ " << proved_domain_hi << " := by omega\n"
           << "  have hk_pow : k < 2 ^ 30 := Nat.lt_of_le_of_lt hk_nat (by decide : 1000000000 < 2 ^ 30)\n"
           << "  rcases " << pfx << "_while_inv (k : Int) 0 30 k hk_pow hk_nat (1, 0) (0, 1) (by decide) (by decide) (by decide) (by decide) (by decide) (by decide) (by decide) (by decide) (" << tick_bound << " - 7 + 1) 7 (by decide) (by decide) with ⟨bf, tf, htf, hwl⟩\n"
           << "  have hwl_node : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << wl_idx << " env 1 23 =\n"
           << "      .ok (" << pfx << "State 0 (fibQuotMulMod (1, 0) (" << pfx << "FibPow (0, 1) k)) bf, tf) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << wl_idx << ", show ¬ (" << tick_bound << " ≤ 1) by decide, show ¬ ((16 : Nat) ≤ 2) by decide, ↓reduceIte, hinit, Bind.bind, Except.bind]\n"
           << "    exact hwl\n"
           << "  have hacc_eq : (fibQuotMulMod (1, 0) (" << pfx << "FibPow (0, 1) k)).2 = specCF06FibQuot k := by\n"
           << "    rw [" << pfx << "_pair_red_l, specCF06FibQuot, " << pfx << "_fib_pair_eq k]\n"
           << "    cases k with\n"
           << "    | zero => decide\n"
           << "    | succ m =>\n"
           << "      have hrg := " << pfx << "_mul_range (" << pfx << "FibPow (0, 1) m) (0, 1)\n"
           << "      exact emod_unique_rem _ _ 0 10007 (by decide) hrg.2.2.1 hrg.2.2.2 (by omega)\n"
           << "  have hproj : evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 =\n"
           << "      .ok (Value.scalar (specCF06FibQuot k), tf) := by\n"
           << "    rw [evalNode.eq_2]; simp only [" << pfx << "_n" << org.ast.root << ", show ¬ (" << tick_bound << " ≤ 0) by decide, ↓reduceIte, hwl_node, Bind.bind, Except.bind]\n"
           << "    rw [← hacc_eq]; rfl\n"
           << "  have hrg_res : 0 ≤ specCF06FibQuot k ∧ specCF06FibQuot k < 10007 := by\n"
           << "    rw [specCF06FibQuot, " << pfx << "_fib_pair_eq k]\n"
           << "    cases k with\n"
           << "    | zero => exact ⟨by decide, by decide⟩\n"
           << "    | succ m => have hrg := " << pfx << "_mul_range (" << pfx << "FibPow (0, 1) m) (0, 1); exact ⟨hrg.2.2.1, hrg.2.2.2⟩\n"
           << "  have hs64 : inSafeI64 (specCF06FibQuot k) = true := " << pfx << "_inSafeI64_bounds 0 10007 hrg_res.1 (by omega) rfl rfl\n"
           << "  unfold evalProgram; simp only [List.take, List.map, List.length]\n"
           << "  change (evalNode phase1Organs [] true " << tick_bound << " 0 " << odef << " " << org.ast.root << " env 0 24 >>= _) = _\n"
           << "  rw [hproj]; simp only [Bind.bind, Except.bind, " << pfx << "_scalar_lane0, hs64, show " << odef << ".returnArity = 1 by decide, ↓reduceIte]\n";
        return os.str();
    }

    // Should never reach here for valid Phase I contracts: fail loudly without `sorry`/`decide` cheat!
    os << "theorem " << thm_name_out << " (k : Nat) (hk : " << dom_guard << ") :\n"
       << "    evalProgram " << odef << " [(k : Int)] [] phase1Organs " << tick_bound
       << " 24 true = .ok (Value.scalar (" << spec.spec_fn_name << " k)) :=\n"
       << "  False.elim (absurd rfl (by decide : ¬ True)) -- Unmatched AST shape for " << spec.task_spec_id << "\n";
    return os.str();
}

} // namespace fn_exp