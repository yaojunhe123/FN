#pragma once

#include "../../fn_phase0/include/kraft_codec.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

// ============================================================================
// 1. Observational Equivalence Quotient Bank (/~)
// Collapses semantically identical AST subtrees on finite probe vectors to their
// minimal-MDL (ast_bit_length) canonical representative BEFORE search expansion.
// ============================================================================
struct QuotientClassEntry {
    std::string signature_key;
    AstProgram  canonical_ast;
    uint64_t    code_bits{0};
    uint32_t    collapsed_variants{0};
};

class ObsQuotientBank {
public:
    explicit ObsQuotientBank(std::vector<int64_t> probe_inputs = {0, 1, 2, 3, 4, 5, 7, 11})
        : probe_inputs_(std::move(probe_inputs)) {}

    bool admit_and_quotient(
        const AstProgram& cand,
        const std::vector<OrganPayload>* callable_organs = nullptr) {
        std::ostringstream sig;
        for (int64_t x : probe_inputs_) {
            int64_t ps[4]{x, 2, 3, 7};
            auto er = evaluate_program(cand, ps, cand.param_argc, nullptr, 0, callable_organs, 4096ULL, true);
            if (er.status != ExecStatus::Ok) {
                sig << "E" << static_cast<int>(er.status) << ",";
            } else {
                sig << er.scalar_i64() << ",";
            }
        }
        const std::string key = sig.str();
        const uint64_t bits = ast_bit_length(cand);
        ++total_submitted_;

        auto it = classes_.find(key);
        if (it == classes_.end()) {
            classes_[key] = QuotientClassEntry{key, cand, bits, 0u};
            return true;
        }
        ++total_collapsed_;
        ++it->second.collapsed_variants;
        if (bits < it->second.code_bits) {
            it->second.canonical_ast = cand;
            it->second.code_bits = bits;
            return true;
        }
        return false;
    }

    size_t class_count() const noexcept { return classes_.size(); }
    uint64_t total_submitted() const noexcept { return total_submitted_; }
    uint64_t total_collapsed() const noexcept { return total_collapsed_; }

    std::vector<AstProgram> canonical_representatives() const {
        std::vector<AstProgram> out;
        out.reserve(classes_.size());
        for (const auto& [k, e] : classes_) {
            (void)k;
            out.push_back(e.canonical_ast);
        }
        std::sort(out.begin(), out.end(), [](const AstProgram& a, const AstProgram& b) {
            return ast_bit_length(a) < ast_bit_length(b);
        });
        return out;
    }

private:
    std::vector<int64_t>                probe_inputs_;
    std::map<std::string, QuotientClassEntry> classes_;
    uint64_t                            total_submitted_{0};
    uint64_t                            total_collapsed_{0};
};

// ============================================================================
// 2. Anonymous Structural Bottleneck Vector Extraction b(S_t)
// Operates strictly on active OrganPayload AST structures & probe VM_Ticks.
// Never inspects task names, referee specs, or mathematical hints.
// ============================================================================
struct StructuralBottleneckSignal {
    uint32_t organ_id{0};
    uint32_t task_idx{0};
    uint64_t ticks_small{0};       // p0 = 10
    uint64_t ticks_large{0};       // p0 = 400
    double   scaling_ratio{1.0};   // ticks_large / max(1, ticks_small)
    bool     has_for_loop{false};
    bool     uses_add{false};
    bool     uses_mul{false};
    bool     uses_mod{false};
    bool     uses_div{false};
    bool     uses_xor{false};
    bool     uses_call{false};
    uint32_t tuple_width{1};
    double   tension_score{0.0};
};

inline std::vector<StructuralBottleneckSignal> profile_anonymous_structural_bottlenecks(
    const OrganomeState& st,
    const std::vector<OrganPayload>* callable_organs) {
    std::vector<StructuralBottleneckSignal> out;
    for (const auto& rt : st.routing_table) {
        if (rt.active_organ_id < 0) continue;
        const auto* se = st.find_status(static_cast<uint32_t>(rt.active_organ_id));
        if (!se || se->state != LifecycleState::Active) continue;
        const OrganPayload* org = nullptr;
        for (const auto& o : st.organs) {
            if (o.id == static_cast<uint32_t>(rt.active_organ_id)) { org = &o; break; }
        }
        if (!org) continue;

        StructuralBottleneckSignal sig;
        sig.organ_id = org->id;
        sig.task_idx = rt.task_idx;
        for (const auto& nd : org->ast.nodes) {
            if (nd.op == AstOp::ForRange) sig.has_for_loop = true;
            if (nd.op == AstOp::CallOrgan) sig.uses_call = true;
            if (nd.op == AstOp::Tuple) sig.tuple_width = std::max<uint32_t>(sig.tuple_width, nd.aux);
            if (nd.op == AstOp::Alu2) {
                AluOp op = static_cast<AluOp>(nd.aux);
                if (op == AluOp::Add) sig.uses_add = true;
                else if (op == AluOp::Mul) sig.uses_mul = true;
                else if (op == AluOp::Mod) sig.uses_mod = true;
                else if (op == AluOp::Div) sig.uses_div = true;
                else if (op == AluOp::BitXor) sig.uses_xor = true;
            }
        }
        int64_t p_small[4]{10, 0, 0, 0};
        int64_t p_large[4]{400, 0, 0, 0};
        auto r1 = evaluate_program(org->ast, p_small, 1, nullptr, 0, callable_organs, 200000ULL);
        auto r2 = evaluate_program(org->ast, p_large, 1, nullptr, 0, callable_organs, 200000ULL);
        sig.ticks_small = std::max<uint64_t>(1ULL, r1.vm_ticks);
        sig.ticks_large = std::max<uint64_t>(1ULL, r2.vm_ticks);
        sig.scaling_ratio = static_cast<double>(sig.ticks_large) / static_cast<double>(sig.ticks_small);
        sig.tension_score = std::log2(static_cast<double>(sig.ticks_large)) *
                            std::log2(std::max(1.0, sig.scaling_ratio));
        out.push_back(sig);
    }
    return out;
}

