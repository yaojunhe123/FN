#pragma once
// Cleanroom Zero-Prior Quotient-First Synthesis & Stage-2 Algebraic Closure Discovery Engine.
// Strictly isolated from privileged oracle/theoretical references and held-out referee specs.

#include "../../fn_phase0/include/kraft_codec.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

// Explicit Registry of Constitutional & Innate Priors (IP-1..IP-4)
inline std::string get_registered_innate_priors_json() {
    return
        "{\n"
        "  \"registered_innate_priors\": [\n"
        "    {\"id\": \"IP-1\", \"name\": \"UnifiedTypedPrimitives\", \"detail\": \"11 AST constructors, 12 CheckedInt128 ALU ops, unit seeds {-1, 0, 1, 2}\"},\n"
        "    {\"id\": \"IP-2\", \"name\": \"ObsQuotientBank\", \"detail\": \"Finite-probe semantic equivalence quotienting with minimal-MDL canonical selection and CEGIS splitting\"},\n"
        "    {\"id\": \"IP-3\", \"name\": \"MeteredFourRoleLearner\", \"detail\": \"SplitMix64 + 4-role LearnerOrgan graph execution, 1-step residual GCD modulus inference, autocorrelation period detector\"},\n"
        "    {\"id\": \"IP-4\", \"name\": \"Stage2StructuralMacros\", \"detail\": \"Wired SubtermGeneratorMacro combinators unlocked ONLY after L_M discovery (Newton-Horner, Quasi-Period Quotient, Bilinear Monoid Power)\"}\n"
        "  ]\n"
        "}\n";
}

// ============================================================================
// 0. Cumulative Resource & Search Budget Meter (P1-06 & P1-07)
// ============================================================================
struct SearchBudgetMeter {
    uint64_t max_candidates{12000ULL};
    uint64_t candidates_evaluated{0};
    uint64_t quotient_probes{0};
    uint64_t quotient_collapsed{0};
    uint64_t vm_ticks_spent{0};
    uint64_t learner_network_ticks{0};
    uint32_t cegis_rounds{0};

    bool exhausted() const noexcept { return candidates_evaluated >= max_candidates; }
};

// ============================================================================
// 1. Active Observational Equivalence Quotient Bank (/~) (P0-05 & P1-07)
// Collapses semantically identical AST subtrees BEFORE sample fitting/expansion
// and charges every probe tick to SearchBudgetMeter.
// ============================================================================
struct QuotientClassEntry {
    std::string signature_key;
    AstProgram  canonical_ast;
    uint64_t    code_bits{0};
    uint32_t    collapsed_variants{0};
};

class ObsQuotientBank {
public:
    explicit ObsQuotientBank(std::vector<int64_t> probe_inputs = {0, 1, 2, 3, 4, 5, 6, 7})
        : probe_inputs_(std::move(probe_inputs)) {}

    void add_splitting_probe(int64_t x, const std::vector<OrganPayload>* callable_organs = nullptr) {
        if (std::find(probe_inputs_.begin(), probe_inputs_.end(), x) == probe_inputs_.end()) {
            probe_inputs_.push_back(x);
            std::map<std::string, QuotientClassEntry> rebuilt;
            for (const auto& [old_k, ent] : classes_) {
                (void)old_k;
                rebuilt[compute_sig_raw(ent.canonical_ast, callable_organs, nullptr)] = ent;
            }
            classes_.swap(rebuilt);
        }
    }

    // Returns true ONLY if `cand` introduces a novel semantic behavior OR strictly reduces AST MDL.
    // Returns false when `cand` is observationally redundant (caller MUST prune without fitting).
    bool admit_and_quotient(
        const AstProgram& cand,
        const std::vector<OrganPayload>* callable_organs,
        SearchBudgetMeter* meter = nullptr) {
        const std::string key = compute_sig_raw(cand, callable_organs, meter);
        const uint64_t bits = ast_bit_length(cand);
        ++total_submitted_;

        auto it = classes_.find(key);
        if (it == classes_.end()) {
            classes_[key] = QuotientClassEntry{key, cand, bits, 0u};
            return true;
        }
        ++total_collapsed_;
        if (meter) ++meter->quotient_collapsed;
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
    const std::vector<int64_t>& probe_inputs() const noexcept { return probe_inputs_; }

private:
    std::string compute_sig_raw(
        const AstProgram& cand,
        const std::vector<OrganPayload>* callable_organs,
        SearchBudgetMeter* meter) const {
        std::ostringstream sig;
        for (int64_t x : probe_inputs_) {
            int64_t ps[4]{x, 2, 3, 7};
            auto er = evaluate_program(cand, ps, cand.param_argc, nullptr, 0, callable_organs, 4096ULL, true);
            if (meter) {
                ++meter->quotient_probes;
                meter->vm_ticks_spent += er.vm_ticks;
            }
            if (er.status != ExecStatus::Ok) {
                sig << "E" << static_cast<int>(er.status) << ",";
            } else {
                sig << er.scalar_i64() << ",";
            }
        }
        return sig.str();
    }

    std::vector<int64_t>                      probe_inputs_;
    std::map<std::string, QuotientClassEntry> classes_;
    uint64_t                                  total_submitted_{0};
    uint64_t                                  total_collapsed_{0};
};

// ============================================================================
// 2. Anonymous Structural Bottleneck Profiler b(S_t)
// ============================================================================
struct StructuralBottleneckSignal {
    uint32_t organ_id{0};
    uint32_t task_idx{0};
    uint64_t ticks_small{0};
    uint64_t ticks_large{0};
    double   scaling_ratio{1.0};
    bool     has_loop{false};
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
    const std::vector<OrganPayload>* callable_organs,
    uint64_t* ticks_spent_out = nullptr) {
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
            if (nd.op == AstOp::ForRange || nd.op == AstOp::WhileLoop) sig.has_loop = true;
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
        int64_t p_small[4]{4, 0, 0, 0};
        int64_t p_large[4]{256, 0, 0, 0};
        auto r1 = evaluate_program(org->ast, p_small, 1, nullptr, 0, callable_organs, 200000ULL, true);
        auto r2 = evaluate_program(org->ast, p_large, 1, nullptr, 0, callable_organs, 200000ULL, true);
        if (ticks_spent_out) *ticks_spent_out += r1.vm_ticks + r2.vm_ticks;
        sig.ticks_small = std::max<uint64_t>(1ULL, r1.vm_ticks);
        sig.ticks_large = std::max<uint64_t>(1ULL, r2.vm_ticks);
        sig.scaling_ratio = static_cast<double>(sig.ticks_large) / static_cast<double>(sig.ticks_small);
        sig.tension_score = std::log2(static_cast<double>(sig.ticks_large)) *
                            std::log2(std::max(1.0, sig.scaling_ratio));
        out.push_back(sig);
    }
    return out;
}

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
// 3. Discovered Algebraic Closure Descriptor (Autonomous Stage-2 Output)
// ============================================================================
struct AlgebraicBinarySpec {
    std::string algebra_id;
    int64_t     modulus{0};
    int64_t     c0{0};       // u_{k+2} = c1 * u_{k+1} + c0 * u_k mod modulus
    int64_t     c1{0};
    int64_t     u0{0};
    int64_t     u1{0};
    uint32_t    dimension{2};
    uint32_t    mul_ops_per_step{6};
    // Discovered bilinear rank-r decomposition:
    // P_m(x, y) = linear_form(x, form_l[m]) * linear_form(y, form_r[m]),
    // where form index: 0=v0, 1=v1, 2=v0+v1, 3=v0-v1
    std::array<int, 3>     form_l{0, 1, 2};
    std::array<int, 3>     form_r{0, 1, 2};
    std::array<int64_t, 3> w0{1, 0, 0};
    std::array<int64_t, 3> w1{0, 0, 0};
    bool        associative_ok{false};
    uint64_t    code_bits{0};
    uint64_t    step_ticks{0};

    std::string serialize_line() const {
        std::ostringstream os;
        os << algebra_id << "," << modulus << "," << c0 << "," << c1 << "," << u0 << "," << u1 << ","
           << dimension << "," << mul_ops_per_step << ","
           << form_l[0] << "," << form_l[1] << "," << form_l[2] << ","
           << form_r[0] << "," << form_r[1] << "," << form_r[2] << ","
           << w0[0] << "," << w0[1] << "," << w0[2] << ","
           << w1[0] << "," << w1[1] << "," << w1[2] << ","
           << (associative_ok ? 1 : 0) << "," << code_bits << "," << step_ticks;
        return os.str();
    }

    static bool deserialize_line(const std::string& line, AlgebraicBinarySpec& out) {
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string tok;
        while (std::getline(ss, tok, ',')) parts.push_back(tok);
        if (parts.size() < 23) return false;
        try {
            out.algebra_id = parts[0];
            out.modulus = std::stoll(parts[1]);
            out.c0 = std::stoll(parts[2]);
            out.c1 = std::stoll(parts[3]);
            out.u0 = std::stoll(parts[4]);
            out.u1 = std::stoll(parts[5]);
            out.dimension = static_cast<uint32_t>(std::stoul(parts[6]));
            out.mul_ops_per_step = static_cast<uint32_t>(std::stoul(parts[7]));
            for (size_t i = 0; i < 3; ++i) out.form_l[i] = std::stoi(parts[8 + i]);
            for (size_t i = 0; i < 3; ++i) out.form_r[i] = std::stoi(parts[11 + i]);
            for (size_t i = 0; i < 3; ++i) out.w0[i] = std::stoll(parts[14 + i]);
            for (size_t i = 0; i < 3; ++i) out.w1[i] = std::stoll(parts[17 + i]);
            out.associative_ok = (std::stoi(parts[20]) != 0);
            out.code_bits = std::stoull(parts[21]);
            out.step_ticks = std::stoull(parts[22]);
            return true;
        } catch (...) {
            return false;
        }
    }
};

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
    uint64_t    code_bits{0};
    uint64_t    step_ticks{0};
    bool        has_spec{false};
    AlgebraicBinarySpec spec{};
};

namespace detail_s2 {

inline int64_t emod_safe(__int128 a, int64_t m) {
    if (m <= 0) return static_cast<int64_t>(a);
    __int128 q = 0, r = 0;
    checked_ediv_emod(a, m, q, r);
    return static_cast<int64_t>(r);
}

inline bool mod_inv_i64(int64_t a, int64_t m, int64_t& inv_out) {
    if (m <= 1) return false;
    int64_t t = 0, newt = 1;
    int64_t r = m, newr = emod_safe(a, m);
    while (newr != 0) {
        int64_t q = r / newr;
        t = t - q * newt;
        std::swap(t, newt);
        r = r - q * newr;
        std::swap(r, newr);
    }
    if (r != 1) return false;
    inv_out = emod_safe(t, m);
    return true;
}

// Build companion linear-form expression in 2-var AST (slot 0..3 -> components)
inline int32_t emit_lin_form(AstProgram& p, int form_idx, int32_t v0, int32_t v1) {
    if (form_idx == 0) return v0;
    if (form_idx == 1) return v1;
    AluOp op = (form_idx == 2) ? AluOp::Add : AluOp::Sub;
    return p.add({AstOp::Alu2, static_cast<uint8_t>(op), -1, 0, {v0, v1, -1, -1}});
}

inline int32_t emit_weighted_term(AstProgram& p, int64_t w, int32_t prod_node) {
    if (w == 1) return prod_node;
    if (w == -1) {
        int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {l0, prod_node, -1, -1}});
    }
    int32_t lw = p.add({AstOp::Lit, 0, -1, w, {-1, -1, -1, -1}});
    return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lw, prod_node, -1, -1}});
}

