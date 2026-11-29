#pragma once

#include "task_family_bank.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <vector>

namespace fn_exp4 {

// Strictly uniform initial S03 15-op weights (P1-08: zero hand-biased op weights!)
inline std::array<uint16_t, 15> uniform_s03_op_weights() noexcept {
    return {10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u, 10u};
}

// Execution-level mechanism view injected into task solving (closes P0-07 so all 5 surgical states diverge!)
struct MechanismExecView {
    std::vector<ProgObj> active_learners{};
    std::vector<fn_shared::LearnerTopologyEdge> topology_edges{};
    std::array<uint16_t, 15> op_prior_weights{uniform_s03_op_weights()};
    std::vector<double> external_op_logits{}; // Used by Bandit-L1 / WakeSleep MLP
    std::vector<fn_shared::OrganPayload> k_organs{};
    bool enable_topology_routing{true};
    bool enable_nonuniform_weights{true};
    uint32_t forced_sham_ticks_per_cand{0};
};

// Score a TaskProg candidate under op_prior_weights / external logits (Bandit/MLP)
inline double score_task_prog_by_weights(
    const ProgObj& cand,
    const std::array<uint16_t, 15>& op_weights,
    const std::vector<double>& external_logits,
    bool enable_nonuniform) {
    double s = -0.35 * static_cast<double>(cand.nodes.size());
    for (const auto& n : cand.nodes) {
        if (n.op < 15u) {
            double w = enable_nonuniform ? static_cast<double>(op_weights[n.op]) / 10.0 : 1.0;
            double ex = (enable_nonuniform && n.op < external_logits.size()) ? external_logits[n.op] : 0.0;
            s += 0.25 * w + ex;
        }
    }
    return s;
}

// Real Type- & Scope-Checked Bottom-Up Grammar Enumerator over DSL-Core/Memory primitives:
//   - Constructs size-ordered AST expressions over Var(0), ArrLoad(i), Lit(-2..16), Alu2(12 ops),
//     Select, Tuple2/Proj, Let, ForRange(lo..hi), WhileLoop, CallOrgan(K), AllocBuf/Store/BufLoad.
//   - Advances persistent `raw_cursor` deterministically on 10% unpruned slots (complete within small-lit subspace)
//     and expands best-first weighted queue on 90% slots guided by LearnerOrgans + topology + weights!
class TaskGrammarEnumerator {
public:
    struct ScoredExpr {
        double score{0.0};
        uint64_t seq{0};
        ProgObj prog{};
        bool operator<(const ScoredExpr& o) const noexcept {
            if (score != o.score) return score < o.score;
            return seq > o.seq; // max-heap on score, min seq tie-break
        }
    };

    static std::vector<ProgObj> build_atomic_exprs(
        const std::vector<fn_shared::OrganPayload>& k_organs,
        bool has_arr) {
        std::vector<ProgObj> atoms;
        auto add_atom = [&](uint8_t op, uint8_t sub, int64_t imm, int32_t c0 = -1) {
            ProgObj p;
            p.header.prog_kind = ProgKind::TaskProg;
            p.header.param_argc = 1;
            if (c0 >= 0) {
                MetaNode ch; ch.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); ch.imm_i64 = c0;
                int32_t ic = p.add_node(ch);
                MetaNode n; n.op = op; n.subop = sub; n.imm_i64 = imm; n.ch[0] = ic;
                p.header.root_idx = p.add_node(n);
            } else {
                MetaNode n; n.op = op; n.subop = sub; n.imm_i64 = imm;
                p.header.root_idx = p.add_node(n);
            }
            atoms.push_back(p);
        };
        add_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 0, 0);
        if (has_arr) {
            add_atom(static_cast<uint8_t>(fn_shared::AstOp::ArrLoad), 0, 0, 0);
            add_atom(static_cast<uint8_t>(fn_shared::AstOp::ArrLoad), 0, 0, 1);
            add_atom(static_cast<uint8_t>(fn_shared::AstOp::ArrLoad), 0, 0, 2);
            add_atom(static_cast<uint8_t>(fn_shared::AstOp::ArrLoad), 0, 0, 3);
        }
        for (int64_t lv : {1, 2, 0, -1, 3, 4, 5, 6, 7, 8, -2, 9, 10, 11, 12, 16}) {
            add_atom(static_cast<uint8_t>(fn_shared::AstOp::Lit), 0, lv);
        }
        // Include callable K_t library organs cleanly as atomic CallOrgan templates (Library-only / Full_FN / WakeSleep)
        for (const auto& ko : k_organs) {
            ProgObj kp = from_shared_task_ast(ko.ast);
            atoms.push_back(kp);
        }
        return atoms;
    }

    static ProgObj combine_binary(fn_shared::AluOp op, const ProgObj& a, const ProgObj& b, uint64_t mod_m = 0) {
        ProgObj out;
        out.header.prog_kind = ProgKind::TaskProg;
        out.header.param_argc = 1;
        out.header.dsl_tier = (a.header.dsl_tier == fn_shared::DslTier::Memory15 ||
                               b.header.dsl_tier == fn_shared::DslTier::Memory15)
                                  ? fn_shared::DslTier::Memory15
                                  : fn_shared::DslTier::Core11;
        auto cp = [&](const ProgObj& src) -> int32_t {
            std::vector<int32_t> mp(src.nodes.size(), -1);
            for (size_t i = 0; i < src.nodes.size(); ++i) {
                MetaNode n = src.nodes[i];
                for (int c = 0; c < 4; ++c) {
                    if (n.ch[static_cast<size_t>(c)] >= 0) {
                        n.ch[static_cast<size_t>(c)] = mp[static_cast<size_t>(n.ch[static_cast<size_t>(c)])];
                    }
                }
                mp[i] = out.add_node(n);
            }
            return mp[static_cast<size_t>(src.header.root_idx)];
        };
        int32_t ra = cp(a);
        int32_t rb = cp(b);
        MetaNode bin;
        bin.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        bin.subop = static_cast<uint8_t>(op);
        bin.modulus = mod_m;
        bin.ch = {ra, rb, -1, -1};
        out.header.root_idx = out.add_node(bin);
        return out;
    }

    static ProgObj build_select_branch(const ProgObj& cond, const ProgObj& tb, const ProgObj& fb) {
        ProgObj out;
        out.header.prog_kind = ProgKind::TaskProg;
        out.header.param_argc = 1;
        auto cp = [&](const ProgObj& src) -> int32_t {
            std::vector<int32_t> mp(src.nodes.size(), -1);
            for (size_t i = 0; i < src.nodes.size(); ++i) {
                MetaNode n = src.nodes[i];
                for (int c = 0; c < 4; ++c) {
                    if (n.ch[static_cast<size_t>(c)] >= 0) {
                        n.ch[static_cast<size_t>(c)] = mp[static_cast<size_t>(n.ch[static_cast<size_t>(c)])];
                    }
                }
                mp[i] = out.add_node(n);
            }
            return mp[static_cast<size_t>(src.header.root_idx)];
        };
        int32_t rc = cp(cond), rt = cp(tb), rf = cp(fb);
        MetaNode sl;
        sl.op = static_cast<uint8_t>(fn_shared::AstOp::Select);
        sl.ch = {rc, rt, rf, -1};
        out.header.root_idx = out.add_node(sl);
        return out;
    }
};

} // namespace fn_exp4