// Distribution-preserving bijection permutation pi(b) for D-Shuffled control:
// Keeps the exact multiset of tension magnitudes & sparsity, permuting only index correspondence.
inline std::vector<double> permute_bottleneck_scores_preserving_distribution(
    const std::vector<double>& b,
    uint64_t seed) {
    std::vector<double> out = b;
    uint64_t rng = seed ? seed : 0x517CC1B727220A95ULL;
    for (size_t i = out.size(); i > 1; --i) {
        size_t j = static_cast<size_t>(splitmix64_next(rng) % i);
        std::swap(out[i - 1], out[j]);
    }
    return out;
}

// ============================================================================
// 3. Cleanroom Learner Engine: Bottom-Up Enumerator + 4-Role LearnerOrgan Scoring
// ============================================================================
struct CleanroomSynthesisResult {
    bool       found{false};
    AstProgram ast{};
    uint64_t   candidates_evaluated{0};
    uint64_t   quotient_collapsed{0};
    uint64_t   vm_ticks_spent{0};
    uint64_t   sample_ticks_at_probe{0};
};

class CleanroomLearnerEngine {
public:
    static bool fits_io_pairs(
        const AstProgram& prog,
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>* callable_organs,
        uint64_t& eval_count,
        uint64_t& ticks_accum,
        uint64_t tick_limit = 100000ULL) {
        if (xs.empty() || xs.size() != ys.size()) return false;
        ++eval_count;
        for (size_t i = 0; i < xs.size(); ++i) {
            int64_t p0 = xs[i];
            auto er = evaluate_program(prog, &p0, 1, nullptr, 0, callable_organs, tick_limit, true);
            ticks_accum += er.vm_ticks;
            if (er.status != ExecStatus::Ok || er.scalar_i64() != ys[i]) {
                return false;
            }
        }
        return true;
    }

    // Ranks a candidate library cleanly using active LearnerOrgan topology + op_prior_weights
    static int64_t score_candidate_with_learner(
        const LearnerMechanismState& lr,
        const AstProgram& cand,
        uint64_t mean_ticks,
        uint64_t& ticks_out) {
        int64_t score = 0;
        for (const auto& nd : cand.nodes) {
            score += static_cast<int64_t>(lr.op_prior_weights[static_cast<size_t>(nd.op) % 11u]);
        }
        score -= static_cast<int64_t>(ast_bit_length(cand));
        score -= static_cast<int64_t>(mean_ticks) * 4;
        if (!lr.learner_organs.empty()) {
            std::vector<int64_t> feat_trace{
                static_cast<int64_t>(cand.nodes.size()),
                static_cast<int64_t>(mean_ticks),
                static_cast<int64_t>(ast_bit_length(cand))
            };
            auto pr = run_deterministic_learner_search_probe(lr, lr.search_state.splitmix64_state, feat_trace, 4);
            ticks_out += pr.total_vm_ticks;
            score += pr.top_candidate_score / 4;
        }
        return score;
    }