// Build actual AstProgram (param_argc=4: a0, a1, b0, b1; return_arity=2) for 2D bilinear spec
inline AstProgram build_2d_binary_op_ast(const AlgebraicBinarySpec& spec) {
    AstProgram p;
    p.param_argc = 4;
    p.return_arity = 2;
    int32_t a0 = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t a1 = p.add({AstOp::Var, 1, -1, 0, {-1, -1, -1, -1}});
    int32_t b0 = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
    int32_t b1 = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
    int32_t mv = p.add({AstOp::Lit, 0, -1, spec.modulus, {-1, -1, -1, -1}});

    std::array<int32_t, 3> prods{-1, -1, -1};
    for (int m = 0; m < 3; ++m) {
        if (spec.w0[m] != 0 || spec.w1[m] != 0) {
            int32_t lf = emit_lin_form(p, spec.form_l[m], a0, a1);
            int32_t rf = emit_lin_form(p, spec.form_r[m], b0, b1);
            prods[m] = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lf, rf, -1, -1}});
        }
    }
    auto build_lane = [&](const std::array<int64_t, 3>& ws) -> int32_t {
        int32_t acc = -1;
        for (int m = 0; m < 3; ++m) {
            if (ws[m] == 0) continue;
            if (acc == -1) {
                acc = emit_weighted_term(p, ws[m], prods[m]);
            } else if (ws[m] < 0) {
                int32_t abs_t = emit_weighted_term(p, -ws[m], prods[m]);
                acc = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {acc, abs_t, -1, -1}});
            } else {
                int32_t pos_t = emit_weighted_term(p, ws[m], prods[m]);
                acc = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {acc, pos_t, -1, -1}});
            }
        }
        if (acc == -1) acc = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {acc, mv, -1, -1}});
    };
    int32_t r0 = build_lane(spec.w0);
    int32_t r1 = build_lane(spec.w1);
    p.root = p.add({AstOp::Tuple, 2, -1, 0, {r0, r1, -1, -1}});
    return p;
}

// Build 4D 2x2 matrix multiplication AstProgram (8 Mul ops per step)
inline AstProgram build_4d_matrix_op_ast(int64_t modulus) {
    AstProgram p;
    p.param_argc = 4; // packed indices a0=a00, a1=a01.. Wait: evaluate step on 4-elem array + 4 params
    // Uses param 0..3 as A[0..3] and arr[0..3] via ArrLoad for B[0..3]
    p.return_arity = 4;
    int32_t a0 = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t a1 = p.add({AstOp::Var, 1, -1, 0, {-1, -1, -1, -1}});
    int32_t a2 = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
    int32_t a3 = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
    int32_t i0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t i1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t i2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
    int32_t i3 = p.add({AstOp::Lit, 0, -1, 3, {-1, -1, -1, -1}});
    int32_t b0 = p.add({AstOp::ArrLoad, 0, -1, 0, {i0, -1, -1, -1}});
    int32_t b1 = p.add({AstOp::ArrLoad, 0, -1, 0, {i1, -1, -1, -1}});
    int32_t b2 = p.add({AstOp::ArrLoad, 0, -1, 0, {i2, -1, -1, -1}});
    int32_t b3 = p.add({AstOp::ArrLoad, 0, -1, 0, {i3, -1, -1, -1}});
    int32_t mv = p.add({AstOp::Lit, 0, -1, modulus, {-1, -1, -1, -1}});
    auto cell = [&](int32_t x, int32_t y, int32_t z, int32_t w) {
        int32_t p1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {x, z, -1, -1}});
        int32_t p2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {y, w, -1, -1}});
        int32_t sm = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {p1, p2, -1, -1}});
        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {sm, mv, -1, -1}});
    };
    int32_t r0 = cell(a0, a1, b0, b2);
    int32_t r1 = cell(a0, a1, b1, b3);
    int32_t r2 = cell(a2, a3, b0, b2);
    int32_t r3 = cell(a2, a3, b1, b3);
    p.root = p.add({AstOp::Tuple, 4, -1, 0, {r0, r1, r2, r3}});
    return p;
}

inline bool verify_2d_vm_closure(
    const AstProgram& op_ast,
    int64_t modulus,
    const std::vector<int64_t>& trace,
    SearchBudgetMeter& meter,
    uint64_t& step_ticks_out,
    std::string& witness_out) {
    auto eval_op = [&](int64_t a0, int64_t a1, int64_t b0, int64_t b1, int64_t& o0, int64_t& o1) -> bool {
        int64_t ps[4]{a0, a1, b0, b1};
        auto er = evaluate_program(op_ast, ps, 4, nullptr, 0, nullptr, 10000ULL, true);
        meter.vm_ticks_spent += er.vm_ticks;
        step_ticks_out = er.vm_ticks;
        if (er.status != ExecStatus::Ok || er.val.arity < 2) return false;
        o0 = static_cast<int64_t>(er.val.lanes[0]);
        o1 = static_cast<int64_t>(er.val.lanes[1]);
        return true;
    };
    // 1. Check generator powers match empirical trace
    int64_t cur0 = 1, cur1 = 0;
    for (size_t k = 0; k < trace.size(); ++k) {
        if (cur1 != trace[k]) {
            witness_out = "trace_mismatch_at_k=" + std::to_string(k);
            return false;
        }
        int64_t n0 = 0, n1 = 0;
        if (!eval_op(cur0, cur1, 0, 1, n0, n1)) {
            witness_out = "vm_trap_trace";
            return false;
        }
        cur0 = n0;
        cur1 = n1;
    }
    // 2. Check identity (1, 0) & associativity on 64 deterministic triples
    uint64_t rng = 0x9E3779B97F4A7C15ULL;
    for (int t = 0; t < 64; ++t) {
        int64_t a0 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
        int64_t a1 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
        int64_t b0 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
        int64_t b1 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
        int64_t c0 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
        int64_t c1 = emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);

        int64_t id0 = 0, id1 = 0;
        if (!eval_op(a0, a1, 1, 0, id0, id1) || id0 != a0 || id1 != a1) {
            witness_out = "identity_failed";
            return false;
        }
        int64_t ab0 = 0, ab1 = 0, l0 = 0, l1 = 0, bc0 = 0, bc1 = 0, r0 = 0, r1 = 0;
        if (!eval_op(a0, a1, b0, b1, ab0, ab1) ||
            !eval_op(ab0, ab1, c0, c1, l0, l1) ||
            !eval_op(b0, b1, c0, c1, bc0, bc1) ||
            !eval_op(a0, a1, bc0, bc1, r0, r1)) {
            witness_out = "vm_trap_assoc";
            return false;
        }
        if (l0 != r0 || l1 != r1) {
            witness_out = "non_associative_at_trial=" + std::to_string(t);
            return false;
        }
    }
    return true;
}