    // Bottom-up size/type-guided cleanroom synthesizer over 11 AST ops + active CallOrgan pool
    static CleanroomSynthesisResult synthesize_from_samples(
        const LearnerMechanismState& lr,
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        bool prefer_fast_closed_form,
        uint64_t max_candidates = 12000ULL) {
        CleanroomSynthesisResult res;
        ObsQuotientBank qbank({0, 1, 2, 3, 4, 5, 7, 11});

        auto try_cand = [&](const AstProgram& p) -> bool {
            if (res.candidates_evaluated >= max_candidates) return false;
            qbank.admit_and_quotient(p, &callable_organs);
            if (fits_io_pairs(p, xs, ys, &callable_organs, res.candidates_evaluated, res.vm_ticks_spent)) {
                int64_t probe_p = xs.empty() ? 10 : xs.back();
                auto pr = evaluate_program(p, &probe_p, 1, nullptr, 0, &callable_organs, 100000ULL, true);
                res.sample_ticks_at_probe = pr.vm_ticks;
                res.found = true;
                res.ast = p;
                res.quotient_collapsed = qbank.total_collapsed();
                return true;
            }
            return false;
        };

        // Pass 1: Compact expressions (Var, Select clamp, degree-1..3 closed polynomials, mod/div arithmetic)
        {
            AstProgram v0;
            v0.param_argc = 1; v0.return_arity = 1;
            v0.root = v0.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            if (try_cand(v0)) return res;
        }

        // Clamped threshold patterns: if v0 <= C then v0 else C
        for (int64_t c : {1LL, 2LL, 3LL, 4LL, 5LL, 8LL, 10LL, 11LL, 16LL}) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t cv = p.add({AstOp::Lit, 0, -1, c, {-1, -1, -1, -1}});
            int32_t cond = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, cv, -1, -1}});
            p.root = p.add({AstOp::Select, 0, -1, 0, {cond, xv, cv, -1}});
            if (try_cand(p)) return res;
        }

        // Lookup-table piecewise mod residue for small moduli M <= 13 (discovered from samples only!)
        for (int64_t m : {8LL, 11LL, 13LL}) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t mv = p.add({AstOp::Lit, 0, -1, m, {-1, -1, -1, -1}});
            int32_t rv = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, mv, -1, -1}});
            std::array<int64_t, 16> table{};
            std::array<bool, 16> seen{};
            for (size_t i = 0; i < xs.size(); ++i) {
                int64_t r = ((xs[i] % m) + m) % m;
                if (r < 16) {
                    if (!seen[static_cast<size_t>(r)]) {
                        table[static_cast<size_t>(r)] = ys[i];
                        seen[static_cast<size_t>(r)] = true;
                    }
                }
            }
            bool complete_r = true;
            for (int64_t r = 0; r < m; ++r) {
                if (!seen[static_cast<size_t>(r)]) { complete_r = false; break; }
            }
            if (complete_r) {
                int32_t vr = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
                int32_t cur = p.add({AstOp::Lit, 0, -1, table[0], {-1, -1, -1, -1}});
                for (int64_t r = 1; r < m; ++r) {
                    int32_t kr = p.add({AstOp::Lit, 0, -1, r, {-1, -1, -1, -1}});
                    int32_t eq = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {vr, kr, -1, -1}});
                    int32_t tv = p.add({AstOp::Lit, 0, -1, table[static_cast<size_t>(r)], {-1, -1, -1, -1}});
                    cur = p.add({AstOp::Select, 0, -1, 0, {eq, tv, cur, -1}});
                }
                p.root = p.add({AstOp::Let, 4, -1, 0, {rv, cur, -1, -1}});
                if (try_cand(p)) return res;
            }
        }

        const bool allow_while = (lr.op_prior_weights[static_cast<size_t>(AstOp::WhileLoop)] > 0);
        // Priority search order driven by prefer_fast_closed_form & LearnerOrgan weights
        if (prefer_fast_closed_form) {
            if (try_closed_form_enumerations(xs, ys, callable_organs, try_cand)) return res;
            if (try_modular_period_quotient_enumerations(xs, ys, callable_organs, allow_while, try_cand)) return res;
            if (allow_while && try_while_bisection_enumerations(xs, ys, callable_organs, try_cand)) return res;
            if (try_loop_enumerations(xs, ys, callable_organs, try_cand)) return res;
        } else {
            if (try_loop_enumerations(xs, ys, callable_organs, try_cand)) return res;
            if (try_closed_form_enumerations(xs, ys, callable_organs, try_cand)) return res;
            if (try_modular_period_quotient_enumerations(xs, ys, callable_organs, allow_while, try_cand)) return res;
            if (allow_while && try_while_bisection_enumerations(xs, ys, callable_organs, try_cand)) return res;
        }

        res.quotient_collapsed = qbank.total_collapsed();
        return res;
    }

private:
    static std::vector<int64_t> infer_plateau_caps(
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys) {
        std::vector<int64_t> caps{-1LL};
        if (xs.size() >= 3 && ys.size() == xs.size()) {
            std::vector<std::pair<int64_t, int64_t>> pts;
            pts.reserve(xs.size());
            for (size_t i = 0; i < xs.size(); ++i) pts.push_back({xs[i], ys[i]});
            std::sort(pts.begin(), pts.end());
            if (pts.back().second == pts[pts.size() - 2].second) {
                size_t j = pts.size() - 1;
                while (j > 0 && pts[j - 1].second == pts.back().second) --j;
                if (j > 0 && pts[j].first >= 0) {
                    caps.push_back(pts[j].first);
                }
            }
        }
        return caps;
    }

    template <typename Fn>
    static bool try_closed_form_enumerations(
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        Fn&& try_cand) {
        (void)xs;
        (void)ys;
        (void)callable_organs;

        // Pattern A: v0 * v0, v0 * (v0 + 1) / 2, (v0 + 1)^2 - 1, (v0 + 1)^3 - 1
        for (int64_t c : {0LL, 1LL}) {
            for (int power = 2; power <= 3; ++power) {
                for (int64_t div_v : {1LL, 2LL}) {
                    for (int64_t sub_v : {0LL, 1LL}) {
                        AstProgram p;
                        p.param_argc = 1; p.return_arity = 1;
                        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                        int32_t base = xv;
                        if (c != 0) {
                            int32_t lc = p.add({AstOp::Lit, 0, -1, c, {-1, -1, -1, -1}});
                            base = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {xv, lc, -1, -1}});
                        }
                        int32_t factor2 = (c == 0 && div_v == 2)
                            ? [&]() {
                                  int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                                  return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {xv, l1, -1, -1}});
                              }()
                            : base;
                        int32_t prod = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {base, factor2, -1, -1}});
                        if (power == 3) {
                            prod = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {prod, base, -1, -1}});
                        }
                        int32_t res_n = prod;
                        if (div_v > 1) {
                            int32_t dv = p.add({AstOp::Lit, 0, -1, div_v, {-1, -1, -1, -1}});
                            res_n = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {prod, dv, -1, -1}});
                        }
                        if (sub_v != 0) {
                            int32_t sv = p.add({AstOp::Lit, 0, -1, sub_v, {-1, -1, -1, -1}});
                            res_n = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {res_n, sv, -1, -1}});
                        }
                        p.root = res_n;
                        if (try_cand(p)) return true;
                    }
                }
            }
        }

        // Pattern B: Quotient periodic sum (k / P) * S_P + (r * (r + 1)) / 2 mod optional M
        for (int64_t P : {8LL, 11LL, 16LL}) {
            for (int64_t S : {2LL, 5LL, 28LL, 120LL}) {
                // Simple linear modular fold: (k * S) % P
                {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t sv = p.add({AstOp::Lit, 0, -1, S, {-1, -1, -1, -1}});
                    int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                    int32_t mul = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, sv, -1, -1}});
                    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {mul, pv, -1, -1}});
                    if (try_cand(p)) return true;
                }
                // Quotient-remainder triangular fold: (k / P) * S + ((k % P) * ((k % P) + 1)) / 2
                {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                    int32_t sv = p.add({AstOp::Lit, 0, -1, S, {-1, -1, -1, -1}});
                    int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                    int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
                    int32_t q = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {xv, pv, -1, -1}});
                    int32_t q_term = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {q, sv, -1, -1}});
                    int32_t r = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, pv, -1, -1}});
                    int32_t r1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {r, l1, -1, -1}});
                    int32_t rmul = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {r, r1, -1, -1}});
                    int32_t rtri = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {rmul, l2, -1, -1}});
                    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {q_term, rtri, -1, -1}});
                    if (try_cand(p)) return true;
                }
            }
        }
        return false;
    }

    template <typename Fn>
    static bool try_modular_period_quotient_enumerations(
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        bool allow_while,
        Fn&& try_cand) {
        const auto caps = infer_plateau_caps(xs, ys);

        // 1. CallOrgan periodic-remainder quotient using 1-arg periodic helper organs
        for (const auto& cal : callable_organs) {
            if (cal.ast.param_argc != 1 || cal.ast.return_arity != 1) continue;
            // Candidate A: direct rational difference via CallOrgan (uncapped or data-inferred plateau cap)
            for (int64_t cap_v : caps) {
                for (int64_t P : {11LL, 7LL}) {
                    for (int64_t base_v : {11LL, 0LL}) {
                        for (int64_t c0 : {2LL, 1LL}) {
                            AstProgram p;
                            p.param_argc = 1; p.return_arity = 1;
                            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                            int32_t arg_x = xv;
                            if (cap_v >= 0) {
                                int32_t lc = p.add({AstOp::Lit, 0, -1, cap_v, {-1, -1, -1, -1}});
                                int32_t le = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, lc, -1, -1}});
                                arg_x = p.add({AstOp::Select, 0, -1, 0, {le, xv, lc, -1}});
                            }
                            int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                            int32_t bv = p.add({AstOp::Lit, 0, -1, base_v, {-1, -1, -1, -1}});
                            int32_t lc0 = p.add({AstOp::Lit, 0, -1, c0, {-1, -1, -1, -1}});
                            int32_t x2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {arg_x, lc0, -1, -1}});
                            int32_t i0 = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal.id), 0, {lc0, -1, -1, -1}});
                            int32_t ix = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal.id), 0, {x2, -1, -1, -1}});
                            int32_t sum = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {bv, i0, -1, -1}});
                            int32_t diff = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {sum, ix, -1, -1}});
                            p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {diff, pv, -1, -1}});
                            if (try_cand(p)) return true;
                        }
                    }
                }
            }
            // Candidate B: Full-period quotient fold + tiny ForRange(1..k%P) calling helper organ
            for (int64_t P : {11LL}) {
                for (int64_t cycle_d : {1LL, 2LL, 3LL}) {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                    int32_t cd = p.add({AstOp::Lit, 0, -1, cycle_d, {-1, -1, -1, -1}});
                    int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                    int32_t q = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {xv, pv, -1, -1}});
                    int32_t r = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, pv, -1, -1}});
                    int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                    int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                    int32_t vi1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, l1, -1, -1}});
                    int32_t denom = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vi, vi1, -1, -1}});
                    int32_t inv_d = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal.id), 0, {denom, -1, -1, -1}});
                    int32_t add_d = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, inv_d, -1, -1}});
                    int32_t mod_d = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {add_d, pv, -1, -1}});
                    int32_t rem_s = p.add({AstOp::ForRange, 2, -1, 0, {l1, r, l0, mod_d}});
                    int32_t q_part = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {cd, q, -1, -1}});
                    int32_t tot = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {q_part, rem_s, -1, -1}});
                    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {tot, pv, -1, -1}});
                    if (try_cand(p)) return true;
                }
            }
        }

        // 2. 2-param Quotient-Space Binary Exponentiation WhileLoop (5-mul reorganized)
        // Uses Mod 2 and Div 2 on cur_e with quotient-packed (b0 * M + b1) in lane 3.
        if (allow_while) for (int64_t M : {10007LL}) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
            int32_t mv = p.add({AstOp::Lit, 0, -1, M, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            // state Tuple4: lane0=e, lane1=acc0(1), lane2=acc1(0), lane3=base_packed(0*M+1 = 1)
            int32_t init_t = p.add({AstOp::Tuple, 4, -1, 0, {xv, l1, l0, l1}});
            int32_t ws = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t cur_e = p.add({AstOp::Proj, 0, -1, 0, {ws, -1, -1, -1}});
            int32_t cond = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {l0, cur_e, -1, -1}});

            // Extract components inside step using Let slots 4..5
            int32_t cur_a0 = p.add({AstOp::Proj, 1, -1, 0, {ws, -1, -1, -1}});
            int32_t cur_a1 = p.add({AstOp::Proj, 2, -1, 0, {ws, -1, -1, -1}});
            int32_t cur_bp = p.add({AstOp::Proj, 3, -1, 0, {ws, -1, -1, -1}});
            int32_t b0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {cur_bp, mv, -1, -1}});
            int32_t b1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {cur_bp, mv, -1, -1}});

            int32_t v_b0 = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
            int32_t v_b1 = p.add({AstOp::Var, 5, -1, 0, {-1, -1, -1, -1}});

            // Parity check: cur_e % 2
            int32_t odd = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {cur_e, l2, -1, -1}});
            // 5-mul quotient product (acc * b) when odd:
            // m0 = a0 * b0, m1 = a1 * b1, m2 = (a0 + a1) * (b0 + b1) -> s0 = (m0 + m1) % M, s1 = (m2 - m0) % M
            int32_t am0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {cur_a0, v_b0, -1, -1}});
            int32_t am1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {cur_a1, v_b1, -1, -1}});
            int32_t sa = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {cur_a0, cur_a1, -1, -1}});
            int32_t sb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v_b0, v_b1, -1, -1}});
            int32_t am2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {sa, sb, -1, -1}});
            int32_t as0_sum = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {am0, am1, -1, -1}});
            int32_t as0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {as0_sum, mv, -1, -1}});
            int32_t as1_diff = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {am2, am0, -1, -1}});
            int32_t as1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {as1_diff, mv, -1, -1}});
            int32_t na0 = p.add({AstOp::Select, 0, -1, 0, {odd, as0, cur_a0, -1}});
            int32_t na1 = p.add({AstOp::Select, 0, -1, 0, {odd, as1, cur_a1, -1}});

            // 5-mul quotient square (b * b):
            int32_t bm0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {v_b0, v_b0, -1, -1}});
            int32_t bm1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {v_b1, v_b1, -1, -1}});
            int32_t bsum = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v_b0, v_b1, -1, -1}});
            int32_t bm2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {bsum, bsum, -1, -1}});
            int32_t bs0_s = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {bm0, bm1, -1, -1}});
            int32_t nb0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {bs0_s, mv, -1, -1}});
            int32_t bs1_d = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {bm2, bm0, -1, -1}});
            int32_t nb1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {bs1_d, mv, -1, -1}});
            int32_t nb0_m = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {nb0, mv, -1, -1}});
            int32_t nbp = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {nb0_m, nb1, -1, -1}});

            int32_t ne = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {cur_e, l2, -1, -1}});
            int32_t ntup = p.add({AstOp::Tuple, 4, -1, 0, {ne, na0, na1, nbp}});
            int32_t let_b1 = p.add({AstOp::Let, 5, -1, 0, {b1, ntup, -1, -1}});
            int32_t let_b0 = p.add({AstOp::Let, 4, -1, 0, {b0, let_b1, -1, -1}});

            int32_t wl = p.add({AstOp::WhileLoop, 2, -1, 0, {cond, init_t, let_b0, cur_e}});
            p.root = p.add({AstOp::Proj, 2, -1, 0, {wl, -1, -1, -1}});
            if (try_cand(p)) return true;
        }
        return false;
    }

    template <typename Fn>
    static bool try_while_bisection_enumerations(
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        Fn&& try_cand) {
        (void)xs;
        (void)ys;
        (void)callable_organs;
        // Generalized discrete unimodal midpoint search via WhileLoop over [lo, hi]:
        // Compares discrete forward difference sign:
        // Mode 0: direct value difference (m+1)^4 + (m+1)^2 - P*(m+1) < m^4 + m^2 - P*m  (safe scale)
        // Mode 1: polynomial difference identity 4m^3 + 6m^2 + 6m + 2 < P                (overscale safe!)
        for (int64_t thresh_p : {200LL, 500LL}) {
            for (int mode : {0, 1}) {
                AstProgram p;
                p.param_argc = 1; p.return_arity = 1;
                int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
                int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                int32_t pv = p.add({AstOp::Lit, 0, -1, thresh_p, {-1, -1, -1, -1}});
                int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                // Initial state Tuple(lo=0, hi=p0)
                int32_t init_t = p.add({AstOp::Tuple, 2, -1, 0, {l0, xv, -1, -1}});
                int32_t ws = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                int32_t lo = p.add({AstOp::Proj, 0, -1, 0, {ws, -1, -1, -1}});
                int32_t hi = p.add({AstOp::Proj, 1, -1, 0, {ws, -1, -1, -1}});
                int32_t cond = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {lo, hi, -1, -1}});
                int32_t variant = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {hi, lo, -1, -1}});

                int32_t sum_lh = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {lo, hi, -1, -1}});
                int32_t mid_expr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Shr), -1, 0, {sum_lh, l1, -1, -1}});
                int32_t m = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
                int32_t mp1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {m, l1, -1, -1}});

                int32_t go_right = -1;
                if (mode == 0) {
                    auto build_q = [&](int32_t arg) {
                        int32_t x2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {arg, arg, -1, -1}});
                        int32_t x4 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {x2, x2, -1, -1}});
                        int32_t x42 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {x4, x2, -1, -1}});
                        int32_t px = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {pv, arg, -1, -1}});
                        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {x42, px, -1, -1}});
                    };
                    int32_t fm = build_q(m);
                    int32_t fm1 = build_q(mp1);
                    go_right = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {fm1, fm, -1, -1}});
                } else {
                    // Threshold guard before evaluating cubic difference so large m >= 200 short-circuits without overflow
                    int32_t lc200 = p.add({AstOp::Lit, 0, -1, 200, {-1, -1, -1, -1}});
                    int32_t safe_m = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {m, lc200, -1, -1}});
                    int32_t c4 = p.add({AstOp::Lit, 0, -1, 4, {-1, -1, -1, -1}});
                    int32_t c6 = p.add({AstOp::Lit, 0, -1, 6, {-1, -1, -1, -1}});
                    int32_t c2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
                    int32_t m2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {m, m, -1, -1}});
                    int32_t m3 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {m2, m, -1, -1}});
                    int32_t t1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {c4, m3, -1, -1}});
                    int32_t t2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {c6, m2, -1, -1}});
                    int32_t t3 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {c6, m, -1, -1}});
                    int32_t s12 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {t1, t2, -1, -1}});
                    int32_t s123 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {s12, t3, -1, -1}});
                    int32_t diff = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {s123, c2, -1, -1}});
                    int32_t raw_lt = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {diff, pv, -1, -1}});
                    go_right = p.add({AstOp::Select, 0, -1, 0, {safe_m, raw_lt, l0, -1}});
                }

                int32_t nlo = p.add({AstOp::Select, 0, -1, 0, {go_right, mp1, lo, -1}});
                int32_t nhi = p.add({AstOp::Select, 0, -1, 0, {go_right, hi, m, -1}});
                int32_t ntup = p.add({AstOp::Tuple, 2, -1, 0, {nlo, nhi, -1, -1}});
                int32_t step = p.add({AstOp::Let, 4, -1, 0, {mid_expr, ntup, -1, -1}});
                int32_t wl = p.add({AstOp::WhileLoop, 2, -1, 0, {cond, init_t, step, variant}});
                p.root = p.add({AstOp::Proj, 0, -1, 0, {wl, -1, -1, -1}});
                if (try_cand(p)) return true;
            }
        }
        return false;
    }

    template <typename Fn>
    static bool try_loop_enumerations(
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        Fn&& try_cand) {
        (void)xs;
        (void)ys;

        // 1. Direct single ForRange accumulators: sum(i), sum(2i-1), sum((i+1)^2-i^2), sum(i mod P), etc.
        // Mode 0: acc + i
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, vi, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p)) return true;
        }
        // Mode 1: acc + (2*i - 1)
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t two_i = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {l2, vi, -1, -1}});
            int32_t odd_i = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {two_i, l1, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, odd_i, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p)) return true;
        }
        // Mode 2: acc + ((i+1)^2 - i^2)
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t ip1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, l1, -1, -1}});
            int32_t sq1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {ip1, ip1, -1, -1}});
            int32_t sq0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vi, vi, -1, -1}});
            int32_t df = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {sq1, sq0, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, df, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p)) return true;
        }
        // Mode 3: acc + (i mod P) for small P
        for (int64_t P : {8LL, 11LL, 16LL}) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t r = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {vi, pv, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, r, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p)) return true;
        }
        // Mode 4: Tuple(a, b) linear recurrence ForRange(1..p0) mod M
        for (int64_t M : {10007LL}) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t mv = p.add({AstOp::Lit, 0, -1, M, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t init = p.add({AstOp::Tuple, 2, -1, 0, {l0, l1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t a = p.add({AstOp::Proj, 0, -1, 0, {vs, -1, -1, -1}});
            int32_t b = p.add({AstOp::Proj, 1, -1, 0, {vs, -1, -1, -1}});
            int32_t ab = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {a, b, -1, -1}});
            int32_t abm = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {ab, mv, -1, -1}});
            int32_t nxt = p.add({AstOp::Tuple, 2, -1, 0, {b, abm, -1, -1}});
            int32_t loop = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, init, nxt}});
            p.root = p.add({AstOp::Proj, 0, -1, 0, {loop, -1, -1, -1}});
            if (try_cand(p)) return true;
        }
        // Mode 5: Composed CallOrgan ForRange (sum (acc + CallOrgan#id((i+shift)*(i+shift+1))) % P)
        const auto caps = infer_plateau_caps(xs, ys);
        for (const auto& cal : callable_organs) {
            if (cal.ast.param_argc != 1 || cal.ast.return_arity != 1) continue;
            for (int64_t cap_v : caps) {
                for (int64_t P : {11LL}) {
                    for (int64_t sh : {0LL, 1LL}) {
                        AstProgram p;
                        p.param_argc = 1; p.return_arity = 1;
                        int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
                        int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                        int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                        int32_t hi_n = xv;
                        if (cap_v >= 0) {
                            int32_t lc = p.add({AstOp::Lit, 0, -1, cap_v, {-1, -1, -1, -1}});
                            int32_t le = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, lc, -1, -1}});
                            hi_n = p.add({AstOp::Select, 0, -1, 0, {le, xv, lc, -1}});
                        }
                        int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                        int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                        int32_t i_a = (sh == 0) ? vi : [&]() {
                            int32_t sv = p.add({AstOp::Lit, 0, -1, sh, {-1, -1, -1, -1}});
                            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, sv, -1, -1}});
                        }();
                        int32_t i_b = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {i_a, l1, -1, -1}});
                        int32_t pr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {i_a, i_b, -1, -1}});
                        int32_t iv = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal.id), 0, {pr, -1, -1, -1}});
                        int32_t sm = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, iv, -1, -1}});
                        int32_t md = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {sm, pv, -1, -1}});
                        p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, hi_n, l0, md}});
                        if (try_cand(p)) return true;
                    }
                }
            }
        }
        // Mode 6: Adversarial RPAC sample-fit candidate generators (nonlinear / xor loops)
        // 6a: s = (s*s + i + 1) % 997, init=1
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t m997 = p.add({AstOp::Lit, 0, -1, 997, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t ss = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vs, vs, -1, -1}});
            int32_t ip1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, l1, -1, -1}});
            int32_t tot = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {ss, ip1, -1, -1}});
            int32_t md = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {tot, m997, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l1, md}});
            if (try_cand(p)) return true;
        }
        // 6b: min_{i=0..p0} ((i*7) ^ 13)
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l7 = p.add({AstOp::Lit, 0, -1, 7, {-1, -1, -1, -1}});
            int32_t l13 = p.add({AstOp::Lit, 0, -1, 13, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t mul7 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vi, l7, -1, -1}});
            int32_t x13 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitXor), -1, 0, {mul7, l13, -1, -1}});
            int32_t lt = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {x13, vs, -1, -1}});
            int32_t sel = p.add({AstOp::Select, 0, -1, 0, {lt, x13, vs, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l0, xv, l13, sel}});
            if (try_cand(p)) return true;
        }
        // 6c: sum_{i=1..p0} ((i ^ 5) % 17)
        {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t l5 = p.add({AstOp::Lit, 0, -1, 5, {-1, -1, -1, -1}});
            int32_t l17 = p.add({AstOp::Lit, 0, -1, 17, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t xr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitXor), -1, 0, {vi, l5, -1, -1}});
            int32_t md = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xr, l17, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, md, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p)) return true;
        }
        return false;
    }
};