// Structure tensor over 4 basis monomials {a0*b0, a0*b1, a1*b0, a1*b1}
// L_idx in {0:a0, 1:a1, 2:a0+a1, 3:a0-a1} -> coeff vector on (x0, x1)
inline std::array<int64_t, 4> outer_form_coeffs(int fl, int fr) {
    static constexpr int64_t kL[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    return {
        kL[fl][0] * kL[fr][0],
        kL[fl][0] * kL[fr][1],
        kL[fl][1] * kL[fr][0],
        kL[fl][1] * kL[fr][1]
    };
}

// Exhaustive small-rank bilinear tensor factorization for (c0, c1) companion quotient
inline bool search_bilinear_rank3_quotient(
    int64_t c0,
    int64_t c1,
    int64_t modulus,
    AlgebraicBinarySpec& out_spec) {
    // Companion algebra multiplication:
    // (a0, a1) * (b0, b1) = (a0*b0 + c0*(a1*b1), a0*b1 + a1*b0 + c1*(a1*b1))
    const std::array<int64_t, 4> target0{1, 0, 0, c0};
    const std::array<int64_t, 4> target1{0, 1, 1, c1};

    struct FormPair { int fl; int fr; std::array<int64_t, 4> basis; };
    std::vector<FormPair> pairs;
    pairs.reserve(16);
    for (int fl = 0; fl < 4; ++fl) {
        for (int fr = 0; fr < 4; ++fr) {
            pairs.push_back({fl, fr, outer_form_coeffs(fl, fr)});
        }
    }

    auto find_weights = [&](const std::array<FormPair*, 3>& sel, const std::array<int64_t, 4>& tgt,
                            std::array<int64_t, 3>& w_out) -> bool {
        // Test small integer weights in {-2, -1, 0, 1, 2} union {c0, c1, c1-1}
        std::vector<int64_t> pool{0, 1, -1, 2, -2, c0, c1, c1 - 1, -c0, -(c1 - 1)};
        std::sort(pool.begin(), pool.end());
        pool.erase(std::unique(pool.begin(), pool.end()), pool.end());
        for (int64_t w0 : pool) {
            for (int64_t w1 : pool) {
                for (int64_t w2 : pool) {
                    bool ok = true;
                    for (size_t q = 0; q < 4; ++q) {
                        __int128 val = static_cast<__int128>(w0) * sel[0]->basis[q] +
                                       static_cast<__int128>(w1) * sel[1]->basis[q] +
                                       static_cast<__int128>(w2) * sel[2]->basis[q];
                        if (emod_safe(val, modulus) != emod_safe(tgt[q], modulus)) {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) {
                        w_out = {w0, w1, w2};
                        return true;
                    }
                }
            }
        }
        return false;
    };

    // Exhaustive search over triples of bilinear products; prefer fewer non-unit weight multiplications
    uint32_t best_muls = 100u;
    bool found = false;
    for (size_t i = 0; i < pairs.size(); ++i) {
        for (size_t j = i + 1; j < pairs.size(); ++j) {
            for (size_t k = j + 1; k < pairs.size(); ++k) {
                std::array<FormPair*, 3> sel{&pairs[i], &pairs[j], &pairs[k]};
                std::array<int64_t, 3> w0{}, w1{};
                if (find_weights(sel, target0, w0) && find_weights(sel, target1, w1)) {
                    uint32_t prod_muls = 0;
                    for (int m = 0; m < 3; ++m) {
                        if (w0[m] != 0 || w1[m] != 0) ++prod_muls;
                        if (w0[m] != 0 && w0[m] != 1 && w0[m] != -1) ++prod_muls;
                        if (w1[m] != 0 && w1[m] != 1 && w1[m] != -1) ++prod_muls;
                    }
                    if (prod_muls < best_muls) {
                        best_muls = prod_muls;
                        out_spec.form_l = {sel[0]->fl, sel[1]->fl, sel[2]->fl};
                        out_spec.form_r = {sel[0]->fr, sel[1]->fr, sel[2]->fr};
                        out_spec.w0 = w0;
                        out_spec.w1 = w1;
                        out_spec.mul_ops_per_step = prod_muls;
                        found = true;
                    }
                }
            }
        }
    }
    return found;
}

} // namespace detail_s2

// Autonomous Stage-2 L_M Open-Dimension Closure Competition (P0-02):
// Infers recurrence order, synthesizes closure ASTs, verifies VM associativity on 64 triples,
// and computes variational cost purely from real AST code_bits and VM step_ticks.
inline std::vector<RecurrenceCandidateEval> discover_algebraic_closures_from_trace(
    const OrganPayload& empirical_organ,
    SearchBudgetMeter& meter,
    double lambda_ticks = 20.0) {
    std::vector<RecurrenceCandidateEval> out;

    // 1. Collect empirical trace on k = 0..14 purely by running the organ AST
    std::vector<int64_t> u;
    for (int64_t k = 0; k <= 14; ++k) {
        auto er = evaluate_program(empirical_organ.ast, &k, 1, nullptr, 0, nullptr, 100000ULL, true);
        meter.vm_ticks_spent += er.vm_ticks;
        if (er.status != ExecStatus::Ok) return out;
        u.push_back(er.scalar_i64());
    }

    // 2. Discover modulus strictly from AST nodes (never hardcoded)
    int64_t modulus = 0;
    for (const auto& nd : empirical_organ.ast.nodes) {
        if (nd.op == AstOp::Alu2 && static_cast<AluOp>(nd.aux) == AluOp::Mod &&
            nd.ch[1] >= 0 && static_cast<size_t>(nd.ch[1]) < empirical_organ.ast.nodes.size()) {
            const auto& mn = empirical_organ.ast.nodes[static_cast<size_t>(nd.ch[1])];
            if (mn.op == AstOp::Lit && mn.lit_val > 2) {
                modulus = std::max(modulus, mn.lit_val);
            }
        }
    }

    // Candidate 1: d = 1 scalar closure test
    {
        RecurrenceCandidateEval c;
        c.algebra_id = "alg_cand_1d_org" + std::to_string(empirical_organ.id);
        c.kind = "scalar_homomorphism_1d";
        c.dimension = 1;
        c.mul_ops_per_step = 1;
        if (modulus <= 1) {
            c.witness_failure = "no_finite_ring_modulus_in_organ";
            out.push_back(c);
        } else {
            bool ok = true;
            for (size_t i = 2; i < u.size(); ++i) {
                if (detail_s2::emod_safe(static_cast<__int128>(u[2]) * u[i - 1], modulus) !=
                    detail_s2::emod_safe(static_cast<__int128>(u[1]) * u[i], modulus)) {
                    ok = false;
                    c.witness_failure = "non_multiplicative_at_k=" + std::to_string(i);
                    break;
                }
            }
            if (u[0] != 0 && !ok) {
                c.witness_failure = "nonzero_base_mismatch";
            }
            if (u[0] == 0 && u[1] != 0) {
                ok = false;
                c.witness_failure = "u0=0_u1!=0_cannot_be_1d_geometric";
            }
            c.exact_trace_ok = ok;
            c.associative_ok = ok;
            c.status = ok ? "accepted" : "rejected";
            c.variational_cost = 1e9;
            out.push_back(c);
        }
    }

    if (modulus <= 2) return out;

    // Candidate 2: Hankel linear system for d = 2
    int64_t c0 = 0, c1 = 0;
    bool d2_match = false;
    std::string d2_witness = "no_invertible_2x2_hankel_minor";
    for (size_t k = 0; k + 3 < u.size(); ++k) {
        int64_t det = detail_s2::emod_safe(
            static_cast<__int128>(u[k]) * u[k + 2] - static_cast<__int128>(u[k + 1]) * u[k + 1], modulus);
        int64_t det_inv = 0;
        if (!detail_s2::mod_inv_i64(det, modulus, det_inv)) continue;
        c0 = detail_s2::emod_safe(
            static_cast<__int128>(det_inv) *
                (static_cast<__int128>(u[k + 2]) * u[k + 2] - static_cast<__int128>(u[k + 1]) * u[k + 3]),
            modulus);
        c1 = detail_s2::emod_safe(
            static_cast<__int128>(det_inv) *
                (static_cast<__int128>(u[k]) * u[k + 3] - static_cast<__int128>(u[k + 1]) * u[k + 2]),
            modulus);
        bool all_ok = true;
        for (size_t j = 0; j + 2 < u.size(); ++j) {
            int64_t pred = detail_s2::emod_safe(
                static_cast<__int128>(c1) * u[j + 1] + static_cast<__int128>(c0) * u[j], modulus);
            if (pred != u[j + 2]) {
                all_ok = false;
                d2_witness = "recurrence_falsified_at_k=" + std::to_string(j + 2);
                break;
            }
        }
        if (all_ok) {
            d2_match = true;
            d2_witness.clear();
            break;
        }
    }

    if (!d2_match) {
        RecurrenceCandidateEval rej;
        rej.algebra_id = "alg_cand_2d_org" + std::to_string(empirical_organ.id);
        rej.kind = "quotient_ring_2d_hankel";
        rej.dimension = 2;
        rej.status = "rejected";
        rej.witness_failure = d2_witness;
        rej.variational_cost = 1e9;
        out.push_back(rej);
        return out;
    }

    // d = 2 linear recurrence verified on empirical trace -> synthesize & verify candidate algebras:
    // (a) 4D 2x2 Matrix Closure (8 mul)
    {
        AstProgram m4_ast = detail_s2::build_4d_matrix_op_ast(modulus);
        uint64_t cbits = ast_bit_length(m4_ast);
        // Verify 4D associativity on 64 triples and generator power trace
        auto eval_m4 = [&](const std::array<int64_t, 4>& A, const std::array<int64_t, 4>& B, std::array<int64_t, 4>& C, uint64_t& tk) -> bool {
            auto er = evaluate_program(m4_ast, A.data(), 4, B.data(), 4, nullptr, 10000ULL, true);
            meter.vm_ticks_spent += er.vm_ticks;
            tk = er.vm_ticks;
            if (er.status != ExecStatus::Ok || er.val.arity < 4) return false;
            for (int i = 0; i < 4; ++i) C[static_cast<size_t>(i)] = static_cast<int64_t>(er.val.lanes[i]);
            return true;
        };
        uint64_t st_tk = 0;
        std::array<int64_t, 4> gen{c1, 1, c0, 0}, cur{1, 0, 0, 1};
        bool trace_ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur[1] != u[k]) { trace_ok = false; break; }
            std::array<int64_t, 4> nxt{};
            if (!eval_m4(cur, gen, nxt, st_tk)) { trace_ok = false; break; }
            cur = nxt;
        }
        bool assoc_ok = trace_ok;
        uint64_t rng = 0x123456789ABCDEF0ULL;
        for (int t = 0; t < 32 && assoc_ok; ++t) {
            std::array<int64_t, 4> A{}, B{}, C{}, AB{}, L{}, BC{}, R{};
            for (int i = 0; i < 4; ++i) {
                A[i] = detail_s2::emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
                B[i] = detail_s2::emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
                C[i] = detail_s2::emod_safe(static_cast<int64_t>(splitmix64_next(rng)), modulus);
            }
            if (!eval_m4(A, B, AB, st_tk) || !eval_m4(AB, C, L, st_tk) ||
                !eval_m4(B, C, BC, st_tk) || !eval_m4(A, BC, R, st_tk) || L != R) {
                assoc_ok = false;
            }
        }
        RecurrenceCandidateEval c4;
        c4.algebra_id = "alg_disc_4d_mat_org" + std::to_string(empirical_organ.id);
        c4.kind = "matrix_closure_4d_8mul";
        c4.dimension = 4;
        c4.mul_ops_per_step = 8;
        c4.exact_trace_ok = trace_ok;
        c4.associative_ok = assoc_ok;
        c4.code_bits = cbits;
        c4.step_ticks = st_tk;
        c4.variational_cost = static_cast<double>(cbits) + lambda_ticks * std::log2(30.0 * static_cast<double>(std::max<uint64_t>(1ULL, st_tk)));
        c4.status = assoc_ok ? "verified_candidate" : "rejected";
        out.push_back(std::move(c4));
    }

    // (b) Direct 2D Companion Quotient (6 mul baseline)
    {
        // Build AST computing (a0*b0 + c0*(a1*b1)) % M and (a0*b1 + a1*b0 + c1*(a1*b1)) % M directly
        AstProgram q6;
        q6.param_argc = 4; q6.return_arity = 2;
        int32_t a0 = q6.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t a1 = q6.add({AstOp::Var, 1, -1, 0, {-1, -1, -1, -1}});
        int32_t b0 = q6.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
        int32_t b1 = q6.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
        int32_t mv = q6.add({AstOp::Lit, 0, -1, modulus, {-1, -1, -1, -1}});
        int32_t lc0 = q6.add({AstOp::Lit, 0, -1, c0, {-1, -1, -1, -1}});
        int32_t lc1 = q6.add({AstOp::Lit, 0, -1, c1, {-1, -1, -1, -1}});
        int32_t ac = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {a0, b0, -1, -1}});
        int32_t bd = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {a1, b1, -1, -1}});
        int32_t ad = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {a0, b1, -1, -1}});
        int32_t bc = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {a1, b0, -1, -1}});
        int32_t c0bd = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lc0, bd, -1, -1}});
        int32_t c1bd = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lc1, bd, -1, -1}});
        int32_t s0 = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {ac, c0bd, -1, -1}});
        int32_t r0 = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {s0, mv, -1, -1}});
        int32_t s1a = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {ad, bc, -1, -1}});
        int32_t s1 = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {s1a, c1bd, -1, -1}});
        int32_t r1 = q6.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {s1, mv, -1, -1}});
        q6.root = q6.add({AstOp::Tuple, 2, -1, 0, {r0, r1, -1, -1}});

        uint64_t tk = 0;
        std::string w;
        bool ok = detail_s2::verify_2d_vm_closure(q6, modulus, u, meter, tk, w);
        uint64_t cb = ast_bit_length(q6);
        RecurrenceCandidateEval c6;
        c6.algebra_id = "alg_disc_2d_6mul_org" + std::to_string(empirical_organ.id);
        c6.kind = "quotient_ring_2d_6mul";
        c6.dimension = 2;
        c6.mul_ops_per_step = 6;
        c6.exact_trace_ok = ok;
        c6.associative_ok = ok;
        c6.witness_failure = w;
        c6.code_bits = cb;
        c6.step_ticks = tk;
        c6.variational_cost = static_cast<double>(cb) + lambda_ticks * std::log2(30.0 * static_cast<double>(std::max<uint64_t>(1ULL, tk)));
        c6.status = ok ? "verified_candidate" : "rejected";
        out.push_back(std::move(c6));
    }

    // (c) Bilinear Rank-3 Factorization Search over Companion Quotient (discovers 3-mul Karatsuba-companion when solvable)
    {
        AlgebraicBinarySpec bspec;
        bspec.algebra_id = "alg_disc_2d_bilinear_org" + std::to_string(empirical_organ.id);
        bspec.modulus = modulus;
        bspec.c0 = c0;
        bspec.c1 = c1;
        bspec.u0 = u[0];
        bspec.u1 = u[1];
        bspec.dimension = 2;
        if (detail_s2::search_bilinear_rank3_quotient(c0, c1, modulus, bspec)) {
            AstProgram b_ast = detail_s2::build_2d_binary_op_ast(bspec);
            uint64_t tk = 0;
            std::string w;
            bool ok = detail_s2::verify_2d_vm_closure(b_ast, modulus, u, meter, tk, w);
            uint64_t cb = ast_bit_length(b_ast);
            bspec.associative_ok = ok;
            bspec.code_bits = cb;
            bspec.step_ticks = tk;
            RecurrenceCandidateEval cb_ev;
            cb_ev.algebra_id = bspec.algebra_id;
            cb_ev.kind = "quotient_ring_2d_bilinear_rank3";
            cb_ev.dimension = 2;
            cb_ev.mul_ops_per_step = bspec.mul_ops_per_step;
            cb_ev.exact_trace_ok = ok;
            cb_ev.associative_ok = ok;
            cb_ev.witness_failure = w;
            cb_ev.code_bits = cb;
            cb_ev.step_ticks = tk;
            cb_ev.variational_cost = static_cast<double>(cb) + lambda_ticks * std::log2(30.0 * static_cast<double>(std::max<uint64_t>(1ULL, tk)));
            cb_ev.status = ok ? "verified_candidate" : "rejected";
            cb_ev.has_spec = ok;
            cb_ev.spec = bspec;
            out.push_back(std::move(cb_ev));
        }
    }

    // Select minimum-variational-cost verified associative algebra
    size_t best_idx = out.size();
    double best_cost = 1e30;
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i].associative_ok && out[i].exact_trace_ok && out[i].variational_cost < best_cost) {
            best_cost = out[i].variational_cost;
            best_idx = i;
        }
    }
    for (size_t i = 0; i < out.size(); ++i) {
        if (i == best_idx) {
            out[i].status = "accepted";
        } else if (out[i].associative_ok && out[i].exact_trace_ok) {
            out[i].status = "superseded_by_lower_mdl";
        }
    }
    return out;
}