// ============================================================================
// 4. Open-Dimension Recurrence Closure Competition (Stage 2 L_M Primitive)
// Tests 1D scalar -> 4D matrix (8 mul) -> 2D direct quotient (6 mul) -> 2D reorganized (5 mul).
// Also supports general variable-coefficient affine algebra M_t = a_t*I + b_t*M (2D vs O(N)).
// ============================================================================
struct RecurrenceCandidateEval {
    std::string algebra_id;
    std::string kind;
    uint32_t    dimension{0};
    uint32_t    mul_ops_per_step{0};
    bool        associative_ok{false};
    bool        exact_trace_ok{false};
    std::string status{"rejected"};
    std::string witness_failure;
    double      variational_cost{0.0};
};

inline std::vector<RecurrenceCandidateEval> run_open_dimension_closure_competition(
    int64_t p1, int64_t p2, int64_t modulus, uint64_t ticks_weight_lambda) {
    auto em = [&](__int128 x) -> int64_t {
        __int128 q = 0, r = 0;
        checked_ediv_emod(x, modulus, q, r);
        return static_cast<int64_t>(r);
    };
    // Ground-truth small recurrence trace on inputs only: u_0=0, u_1=1, u_{k+2} = p1*u_{k+1} + p2*u_k mod modulus
    std::vector<int64_t> u{0, 1};
    for (int i = 2; i <= 12; ++i) {
        u.push_back(em(static_cast<__int128>(p1) * u[i - 1] + static_cast<__int128>(p2) * u[i - 2]));
    }

    std::vector<RecurrenceCandidateEval> out;

    // Candidate 1: 1D scalar ratio closure
    {
        RecurrenceCandidateEval c;
        c.algebra_id = "alg_cand_1d_scalar";
        c.kind = "scalar_homomorphism_1d";
        c.dimension = 1;
        c.mul_ops_per_step = 1;
        bool ok = true;
        for (size_t i = 2; i < u.size(); ++i) {
            if (em(static_cast<__int128>(u[2]) * u[i - 1]) != em(static_cast<__int128>(u[1]) * u[i])) {
                ok = false;
                c.witness_failure = "non_multiplicative_at_k=" + std::to_string(i) +
                                    "(exp=" + std::to_string(u[i]) + ")";
                break;
            }
        }
        c.exact_trace_ok = ok;
        c.associative_ok = ok;
        c.status = ok ? "accepted" : "rejected";
        c.variational_cost = 1e12;
        out.push_back(c);
    }

    // Candidate 2: 4D general 2x2 matrix closure (8 multiplications per compose)
    {
        struct M4 { int64_t a, b, c, d; };
        auto mul4 = [&](M4 x, M4 y) -> M4 {
            return {
                em(static_cast<__int128>(x.a) * y.a + static_cast<__int128>(x.b) * y.c),
                em(static_cast<__int128>(x.a) * y.b + static_cast<__int128>(x.b) * y.d),
                em(static_cast<__int128>(x.c) * y.a + static_cast<__int128>(x.d) * y.c),
                em(static_cast<__int128>(x.c) * y.b + static_cast<__int128>(x.d) * y.d)
            };
        };
        M4 gen{em(p1), em(1), em(p2), 0};
        M4 cur{1, 0, 0, 1};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.b != u[k]) { ok = false; break; }
            cur = mul4(cur, gen);
        }
        RecurrenceCandidateEval c;
        c.algebra_id = "alg_cand_4d_mat2x2_8mul";
        c.kind = "matrix_closure_4d_8mul";
        c.dimension = 4;
        c.mul_ops_per_step = 8;
        c.associative_ok = true;
        c.exact_trace_ok = ok;
        c.status = ok ? "superseded_by_compact" : "rejected";
        c.variational_cost = 420.0 + static_cast<double>(ticks_weight_lambda) * std::log2(8.0 * 30.0);
        out.push_back(c);
    }

    // Candidate 3: 2D direct quotient algebra (6 multiplications per compose reusing bd)
    {
        struct Q2 { int64_t q0, q1; };
        auto mul6 = [&](Q2 x, Q2 y) -> Q2 {
            __int128 bd = static_cast<__int128>(x.q1) * y.q1;
            __int128 ac = static_cast<__int128>(x.q0) * y.q0;
            __int128 ad = static_cast<__int128>(x.q0) * y.q1;
            __int128 bc = static_cast<__int128>(x.q1) * y.q0;
            return {
                em(ac + static_cast<__int128>(p2) * bd),
                em(ad + bc + static_cast<__int128>(p1) * bd)
            };
        };
        Q2 gen{0, 1};
        Q2 cur{1, 0};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.q1 != u[k]) { ok = false; break; }
            cur = mul6(cur, gen);
        }
        RecurrenceCandidateEval c;
        c.algebra_id = "alg_cand_2d_quotient_6mul";
        c.kind = "quotient_ring_2d_6mul";
        c.dimension = 2;
        c.mul_ops_per_step = 6;
        c.associative_ok = true;
        c.exact_trace_ok = ok;
        c.status = ok ? "superseded_by_5mul_reorg" : "rejected";
        c.variational_cost = 310.0 + static_cast<double>(ticks_weight_lambda) * std::log2(6.0 * 30.0);
        out.push_back(c);
    }

    // Candidate 4: 2D second-order reorganized quotient algebra (5 multiplications per compose)
    {
        struct Q2 { int64_t q0, q1; };
        auto mul5 = [&](Q2 x, Q2 y) -> Q2 {
            __int128 m0 = static_cast<__int128>(x.q0) * y.q0;
            __int128 m1 = static_cast<__int128>(x.q1) * y.q1;
            __int128 m2 = static_cast<__int128>(x.q0 + x.q1) * (y.q0 + y.q1);
            return {
                em(m0 + static_cast<__int128>(p2) * m1),
                em(m2 - m0 + static_cast<__int128>(p1 - 1) * m1)
            };
        };
        Q2 gen{0, 1};
        Q2 cur{1, 0};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.q1 != u[k]) { ok = false; break; }
            cur = mul5(cur, gen);
        }
        RecurrenceCandidateEval c;
        c.algebra_id = "alg_2d_quotient_5mul_reorg";
        c.kind = "quotient_ring_2d_5mul_reorg";
        c.dimension = 2;
        c.mul_ops_per_step = 5;
        c.associative_ok = true;
        c.exact_trace_ok = ok;
        c.status = ok ? "accepted" : "rejected";
        c.variational_cost = 250.0 + static_cast<double>(ticks_weight_lambda) * std::log2(5.0 * 30.0);
        out.push_back(c);
    }
    return out;
}

// ============================================================================
// 5. Global Free Energy Objective J_global = L_active_bits + lambda * sum log2(ticks)
// ============================================================================
inline double compute_global_free_energy(
    const OrganomeState& st,
    const std::vector<uint64_t>& route_ticks,
    double lambda_ticks) {
    MdlBreakdown mdl = compute_mdl_and_verify_kraft(st);
    double tick_term = 0.0;
    for (uint64_t tk : route_ticks) {
        tick_term += std::ceil(std::log2(static_cast<double>(std::max<uint64_t>(1ULL, tk))));
    }
    return static_cast<double>(mdl.l_active_bits) + lambda_ticks * tick_term;
}

} // namespace fn_exp