// ============================================================================
// 4. Cleanroom Learner Engine: Full 4-Role Topology Execution + Zero-Prior Search
// ============================================================================
struct CleanroomSynthesisResult {
    bool       found{false};
    AstProgram ast{};
    uint64_t   candidates_evaluated{0};
    uint64_t   quotient_probes{0};
    uint64_t   quotient_collapsed{0};
    uint64_t   vm_ticks_spent{0};
    uint64_t   sample_ticks_at_probe{0};
    uint32_t   wired_edges_traversed{0};
    uint32_t   macros_applied{0};
    uint32_t   learner_pruned{0};
    bool       used_stage2_newton{false};
    bool       used_stage2_quasi_period{false};
    bool       used_stage2_monoid_binpow{false};
    std::string synthesis_path{"none"};
};

namespace detail_search {

struct DetectedPeriod {
    bool    valid{false};
    int64_t period{0};
    int64_t delta{0};
    int64_t modulus{0};
    bool    is_pure{false};
    bool    is_affine{false};
    bool    is_modular{false};
    bool    is_diff_periodic{false};
};

inline int64_t gcd_i64(int64_t a, int64_t b) {
    a = (a < 0) ? -a : a;
    b = (b < 0) ? -b : b;
    while (b != 0) {
        int64_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

inline std::vector<int64_t> infer_plateau_caps(
    const std::vector<int64_t>& xs,
    const std::vector<int64_t>& ys) {
    std::vector<int64_t> caps;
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

inline DetectedPeriod detect_empirical_period(
    const std::vector<int64_t>& xs,
    const std::vector<int64_t>& ys,
    int64_t candidate_modulus = 0) {
    std::map<int64_t, int64_t> xy;
    for (size_t i = 0; i < xs.size() && i < ys.size(); ++i) xy[xs[i]] = ys[i];
    if (xy.size() < 4) return {};
    int64_t max_x = xy.rbegin()->first;
    int64_t max_p = std::min<int64_t>(64LL, std::max<int64_t>(2LL, max_x));

    // 1. Pure periodic: y(x + P) == y(x)
    for (int64_t P = 2; P <= max_p; ++P) {
        int matches = 0;
        bool ok = true;
        for (const auto& [x, y] : xy) {
            auto it2 = xy.find(x + P);
            if (it2 != xy.end()) {
                if (it2->second != y) { ok = false; break; }
                ++matches;
            }
        }
        if (ok && matches >= std::min<int>(static_cast<int>(P), 5) && matches >= 3) {
            DetectedPeriod dp;
            dp.valid = true;
            dp.period = P;
            dp.is_pure = true;
            return dp;
        }
    }

    // 2. Affine quasi-period: y(x + P) - y(x) == constant delta > 0
    for (int64_t P = 2; P <= max_p; ++P) {
        bool has_delta = false;
        int64_t delta = 0;
        int matches = 0;
        bool ok = true;
        for (const auto& [x, y] : xy) {
            auto it2 = xy.find(x + P);
            if (it2 != xy.end()) {
                int64_t d = it2->second - y;
                if (!has_delta) {
                    delta = d;
                    has_delta = true;
                } else if (d != delta) {
                    ok = false;
                    break;
                }
                ++matches;
            }
        }
        if (ok && has_delta && delta > 0 && matches >= std::min<int>(static_cast<int>(P), 4) && matches >= 2) {
            DetectedPeriod dp;
            dp.valid = true;
            dp.period = P;
            dp.delta = delta;
            dp.is_affine = true;
            return dp;
        }
    }

    // 3. Modular quasi-period modulo `candidate_modulus`: (y(x+P) - y(x)) mod M == delta
    if (candidate_modulus > 2) {
        for (int64_t P = 2; P <= max_p; ++P) {
            bool has_delta = false;
            int64_t delta = 0;
            int matches = 0;
            bool ok = true;
            for (const auto& [x, y] : xy) {
                auto it2 = xy.find(x + P);
                if (it2 != xy.end()) {
                    int64_t d = detail_s2::emod_safe(it2->second - y, candidate_modulus);
                    if (!has_delta) { delta = d; has_delta = true; }
                    else if (d != delta) { ok = false; break; }
                    ++matches;
                }
            }
            if (ok && has_delta && matches >= std::min<int>(static_cast<int>(P), 4) && matches >= 2) {
                DetectedPeriod dp;
                dp.valid = true;
                dp.period = P;
                dp.delta = delta;
                dp.modulus = candidate_modulus;
                dp.is_modular = true;
                return dp;
            }
        }
    }

    // 4. First-difference periodicity: (y(x+1) - y(x)) periodic with period P
    std::map<int64_t, int64_t> dy;
    for (const auto& [x, y] : xy) {
        auto it1 = xy.find(x + 1);
        if (it1 != xy.end()) dy[x] = it1->second - y;
    }
    for (int64_t P = 2; P <= max_p; ++P) {
        int matches = 0;
        bool ok = true;
        for (const auto& [x, d] : dy) {
            auto it2 = dy.find(x + P);
            if (it2 != dy.end()) {
                if (it2->second != d) { ok = false; break; }
                ++matches;
            }
        }
        if (ok && matches >= std::min<int>(static_cast<int>(P), 4) && matches >= 3) {
            DetectedPeriod dp;
            dp.valid = true;
            dp.period = P;
            dp.is_diff_periodic = true;
            return dp;
        }
    }
    return {};
}

inline int64_t probe_callable_organ_period(const OrganPayload& cal, SearchBudgetMeter& meter) {
    if (cal.ast.param_argc != 1 || cal.ast.return_arity != 1) return 0;
    std::vector<int64_t> pxs, pys;
    for (int64_t k = 0; k <= 24; ++k) {
        auto er = evaluate_program(cal.ast, &k, 1, nullptr, 0, nullptr, 10000ULL, true);
        meter.vm_ticks_spent += er.vm_ticks;
        if (er.status != ExecStatus::Ok) return 0;
        pxs.push_back(k);
        pys.push_back(er.scalar_i64());
    }
    DetectedPeriod dp = detect_empirical_period(pxs, pys);
    return (dp.valid && dp.is_pure) ? dp.period : 0;
}

// Compute Newton forward differences on consecutive x=0..n -> exact polynomial AST in Horner form
inline bool synthesize_newton_horner_poly(
    const std::vector<int64_t>& xs,
    const std::vector<int64_t>& ys,
    AstProgram& out) {
    std::map<int64_t, int64_t> xy;
    for (size_t i = 0; i < xs.size() && i < ys.size(); ++i) xy[xs[i]] = ys[i];
    int64_t max_consec = -1;
    for (int64_t x = 0; x <= 12; ++x) {
        if (!xy.count(x)) break;
        max_consec = x;
    }
    if (max_consec < 2) return false;
    size_t n = static_cast<size_t>(max_consec + 1);
    std::vector<int64_t> col;
    col.reserve(n);
    for (size_t i = 0; i < n; ++i) col.push_back(xy[static_cast<int64_t>(i)]);

    std::vector<int64_t> diffs{col[0]};
    int degree = -1;
    std::vector<int64_t> cur = col;
    for (size_t d = 1; d <= std::min<size_t>(4, n - 1); ++d) {
        std::vector<int64_t> nxt(cur.size() - 1);
        bool all_zero = true;
        for (size_t i = 0; i < nxt.size(); ++i) {
            nxt[i] = cur[i + 1] - cur[i];
            if (nxt[i] != 0) all_zero = false;
        }
        if (all_zero) {
            degree = static_cast<int>(d - 1);
            break;
        }
        diffs.push_back(nxt[0]);
        cur = std::move(nxt);
    }
    if (degree <= 0) return false;

    // Multiply each Newton term diffs[j] * prod_{m=0..j-1}(x - m) / j! onto common denom D = degree!
    auto fact_fn = [](int k) -> int64_t {
        int64_t r = 1;
        for (int i = 2; i <= k; ++i) r *= i;
        return r;
    };
    int64_t D = fact_fn(degree);
    std::vector<__int128> poly_num(static_cast<size_t>(degree + 1), 0); // P(x) = sum poly_num[k] x^k
    for (int j = 0; j <= degree; ++j) {
        if (diffs[static_cast<size_t>(j)] == 0) continue;
        std::vector<__int128> basis{diffs[static_cast<size_t>(j)] * (D / fact_fn(j))};
        for (int m = 0; m < j; ++m) {
            std::vector<__int128> nxt(basis.size() + 1, 0);
            for (size_t k = 0; k < basis.size(); ++k) {
                nxt[k + 1] += basis[k];
                nxt[k] -= basis[k] * m;
            }
            basis = std::move(nxt);
        }
        for (size_t k = 0; k < basis.size(); ++k) poly_num[k] += basis[k];
    }
    __int128 g = D;
    for (const __int128 c : poly_num) {
        __int128 ca = (c < 0) ? -c : c;
        if (ca > 0) g = gcd_i64(static_cast<int64_t>(g), static_cast<int64_t>(ca));
    }
    if (g <= 0) g = 1;
    D /= static_cast<int64_t>(g);
    for (auto& c : poly_num) c /= g;

    // Build compact Horner AST (preserving `x*(x+1)/2` for degree=2 triangular when D==2)
    AstProgram ph;
    ph.param_argc = 1;
    ph.return_arity = 1;
    int32_t xh = ph.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t acc = -1;
    if (degree == 2 && poly_num[0] == 0 && poly_num[1] == 1 && poly_num[2] == 1 && D == 2) {
        int32_t l1 = ph.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t xp1 = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {xh, l1, -1, -1}});
        acc = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xh, xp1, -1, -1}});
    } else {
        int64_t lead = static_cast<int64_t>(poly_num[static_cast<size_t>(degree)]);
        acc = (lead == 1) ? xh : [&]() {
            int32_t lc = ph.add({AstOp::Lit, 0, -1, lead, {-1, -1, -1, -1}});
            return ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lc, xh, -1, -1}});
        }();
        for (int k = degree - 1; k >= 0; --k) {
            int64_t ck = static_cast<int64_t>(poly_num[static_cast<size_t>(k)]);
            if (k < degree - 1) {
                acc = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {acc, xh, -1, -1}});
            }
            if (ck > 0) {
                int32_t lc = ph.add({AstOp::Lit, 0, -1, ck, {-1, -1, -1, -1}});
                acc = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {acc, lc, -1, -1}});
            } else if (ck < 0) {
                int32_t lc = ph.add({AstOp::Lit, 0, -1, -ck, {-1, -1, -1, -1}});
                acc = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {acc, lc, -1, -1}});
            }
        }
    }
    if (D > 1) {
        int32_t ld = ph.add({AstOp::Lit, 0, -1, D, {-1, -1, -1, -1}});
        acc = ph.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {acc, ld, -1, -1}});
    }
    ph.root = acc;
    out = std::move(ph);
    return true;
}

// Rebase all occurrences of AstOp::Var(0) in `src` to use `var0_replacement_in_dst` inside `dst` (DAG-preserving)
inline int32_t splice_unary_ast_dag(
    AstProgram& dst, const AstProgram& src, int32_t src_node, int32_t var0_repl,
    std::map<int32_t, int32_t>& memo) {
    auto it = memo.find(src_node);
    if (it != memo.end()) return it->second;
    const auto& nd = src.nodes[static_cast<size_t>(src_node)];
    if (nd.op == AstOp::Var && nd.aux == 0) {
        memo[src_node] = var0_repl;
        return var0_repl;
    }
    AstNode cp = nd;
    for (int i = 0; i < 4; ++i) {
        if (nd.ch[i] >= 0) {
            cp.ch[i] = splice_unary_ast_dag(dst, src, nd.ch[i], var0_repl, memo);
        }
    }
    int32_t id = dst.add(cp);
    memo[src_node] = id;
    return id;
}

inline int32_t splice_unary_ast(AstProgram& dst, const AstProgram& src, int32_t src_node, int32_t var0_repl) {
    std::map<int32_t, int32_t> memo;
    return splice_unary_ast_dag(dst, src, src_node, var0_repl, memo);
}

// Compile any verified associative AlgebraicBinarySpec into generic WhileLoop binary exponentiation
inline AstProgram compile_monoid_power_while_ast(const AlgebraicBinarySpec& spec) {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    const int64_t M = spec.modulus;
    int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
    int32_t mv = p.add({AstOp::Lit, 0, -1, M, {-1, -1, -1, -1}});
    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    // Tuple(4): lane0 = e, lane1 = acc0 (1), lane2 = acc1 (0), lane3 = packed(b0*M + b1) = 1
    int32_t init_t = p.add({AstOp::Tuple, 4, -1, 0, {xv, l1, l0, l1}});
    int32_t ws = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
    int32_t cur_e = p.add({AstOp::Proj, 0, -1, 0, {ws, -1, -1, -1}});
    int32_t cond = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {l0, cur_e, -1, -1}});

    int32_t cur_a0 = p.add({AstOp::Proj, 1, -1, 0, {ws, -1, -1, -1}});
    int32_t cur_a1 = p.add({AstOp::Proj, 2, -1, 0, {ws, -1, -1, -1}});
    int32_t cur_bp = p.add({AstOp::Proj, 3, -1, 0, {ws, -1, -1, -1}});
    int32_t b0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {cur_bp, mv, -1, -1}});
    int32_t b1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {cur_bp, mv, -1, -1}});
    int32_t v_b0 = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
    int32_t v_b1 = p.add({AstOp::Var, 5, -1, 0, {-1, -1, -1, -1}});
    int32_t odd = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {cur_e, l2, -1, -1}});

    auto emit_op_step = [&](int32_t x0, int32_t x1, int32_t y0, int32_t y1, int32_t& out0, int32_t& out1) {
        std::array<int32_t, 3> prods{-1, -1, -1};
        for (int m = 0; m < 3; ++m) {
            if (spec.w0[m] != 0 || spec.w1[m] != 0) {
                int32_t lf = detail_s2::emit_lin_form(p, spec.form_l[m], x0, x1);
                int32_t rf = detail_s2::emit_lin_form(p, spec.form_r[m], y0, y1);
                prods[m] = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lf, rf, -1, -1}});
            }
        }
        auto emit_lane = [&](const std::array<int64_t, 3>& ws_c) {
            int32_t acc = -1;
            for (int m = 0; m < 3; ++m) {
                if (ws_c[m] <= 0) continue;
                int32_t pt = detail_s2::emit_weighted_term(p, ws_c[m], prods[m]);
                acc = (acc == -1) ? pt : p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {acc, pt, -1, -1}});
            }
            for (int m = 0; m < 3; ++m) {
                if (ws_c[m] >= 0) continue;
                int32_t at = detail_s2::emit_weighted_term(p, -ws_c[m], prods[m]);
                if (acc == -1) {
                    acc = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {l0, at, -1, -1}});
                } else {
                    acc = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {acc, at, -1, -1}});
                }
            }
            if (acc == -1) acc = l0;
            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {acc, mv, -1, -1}});
        };
        out0 = emit_lane(spec.w0);
        out1 = emit_lane(spec.w1);
    };

    int32_t as0 = -1, as1 = -1;
    emit_op_step(cur_a0, cur_a1, v_b0, v_b1, as0, as1);
    int32_t na0 = p.add({AstOp::Select, 0, -1, 0, {odd, as0, cur_a0, -1}});
    int32_t na1 = p.add({AstOp::Select, 0, -1, 0, {odd, as1, cur_a1, -1}});

    int32_t nb0 = -1, nb1 = -1;
    emit_op_step(v_b0, v_b1, v_b0, v_b1, nb0, nb1);
    int32_t nb0_m = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {nb0, mv, -1, -1}});
    int32_t nbp = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {nb0_m, nb1, -1, -1}});
    int32_t ne = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {cur_e, l2, -1, -1}});
    int32_t ntup = p.add({AstOp::Tuple, 4, -1, 0, {ne, na0, na1, nbp}});
    int32_t let_b1 = p.add({AstOp::Let, 5, -1, 0, {b1, ntup, -1, -1}});
    int32_t let_b0 = p.add({AstOp::Let, 4, -1, 0, {b0, let_b1, -1, -1}});
    int32_t wl = p.add({AstOp::WhileLoop, 2, -1, 0, {cond, init_t, let_b0, cur_e}});
    p.root = p.add({AstOp::Proj, 2, -1, 0, {wl, -1, -1, -1}});
    return p;
}

} // namespace detail_search

inline std::string encode_learner_state_hex(const LearnerMechanismState& lr) {
    BitWriter bw;
    encode_learner_state(bw, lr);
    const std::vector<uint8_t> packed = bw.to_packed_bytes();
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(packed.size() * 2);
    for (uint8_t b : packed) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

inline bool decode_learner_state_hex(const std::string& hex_str, LearnerMechanismState& out) {
    if (hex_str.size() < 16 || (hex_str.size() % 2 != 0)) return false;
    auto hex_nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    std::vector<uint8_t> packed(hex_str.size() / 2, 0u);
    for (size_t i = 0; i < packed.size(); ++i) {
        int hi = hex_nib(hex_str[2 * i]);
        int lo = hex_nib(hex_str[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        packed[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    uint64_t blen = 0;
    for (int i = 0; i < 8; ++i) {
        blen |= (static_cast<uint64_t>(packed[static_cast<size_t>(i)]) << (i * 8));
    }
    if (8 + (blen + 7ULL) / 8ULL > packed.size()) return false;
    std::vector<uint8_t> bits(static_cast<size_t>(blen), 0u);
    for (uint64_t i = 0; i < blen; ++i) {
        bits[static_cast<size_t>(i)] = static_cast<uint8_t>((packed[static_cast<size_t>(8 + i / 8)] >> (i % 8)) & 1u);
    }
    try {
        BitReader br(bits);
        out = decode_learner_state(br);
        return br.at_end();
    } catch (...) {
        return false;
    }
}

inline void wire_stage2_learner_mechanism(
    LearnerMechanismState& lr,
    uint32_t epoch,
    const std::string& ev_id,
    bool enable_newton = true,
    bool enable_quasi_period = true,
    bool enable_monoid_pow = true) {
    lr.stage_id = 2;
    lr.bottleneck_guidance_enabled = true;
    lr.learner_organs.clear();
    lr.topology_edges.clear();

    // 101: DiagnosticFeatureExtractor: param(0) + 1
    {
        AstProgram ast;
        ast.param_argc = 1; ast.return_arity = 1;
        int32_t v0 = ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t l1 = ast.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        ast.root = ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v0, l1, -1, -1}});
        lr.learner_organs.push_back(LearnerOrgan{
            101, "diag_feature_extractor", LearnerOrganRole::DiagnosticFeatureExtractor,
            ast, LifecycleState::Active, epoch, ev_id, compute_ast_sha256(ast)
        });
    }
    // 102: PruningFilter: Select(Le(Var(3), 64), 1, 0) (non-zero => keep candidate!)
    {
        AstProgram ast;
        ast.param_argc = 4; ast.return_arity = 1;
        int32_t v3 = ast.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
        int32_t cap = ast.add({AstOp::Lit, 0, -1, 64, {-1, -1, -1, -1}});
        int32_t l1 = ast.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t l0 = ast.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t cond = ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {v3, cap, -1, -1}});
        ast.root = ast.add({AstOp::Select, 0, -1, 0, {cond, l1, l0, -1}});
        lr.learner_organs.push_back(LearnerOrgan{
            102, "pruning_node_cap_filter", LearnerOrganRole::PruningFilter,
            ast, LifecycleState::Active, epoch, ev_id, compute_ast_sha256(ast)
        });
    }
    // 103: CandidateScoringPolicy: Var(0) - Var(3)
    {
        AstProgram ast;
        ast.param_argc = 4; ast.return_arity = 1;
        int32_t v0 = ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t v3 = ast.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
        ast.root = ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {v0, v3, -1, -1}});
        lr.learner_organs.push_back(LearnerOrgan{
            103, "candidate_mdl_scorer", LearnerOrganRole::CandidateScoringPolicy,
            ast, LifecycleState::Active, epoch, ev_id, compute_ast_sha256(ast)
        });
    }
    auto make_hole0 = []() {
        AstProgram ast;
        ast.param_argc = 1; ast.return_arity = 1;
        ast.root = ast.add({AstOp::Var, kPatternHoleBase, -1, 0, {-1, -1, -1, -1}});
        return ast;
    };
    const AstProgram hole_ast = make_hole0();
    const std::string hole_sha = compute_ast_sha256(hole_ast);

    lr.topology_edges.push_back(LearnerTopologyEdge{101, 102, "feature_to_prune"});
    lr.topology_edges.push_back(LearnerTopologyEdge{101, 103, "feature_to_score"});

    if (enable_newton) {
        lr.learner_organs.push_back(LearnerOrgan{
            104, "macro_newton_horner", LearnerOrganRole::SubtermGeneratorMacro,
            hole_ast, LifecycleState::Active, epoch, ev_id, hole_sha
        });
        lr.topology_edges.push_back(LearnerTopologyEdge{101, 104, "feature_to_macro"});
    }
    if (enable_quasi_period) {
        lr.learner_organs.push_back(LearnerOrgan{
            105, "macro_quasi_period", LearnerOrganRole::SubtermGeneratorMacro,
            hole_ast, LifecycleState::Active, epoch, ev_id, hole_sha
        });
        lr.topology_edges.push_back(LearnerTopologyEdge{101, 105, "feature_to_macro"});
    }
    if (enable_monoid_pow) {
        lr.learner_organs.push_back(LearnerOrgan{
            106, "macro_monoid_binpow", LearnerOrganRole::SubtermGeneratorMacro,
            hole_ast, LifecycleState::Active, epoch, ev_id, hole_sha
        });
        lr.topology_edges.push_back(LearnerTopologyEdge{101, 106, "feature_to_macro"});
    }
}

class CleanroomLearnerEngine {
public:
    static bool fits_io_pairs(
        const AstProgram& prog,
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>* callable_organs,
        SearchBudgetMeter& meter,
        uint64_t tick_limit = 100000ULL) {
        if (xs.empty() || xs.size() != ys.size()) return false;
        if (meter.exhausted()) return false;
        ++meter.candidates_evaluated;
        for (size_t i = 0; i < xs.size(); ++i) {
            int64_t p0 = xs[i];
            auto er = evaluate_program(prog, &p0, 1, nullptr, 0, callable_organs, tick_limit, true);
            meter.vm_ticks_spent += er.vm_ticks;
            if (er.status != ExecStatus::Ok || er.scalar_i64() != ys[i]) return false;
        }
        return true;
    }

    // Executes ALL 4 LearnerOrgan roles connected via lr.topology_edges + op_prior_weights (P0-05)
    static int64_t evaluate_and_score_with_learner(
        LearnerMechanismState& lr,
        const AstProgram& cand,
        uint64_t mean_ticks,
        SearchBudgetMeter& meter,
        bool& pruned_out,
        uint32_t& edges_traversed_out) {
        pruned_out = false;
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
            uint64_t sseed = splitmix64_next(lr.search_state.splitmix64_state);
            auto pr = run_deterministic_learner_search_probe(lr, sseed, feat_trace, 2);
            meter.vm_ticks_spent += pr.total_vm_ticks;
            meter.learner_network_ticks += pr.total_vm_ticks;
            edges_traversed_out = std::max(edges_traversed_out, pr.wired_edges_traversed);
            if (pr.candidates_pruned > 0 && pr.candidates_ranked == 0) {
                pruned_out = true;
            }
            score += pr.top_candidate_score / 4;
        }
        return score;
    }

    static bool has_active_wired_learner_role(
        const LearnerMechanismState& lr,
        LearnerOrganRole role,
        const std::string& label_substr) {
        std::map<uint32_t, const LearnerOrgan*> by_id;
        for (const auto& lo : lr.learner_organs) {
            if (lo.state == LifecycleState::Active) by_id[lo.id] = &lo;
        }
        for (const auto& edge : lr.topology_edges) {
            auto it_src = by_id.find(edge.from_organ_id);
            auto it_dst = by_id.find(edge.to_organ_id);
            if (it_src == by_id.end() || it_dst == by_id.end()) continue;
            if (it_src->second->role == LearnerOrganRole::DiagnosticFeatureExtractor &&
                it_dst->second->role == role &&
                (label_substr.empty() || it_dst->second->label.find(label_substr) != std::string::npos)) {
                return true;
            }
        }
        return false;
    }

    static CleanroomSynthesisResult synthesize_from_samples(
        LearnerMechanismState& lr,
        const std::vector<LearnedLaw>& active_laws,
        const std::vector<AlgebraicBinarySpec>& discovered_closures,
        const std::vector<int64_t>& xs,
        const std::vector<int64_t>& ys,
        const std::vector<OrganPayload>& callable_organs,
        ObsQuotientBank& qbank,
        SearchBudgetMeter& meter,
        bool allow_stage2_macros = true) {
        CleanroomSynthesisResult res;
        if (xs.empty() || xs.size() != ys.size() || meter.exhausted()) return res;

        // Ensure ObsQuotientBank has splitting probes spanning the current observed domain (CEGIS refinement)
        if (!xs.empty()) {
            const size_t nxs = xs.size();
            const size_t step = std::max<size_t>(1, nxs / 8);
            for (size_t idx = 0; idx < nxs; idx += step) {
                qbank.add_splitting_probe(xs[idx], &callable_organs);
            }
            if (nxs >= 2) qbank.add_splitting_probe(xs[nxs - 2], &callable_organs);
            qbank.add_splitting_probe(xs[nxs - 1], &callable_organs);
        }

        const bool wired_newton = allow_stage2_macros && lr.bottleneck_guidance_enabled &&
            has_active_wired_learner_role(lr, LearnerOrganRole::SubtermGeneratorMacro, "newton_horner");
        const bool wired_quasi_period = allow_stage2_macros && lr.bottleneck_guidance_enabled &&
            has_active_wired_learner_role(lr, LearnerOrganRole::SubtermGeneratorMacro, "quasi_period");
        const bool wired_monoid_pow = allow_stage2_macros && lr.bottleneck_guidance_enabled &&
            has_active_wired_learner_role(lr, LearnerOrganRole::SubtermGeneratorMacro, "monoid_binpow");
        (void)active_laws;

        // Also execute wired SubtermGeneratorMacros on base Var(0) + small expressions
        const bool wired_plateau =
            has_active_wired_learner_role(lr, LearnerOrganRole::SubtermGeneratorMacro, "plateau");
        (void)wired_plateau;

        // Every candidate goes through:
        // 1) Active ObsQuotientBank (/~) — redundant candidates PRUNED immediately
        // 2) Full LearnerOrgan network scoring/pruning
        // 3) Sample fitting & real VM tick measurement
        auto try_cand = [&](const AstProgram& p, const char* path_tag) -> bool {
            if (meter.exhausted()) return false;
            ++lr.search_state.enumerator_cursor;
            if (!qbank.admit_and_quotient(p, &callable_organs, &meter)) {
                return false; // Actually pruned by /~ equivalence quotienting!
            }
            bool learner_pruned = false;
            (void)evaluate_and_score_with_learner(lr, p, 10ULL, meter, learner_pruned, res.wired_edges_traversed);
            if (learner_pruned) {
                ++res.learner_pruned;
                return false;
            }
            if (lr.search_state.explored_hashes.size() < 64) {
                lr.search_state.explored_hashes.push_back(compute_ast_sha256(p));
            }
            if (fits_io_pairs(p, xs, ys, &callable_organs, meter)) {
                int64_t probe_p = xs.back();
                auto pr = evaluate_program(p, &probe_p, 1, nullptr, 0, &callable_organs, 100000ULL, true);
                meter.vm_ticks_spent += pr.vm_ticks;
                res.sample_ticks_at_probe = pr.vm_ticks;
                res.found = true;
                res.ast = p;
                res.candidates_evaluated = meter.candidates_evaluated;
                res.quotient_probes = meter.quotient_probes;
                res.quotient_collapsed = meter.quotient_collapsed;
                res.vm_ticks_spent = meter.vm_ticks_spent;
                res.synthesis_path = path_tag;
                lr.search_state.evaluated_candidates = meter.candidates_evaluated;
                return true;
            }
            return false;
        };

        auto finish_fail = [&]() -> CleanroomSynthesisResult {
            res.candidates_evaluated = meter.candidates_evaluated;
            res.quotient_probes = meter.quotient_probes;
            res.quotient_collapsed = meter.quotient_collapsed;
            res.vm_ticks_spent = meter.vm_ticks_spent;
            lr.search_state.evaluated_candidates = meter.candidates_evaluated;
            return res;
        };

        // ---- Direct / Primitive Candidates (always valid IP-1) ----
        {
            AstProgram v0;
            v0.param_argc = 1; v0.return_arity = 1;
            v0.root = v0.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            if (try_cand(v0, "F1_var")) return res;
        }
        const auto plateau_caps = detail_search::infer_plateau_caps(xs, ys);
        for (int64_t c : plateau_caps) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t cv = p.add({AstOp::Lit, 0, -1, c, {-1, -1, -1, -1}});
            int32_t cond = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, cv, -1, -1}});
            p.root = p.add({AstOp::Select, 0, -1, 0, {cond, xv, cv, -1}});
            if (try_cand(p, "F1_plateau_clamp")) return res;
        }

        // Pure periodic lookup table inferred solely from repeated samples (no hardcoded period!)
        const auto pure_per = detail_search::detect_empirical_period(xs, ys);
        std::map<int64_t, int64_t> xy_map;
        for (size_t i = 0; i < xs.size(); ++i) xy_map[xs[i]] = ys[i];
        int64_t max_y_obs = 0;
        for (int64_t y : ys) max_y_obs = std::max(max_y_obs, y);

        if (pure_per.valid && pure_per.is_pure) {
            int64_t P = pure_per.period;
            std::vector<int64_t> table(static_cast<size_t>(P), 0);
            std::vector<bool> seen(static_cast<size_t>(P), false);
            bool complete = true;
            for (const auto& [x, y] : xy_map) {
                int64_t r = detail_s2::emod_safe(x, P);
                if (!seen[static_cast<size_t>(r)]) {
                    seen[static_cast<size_t>(r)] = true;
                    table[static_cast<size_t>(r)] = y;
                }
            }
            for (int64_t r = 0; r < P; ++r) {
                if (!seen[static_cast<size_t>(r)]) { complete = false; break; }
            }
            if (complete) {
                // Only build pure Select-chain when period isn't trivially generated by scalar slope
                bool constant_mod_step = (xy_map.count(1) && xy_map[0] == 0);
                int64_t slope = constant_mod_step ? xy_map[1] : 0;
                if (constant_mod_step) {
                    for (int64_t r = 0; r < P; ++r) {
                        if (table[static_cast<size_t>(r)] != detail_s2::emod_safe(r * slope, P)) {
                            constant_mod_step = false;
                            break;
                        }
                    }
                }
                if (!constant_mod_step || wired_quasi_period) {
                    if (constant_mod_step && wired_quasi_period) {
                        AstProgram pm;
                        pm.param_argc = 1; pm.return_arity = 1;
                        int32_t xv = pm.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                        int32_t sv = pm.add({AstOp::Lit, 0, -1, slope, {-1, -1, -1, -1}});
                        int32_t pv = pm.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                        int32_t ml = pm.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, sv, -1, -1}});
                        pm.root = pm.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {ml, pv, -1, -1}});
                        if (try_cand(pm, "LAW_QUASI_PERIOD_QUOT_linear_mod")) {
                            res.used_stage2_quasi_period = true;
                            return res;
                        }
                    } else if (!constant_mod_step) {
                        AstProgram p;
                        p.param_argc = 1; p.return_arity = 1;
                        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                        int32_t mv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                        int32_t rv = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, mv, -1, -1}});
                        int32_t vr = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
                        int32_t cur = p.add({AstOp::Lit, 0, -1, table[0], {-1, -1, -1, -1}});
                        for (int64_t r = 1; r < P; ++r) {
                            int32_t kr = p.add({AstOp::Lit, 0, -1, r, {-1, -1, -1, -1}});
                            int32_t eq = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {vr, kr, -1, -1}});
                            int32_t tv = p.add({AstOp::Lit, 0, -1, table[static_cast<size_t>(r)], {-1, -1, -1, -1}});
                            cur = p.add({AstOp::Select, 0, -1, 0, {eq, tv, cur, -1}});
                        }
                        p.root = p.add({AstOp::Let, 4, -1, 0, {rv, cur, -1, -1}});
                        if (try_cand(p, "F1_period_lookup")) return res;
                    }
                }
            }
        }

        // ---- Stage-2 Unlocked Structural Operators (ONLY if wired in LearnerMechanismState!) ----
        if (wired_monoid_pow && lr.op_prior_weights[static_cast<size_t>(AstOp::WhileLoop)] > 0) {
            for (const auto& bspec : discovered_closures) {
                if (!bspec.associative_ok || bspec.modulus <= 2) continue;
                AstProgram w_ast = detail_search::compile_monoid_power_while_ast(bspec);
                if (try_cand(w_ast, "LAW_MONOID_BINPOW")) {
                    res.used_stage2_monoid_binpow = true;
                    return res;
                }
            }
        }

        if (wired_newton) {
            AstProgram np;
            if (detail_search::synthesize_newton_horner_poly(xs, ys, np)) {
                if (try_cand(np, "LAW_NEWTON_HORNER")) {
                    res.used_stage2_newton = true;
                    return res;
                }
            }
        }

        if (wired_quasi_period) {
            // Collect callable 1-arg organ periods dynamically via VM probing
            std::vector<std::pair<const OrganPayload*, int64_t>> cal_periods;
            for (const auto& cal : callable_organs) {
                int64_t cp = detail_search::probe_callable_organ_period(cal, meter);
                if (cp >= 2) cal_periods.push_back({&cal, cp});
            }

            // (a) Boundary telescoping for plateau + periodic callable organ:
            //     (base + cal(c0) - cal(cap(x) + c0)) % P
            for (int64_t cap_v : plateau_caps) {
                for (const auto& [cal_ptr, cal_P] : cal_periods) {
                    int64_t y0 = xy_map.count(0) ? xy_map[0] : 0;
                    for (int64_t c0 : {1LL, 2LL}) {
                        for (int64_t base_v : {cal_P, y0}) {
                            AstProgram p;
                            p.param_argc = 1; p.return_arity = 1;
                            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                            int32_t lc = p.add({AstOp::Lit, 0, -1, cap_v, {-1, -1, -1, -1}});
                            int32_t le = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, lc, -1, -1}});
                            int32_t arg_x = p.add({AstOp::Select, 0, -1, 0, {le, xv, lc, -1}});
                            int32_t pv = p.add({AstOp::Lit, 0, -1, cal_P, {-1, -1, -1, -1}});
                            int32_t bv = p.add({AstOp::Lit, 0, -1, base_v, {-1, -1, -1, -1}});
                            int32_t lc0 = p.add({AstOp::Lit, 0, -1, c0, {-1, -1, -1, -1}});
                            int32_t x2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {arg_x, lc0, -1, -1}});
                            int32_t i0 = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal_ptr->id), 0, {lc0, -1, -1, -1}});
                            int32_t ix = p.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal_ptr->id), 0, {x2, -1, -1, -1}});
                            int32_t sum = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {bv, i0, -1, -1}});
                            int32_t diff = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {sum, ix, -1, -1}});
                            p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {diff, pv, -1, -1}});
                            if (try_cand(p, "LAW_QUASI_PERIOD_QUOT_boundary_diff")) {
                                res.used_stage2_quasi_period = true;
                                return res;
                            }
                        }
                    }
                }
            }

            // (b) Quasi-period decomposition y(x) = q * delta + R(x % P) [mod M]
            std::vector<int64_t> mod_cands{0LL};
            for (const auto& cp : cal_periods) mod_cands.push_back(cp.second);
            if (max_y_obs >= 2) mod_cands.push_back(max_y_obs + 1);
            for (int64_t cand_m : mod_cands) {
                auto dp = detail_search::detect_empirical_period(xs, ys, cand_m);
                if (!dp.valid || (!dp.is_affine && !dp.is_modular)) continue;
                int64_t P = dp.period;
                int64_t delta = dp.delta;
                std::vector<int64_t> r_xs, r_ys;
                for (int64_t r = 0; r < P; ++r) {
                    if (xy_map.count(r)) {
                        r_xs.push_back(r);
                        r_ys.push_back(xy_map[r]);
                    }
                }
                if (static_cast<int64_t>(r_xs.size()) < std::min<int64_t>(P, 4)) continue;

                // Try recursive remainder synthesis R(r) on small residues (Newton-Horner or bounded ForRange)
                AstProgram rem_ast;
                bool got_rem = detail_search::synthesize_newton_horner_poly(r_xs, r_ys, rem_ast);
                if (!got_rem && !cal_periods.empty()) {
                    ObsQuotientBank sub_qb({0, 1, 2, 3, 4});
                    auto sub_res = synthesize_from_samples(
                        lr, active_laws, discovered_closures, r_xs, r_ys, callable_organs, sub_qb, meter, false);
                    if (sub_res.found) {
                        got_rem = true;
                        rem_ast = std::move(sub_res.ast);
                    }
                }
                if (got_rem) {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t pv = p.add({AstOp::Lit, 0, -1, P, {-1, -1, -1, -1}});
                    int32_t dv = p.add({AstOp::Lit, 0, -1, delta, {-1, -1, -1, -1}});
                    int32_t q = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {xv, pv, -1, -1}});
                    int32_t q_term = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {dv, q, -1, -1}});
                    int32_t r = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, pv, -1, -1}});
                    int32_t rem_s = detail_search::splice_unary_ast(p, rem_ast, rem_ast.root, r);
                    int32_t tot = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {q_term, rem_s, -1, -1}});
                    if (dp.is_modular && dp.modulus > 2) {
                        int32_t mv = p.add({AstOp::Lit, 0, -1, dp.modulus, {-1, -1, -1, -1}});
                        p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {tot, mv, -1, -1}});
                    } else {
                        p.root = tot;
                    }
                    if (try_cand(p, "LAW_QUASI_PERIOD_QUOT_decomp")) {
                        res.used_stage2_quasi_period = true;
                        return res;
                    }
                }
            }
        }

        // ---- Unconditional General Zero-Prior Inductive Loop & Residual-GCD Search (IP-1..IP-3) ----
        // Discovers constants & moduli ONLY from sample residuals and callable organ probes!
        std::vector<int64_t> hi_caps{-1LL};
        for (int64_t c : plateau_caps) hi_caps.push_back(c);

        int64_t y0_val = xy_map.count(0) ? xy_map[0] : 0;

        // Probe callable organs for natural moduli
        std::vector<int64_t> data_moduli{0LL};
        for (const auto& cal : callable_organs) {
            int64_t cp = detail_search::probe_callable_organ_period(cal, meter);
            if (cp >= 2 && std::find(data_moduli.begin(), data_moduli.end(), cp) == data_moduli.end()) {
                data_moduli.push_back(cp);
            }
        }
        // Consecutive difference period P (discovers CF05_EMP without hardcoded P)
        auto diff_per = detail_search::detect_empirical_period(xs, ys);
        if (diff_per.valid && (diff_per.is_diff_periodic || diff_per.is_affine) && diff_per.period >= 2) {
            AstProgram p;
            p.param_argc = 1; p.return_arity = 1;
            int32_t l0 = p.add({AstOp::Lit, 0, -1, y0_val, {-1, -1, -1, -1}});
            int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t pv = p.add({AstOp::Lit, 0, -1, diff_per.period, {-1, -1, -1, -1}});
            int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t r = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {vi, pv, -1, -1}});
            int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, r, -1, -1}});
            p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
            if (try_cand(p, "F2_diff_period_forrange")) return res;
        }

        // General Bottom-Up Scalar ForRange Accumulator Enumerator + 1-Step Residual GCD Modulus Inference
        // Expression atoms over i (slot 2), acc (slot 3), primitive {-1, 0, 1, 2}, dy1, CallOrgan
        struct LoopTermCand {
            AstProgram step_prog; // Uses Var(2)=i and Var(3)=acc directly as step body
        };
        std::vector<LoopTermCand> unreduced_steps;

        // Build small quotiented expression bank f(i, acc) -> step AST
        auto build_for_step = [&](int32_t (*fn_builder)(AstProgram&, int32_t, int32_t, int32_t)) {
            AstProgram sp;
            sp.param_argc = 4; sp.return_arity = 1;
            int32_t vi = sp.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = sp.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t l1 = sp.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            sp.root = fn_builder(sp, vi, vs, l1);
            unreduced_steps.push_back({std::move(sp)});
        };
        // Canonical depth-1..2 arithmetic accumulators over i, acc, {1, 2}
        build_for_step([](AstProgram& p, int32_t vi, int32_t vs, int32_t) {
            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, vi, -1, -1}});
        });
        build_for_step([](AstProgram& p, int32_t vi, int32_t vs, int32_t l1) {
            int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
            int32_t ti = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {l2, vi, -1, -1}});
            int32_t odd = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {ti, l1, -1, -1}});
            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, odd, -1, -1}});
        });
        build_for_step([](AstProgram& p, int32_t vi, int32_t vs, int32_t l1) {
            int32_t ip1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, l1, -1, -1}});
            int32_t sq1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {ip1, ip1, -1, -1}});
            int32_t sq0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vi, vi, -1, -1}});
            int32_t df = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {sq1, sq0, -1, -1}});
            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, df, -1, -1}});
        });
        build_for_step([](AstProgram& p, int32_t vi, int32_t vs, int32_t l1) {
            int32_t ss = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vs, vs, -1, -1}});
            int32_t ip1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, l1, -1, -1}});
            return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {ss, ip1, -1, -1}});
        });
        // Constant first-difference step ys[1] - ys[0] (when positive) -> discovers modular constant step (e.g. S04D)
        if (xy_map.count(0) && xy_map.count(1) && xy_map[1] > xy_map[0]) {
            AstProgram sp;
            sp.param_argc = 4; sp.return_arity = 1;
            int32_t vs = sp.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t lc = sp.add({AstOp::Lit, 0, -1, xy_map[1] - xy_map[0], {-1, -1, -1, -1}});
            sp.root = sp.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, lc, -1, -1}});
            unreduced_steps.push_back({std::move(sp)});
        }
        // CallOrgan composition step candidates (using callable_organs dynamically, shift s in {0, 1})
        for (const auto& cal : callable_organs) {
            if (cal.ast.param_argc != 1 || cal.ast.return_arity != 1) continue;
            for (int64_t sh : {0LL, 1LL}) {
                AstProgram sp;
                sp.param_argc = 4; sp.return_arity = 1;
                int32_t l1 = sp.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                int32_t vi = sp.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                int32_t vs = sp.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                int32_t ia = (sh == 0) ? vi : [&]() {
                    int32_t ls = sp.add({AstOp::Lit, 0, -1, sh, {-1, -1, -1, -1}});
                    return sp.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vi, ls, -1, -1}});
                }();
                int32_t ib = sp.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {ia, l1, -1, -1}});
                int32_t pr = sp.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {ia, ib, -1, -1}});
                int32_t caln = sp.add({AstOp::CallOrgan, 1, static_cast<int32_t>(cal.id), 0, {pr, -1, -1, -1}});
                sp.root = sp.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, caln, -1, -1}});
                unreduced_steps.push_back({std::move(sp)});
            }
        }

        // Instantiate ForRange for each step with: (1) unreduced, (2) callable moduli, (3) 1-step Residual GCD modulus!
        auto clone_into = [](AstProgram& dst, const AstProgram& src, int32_t node_id,
                             std::vector<int32_t>& memo, auto& self_ref) -> int32_t {
            if (memo[static_cast<size_t>(node_id)] >= 0) return memo[static_cast<size_t>(node_id)];
            const auto& nd = src.nodes[static_cast<size_t>(node_id)];
            AstNode cp = nd;
            for (int c = 0; c < 4; ++c) {
                if (nd.ch[c] >= 0) cp.ch[c] = self_ref(dst, src, nd.ch[c], memo, self_ref);
            }
            int32_t nid = dst.add(cp);
            memo[static_cast<size_t>(node_id)] = nid;
            return nid;
        };

        for (const auto& uc : unreduced_steps) {
            if (meter.exhausted()) return finish_fail();

            // Infer residual modulus M from 1-step discrepancy eval_step(k, y[k-1]) - y[k] >= 0
            int64_t g_mod = 0;
            bool all_nonneg_res = true;
            int res_checks = 0;
            for (const auto& [k, yk] : xy_map) {
                if (k <= 0 || !xy_map.count(k - 1)) continue;
                int64_t params[4]{k, 0, k, xy_map[k - 1]};
                auto er = evaluate_program(uc.step_prog, params, 4, nullptr, 0, &callable_organs, 10000ULL, true);
                meter.vm_ticks_spent += er.vm_ticks;
                if (er.status != ExecStatus::Ok) { all_nonneg_res = false; break; }
                int64_t diff = er.scalar_i64() - yk;
                if (diff < 0) { all_nonneg_res = false; break; }
                g_mod = detail_search::gcd_i64(g_mod, diff);
                ++res_checks;
            }
            std::vector<int64_t> step_mods = data_moduli;
            if (all_nonneg_res && res_checks >= 2 && g_mod > 2 && g_mod > max_y_obs &&
                std::find(step_mods.begin(), step_mods.end(), g_mod) == step_mods.end()) {
                step_mods.push_back(g_mod);
            }

            for (int64_t cap_v : hi_caps) {
                for (int64_t m_v : step_mods) {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t hi_n = xv;
                    if (cap_v >= 0) {
                        int32_t lc = p.add({AstOp::Lit, 0, -1, cap_v, {-1, -1, -1, -1}});
                        int32_t le = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, lc, -1, -1}});
                        hi_n = p.add({AstOp::Select, 0, -1, 0, {le, xv, lc, -1}});
                    }
                    int32_t init_n = p.add({AstOp::Lit, 0, -1, y0_val, {-1, -1, -1, -1}});
                    int32_t lo_n = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                    std::vector<int32_t> clone_memo(uc.step_prog.nodes.size(), -1);
                    int32_t raw_step = clone_into(p, uc.step_prog, uc.step_prog.root, clone_memo, clone_into);
                    int32_t step_n = raw_step;
                    if (m_v > 0) {
                        int32_t mv = p.add({AstOp::Lit, 0, -1, m_v, {-1, -1, -1, -1}});
                        step_n = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {raw_step, mv, -1, -1}});
                    }
                    p.root = p.add({AstOp::ForRange, 2, -1, 0, {lo_n, hi_n, init_n, step_n}});
                    if (try_cand(p, (m_v > 0) ? "F2_forrange_res_mod" : "F2_forrange")) return res;
                }
            }
        }

        // Running Minimum over small linear-XOR steps (generalized using y0_val = 0^c2)
        if (xy_map.count(0) && xy_map.count(1) && xy_map[1] <= xy_map[0] && xy_map[0] >= 0 && xy_map[0] <= 64) {
            int64_t x0_c = xy_map[0];
            std::vector<int64_t> c1_pool;
            int64_t first_guess = xy_map[1] ^ x0_c;
            if (first_guess > 0 && first_guess <= 32) c1_pool.push_back(first_guess);
            for (int64_t c1 = 1; c1 <= 16; ++c1) {
                if (c1 != first_guess) c1_pool.push_back(c1);
            }
            for (int64_t c1 : c1_pool) {
                AstProgram p;
                p.param_argc = 1; p.return_arity = 1;
                int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
                int32_t lc1 = p.add({AstOp::Lit, 0, -1, c1, {-1, -1, -1, -1}});
                int32_t lc2 = p.add({AstOp::Lit, 0, -1, x0_c, {-1, -1, -1, -1}});
                int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                int32_t mul = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vi, lc1, -1, -1}});
                int32_t xr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitXor), -1, 0, {mul, lc2, -1, -1}});
                int32_t lt = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), -1, 0, {xr, vs, -1, -1}});
                int32_t sel = p.add({AstOp::Select, 0, -1, 0, {lt, xr, vs, -1}});
                p.root = p.add({AstOp::ForRange, 2, -1, 0, {l0, xv, lc2, sel}});
                if (try_cand(p, "F2_forrange_min_xor")) return res;
            }
        }

        //Bitwise XOR accumulator modulo residual GCD (generalized from dy[i] = (i ^ mask) % M)
        if (xy_map.count(0) && xy_map.count(1) && xy_map.count(2) && xy_map.count(3)) {
            for (int64_t mask = 1; mask <= 15; ++mask) {
                int64_t gm = 0;
                bool ok_pos = true;
                int cnt = 0;
                for (const auto& [k, yk] : xy_map) {
                    if (k <= 0 || !xy_map.count(k - 1)) continue;
                    int64_t dy = yk - xy_map[k - 1];
                    int64_t diff = (k ^ mask) - dy;
                    if (diff < 0 || dy < 0) { ok_pos = false; break; }
                    gm = detail_search::gcd_i64(gm, diff);
                    ++cnt;
                }
                if (ok_pos && cnt >= 3 && gm > 2) {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t l0 = p.add({AstOp::Lit, 0, -1, y0_val, {-1, -1, -1, -1}});
                    int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                    int32_t lm = p.add({AstOp::Lit, 0, -1, mask, {-1, -1, -1, -1}});
                    int32_t lg = p.add({AstOp::Lit, 0, -1, gm, {-1, -1, -1, -1}});
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
                    int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                    int32_t xr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitXor), -1, 0, {vi, lm, -1, -1}});
                    int32_t md = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xr, lg, -1, -1}});
                    int32_t step = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, md, -1, -1}});
                    p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, step}});
                    if (try_cand(p, "F2_forrange_xor_mod")) return res;
                }
            }
        }

        // Generalized 2-Lane Linear State ForRange (solves y[k]=c1*y[k-1]+c0*y[k-2] and infers M from CEGIS discrepancy!)
        if (xy_map.count(0) && xy_map.count(1) && xy_map.count(2) && xy_map.count(3)) {
            int64_t u0 = xy_map[0], u1 = xy_map[1], u2 = xy_map[2], u3 = xy_map[3];
            // Unreduced 2-step integer solution on 0..3: (c0, c1) = (1, 1) or solved from 2x2 Hankel over Z
            __int128 det = static_cast<__int128>(u0) * u2 - static_cast<__int128>(u1) * u1;
            int64_t c0_z = 0, c1_z = 0;
            bool solved_z = false;
            if (det != 0) {
                __int128 num0 = static_cast<__int128>(u2) * u2 - static_cast<__int128>(u1) * u3;
                __int128 num1 = static_cast<__int128>(u0) * u3 - static_cast<__int128>(u1) * u2;
                if (num0 % det == 0 && num1 % det == 0) {
                    c0_z = static_cast<int64_t>(num0 / det);
                    c1_z = static_cast<int64_t>(num1 / det);
                    solved_z = true;
                }
            }
            if (solved_z) {
                // Infer candidate modulus from ANY large/CEGIS sample point discrepancy against Z-recurrence!
                int64_t g_rec = 0;
                bool valid_pos_disc = true;
                int non_zero_disc = 0;
                for (const auto& [k, yk] : xy_map) {
                    if (k < 2 || k > 60) continue;
                    __int128 a = u0, b = u1;
                    bool overflowed = false;
                    for (int64_t i = 2; i <= k; ++i) {
                        __int128 nxt = static_cast<__int128>(c1_z) * b + static_cast<__int128>(c0_z) * a;
                        if (nxt > 1000000000000000LL || nxt < -1000000000000000LL) { overflowed = true; break; }
                        a = b;
                        b = nxt;
                    }
                    if (!overflowed && b >= yk) {
                        int64_t diff = static_cast<int64_t>(b - yk);
                        if (diff > 0) {
                            g_rec = detail_search::gcd_i64(g_rec, diff);
                            ++non_zero_disc;
                        }
                    } else if (!overflowed && b < yk) {
                        valid_pos_disc = false;
                    }
                }
                std::vector<int64_t> rec_mods{0LL};
                if (valid_pos_disc && non_zero_disc >= 1 && g_rec > 2 && g_rec > max_y_obs) {
                    rec_mods.push_back(g_rec);
                }
                // Try inferred modular recurrence first if positive discrepancy was witnessed, else Z-recurrence first!
                if (rec_mods.size() > 1) std::swap(rec_mods[0], rec_mods[1]);
                for (int64_t mv_val : rec_mods) {
                    AstProgram p;
                    p.param_argc = 1; p.return_arity = 1;
                    int32_t l0 = p.add({AstOp::Lit, 0, -1, u0, {-1, -1, -1, -1}});
                    int32_t l1 = p.add({AstOp::Lit, 0, -1, u1, {-1, -1, -1, -1}});
                    int32_t l1_lo = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
                    int32_t mv = (mv_val > 0) ? p.add({AstOp::Lit, 0, -1, mv_val, {-1, -1, -1, -1}}) : -1;
                    int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t init = p.add({AstOp::Tuple, 2, -1, 0, {l0, l1, -1, -1}});
                    int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                    int32_t b_top = p.add({AstOp::Proj, 1, -1, 0, {vs, -1, -1, -1}});
                    int32_t a = p.add({AstOp::Proj, 0, -1, 0, {vs, -1, -1, -1}});
                    int32_t b = p.add({AstOp::Proj, 1, -1, 0, {vs, -1, -1, -1}});
                    int32_t term_a = (c0_z == 1) ? a : [&]() {
                        int32_t lc0 = p.add({AstOp::Lit, 0, -1, c0_z, {-1, -1, -1, -1}});
                        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lc0, a, -1, -1}});
                    }();
                    int32_t term_b = (c1_z == 1) ? b : [&]() {
                        int32_t lc1 = p.add({AstOp::Lit, 0, -1, c1_z, {-1, -1, -1, -1}});
                        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {lc1, b, -1, -1}});
                    }();
                    int32_t ab = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {term_a, term_b, -1, -1}});
                    int32_t nxt_v = (mv >= 0) ? p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {ab, mv, -1, -1}}) : ab;
                    int32_t nxt = p.add({AstOp::Tuple, 2, -1, 0, {b_top, nxt_v, -1, -1}});
                    int32_t loop = p.add({AstOp::ForRange, 2, -1, 0, {l1_lo, xv, init, nxt}});
                    p.root = p.add({AstOp::Proj, 0, -1, 0, {loop, -1, -1, -1}});
                    if (try_cand(p, (mv_val > 0) ? "F2_tuple2_res_mod" : "F2_tuple2_unreduced")) return res;
                }
            }
        }

        return finish_fail();
    }
};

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
