#pragma once

#include "dsl_meta_vm.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace fn_exp4 {

// ============================================================================
// Minimal Single-Cell Epistemic State & Unified Variation Law U(C_t, O_t)
//
// State: C_t = (P_t, G_t, Q_t, H_t, W_t, U_t)
//   - P_t : Concrete perceptual episodes + raw completed context archive (NO host-built ASTs)
//   - G_t : Unified persistent ProgObj pool (initially empty; stable organ_id)
//   - Q_t : Provisional observational equivalence partition (never treated as proved math quotient)
//   - H_t : Append-only practice & variation history (H_0 is always a prefix of H_1)
//   - W_t : Irreversible resource ledger (deterministic L_alg + physical L_phys)
//   - U_t : Unsatisfied epistemic obligations (Unknown is NEVER a fixed point)
// ============================================================================

enum class ProvisionalQuotientKind : uint8_t {
    ChaosUndifferentiated = 0, // Initial pi_0(x) = 0 transient bucket (NOT proved equivalence)
    PointEqualitySplit    = 1, // Split by innate exact equality `=` on experienced inputs
    EmpiricalStructureEq  = 2, // Grouped by active structure outputs on finite observations
};

struct ProvisionalBucket {
    uint32_t bucket_id{0};
    int64_t representative_y{0};
    std::vector<int64_t> member_xs{};
    bool conflicted{false};                   // True if opposing outcomes observed on same x_cur
    bool proved_mathematical_quotient{false}; // Strictly false without formal proof

    bool operator==(const ProvisionalBucket& o) const noexcept = default;
};

struct ProvisionalQuotientState {
    ProvisionalQuotientKind kind{ProvisionalQuotientKind::ChaosUndifferentiated};
    bool proved_mathematical_quotient{false};
    std::vector<ProvisionalBucket> buckets{};
    // Dormant equivalent candidate ASTs retained per observational signature (never irreversibly deleted)
    std::map<std::string, std::vector<std::string>> dormant_fiber_ast_shas{};

    bool operator==(const ProvisionalQuotientState& o) const noexcept = default;
};

struct SensoryEpisode {
    uint64_t seq_id{0};
    int64_t x_cur{0};
    bool has_prev_x{false};
    int64_t x_prev{0};
    int64_t y_obs{0};

    bool operator==(const SensoryEpisode& o) const noexcept = default;
};

// Raw perceptual record of a previously experienced context (contains ONLY raw sensory episodes
// and factual cost/consolidation metadata; ZERO host-synthesized constructor ASTs!).
struct CompletedContextRecord {
    uint64_t context_id{0};
    std::vector<SensoryEpisode> episodes{};
    uint32_t solved_by_organ_id{0};
    uint64_t discovery_ticks_spent{0};
    bool consolidated_by_higher_order{false};

    bool operator==(const CompletedContextRecord& o) const noexcept = default;
};

struct PerceptualStore {
    std::vector<SensoryEpisode> sensory_episodes{};      // Current active context episodes
    std::vector<SensoryEpisode> all_sensory_episodes{};  // Complete lifetime sensory archive (never cleared)
    std::vector<CompletedContextRecord> completed_contexts{};

    bool operator==(const PerceptualStore& o) const noexcept = default;
};

struct PersistentStructureEntry {
    uint32_t organ_id{0};
    ProgObj prog{};
    std::string ast_sha256{};
    uint64_t kraft_bits{0};
    uint64_t birth_step{0};
    uint64_t birth_variation_ticks{0};
    uint64_t birth_replay_ticks{0};
    bool active{true};
    bool empirical_only{true}; // Finite conformance only; never claimed as universal formal proof
    uint64_t pos_pole{0};
    uint64_t active_neg_pole{0};
    uint64_t historical_neg_pole{0}; // Incremented ONLY on concrete prediction mismatch; never erased
    // Passive provenance fields (populated ONLY when ObservationShellConfig::enable_lineage_tracking is true)
    TaintSet recorded_consumed_parent_ids{};
    TaintSet recorded_called_parent_ids{};

    bool logical_equals(const PersistentStructureEntry& o) const noexcept {
        return organ_id == o.organ_id &&
               prog == o.prog &&
               ast_sha256 == o.ast_sha256 &&
               kraft_bits == o.kraft_bits &&
               birth_step == o.birth_step &&
               birth_variation_ticks == o.birth_variation_ticks &&
               birth_replay_ticks == o.birth_replay_ticks &&
               active == o.active &&
               empirical_only == o.empirical_only &&
               pos_pole == o.pos_pole &&
               active_neg_pole == o.active_neg_pole &&
               historical_neg_pole == o.historical_neg_pole;
    }
};

enum class ObligationKind : uint8_t {
    UnknownPrediction                             = 0,
    ActiveMismatch                                = 1,
    UnknownUnderCurrentRepresentationAndBudget    = 2,
    UnresolvedWithinFrozenSyntaxNodeAndFuelBounds = 3,
};

inline const char* obligation_kind_name(ObligationKind k) noexcept {
    switch (k) {
        case ObligationKind::UnknownPrediction:
            return "UnknownPrediction";
        case ObligationKind::ActiveMismatch:
            return "ActiveMismatch";
        case ObligationKind::UnknownUnderCurrentRepresentationAndBudget:
            return "UnknownUnderCurrentRepresentationAndBudget";
        case ObligationKind::UnresolvedWithinFrozenSyntaxNodeAndFuelBounds:
            return "UnresolvedWithinFrozenSyntaxNodeAndFuelBounds";
    }
    return "UnknownPrediction";
}

struct UnsatisfiedObligation {
    uint64_t obligation_id{0};
    uint64_t step_created{0};
    ObligationKind kind{ObligationKind::UnknownPrediction};
    int64_t x_cur{0};
    bool has_prev_x{false};
    int64_t x_prev{0};
    int64_t expected_y{0};

    bool operator==(const UnsatisfiedObligation& o) const noexcept = default;
};

struct CellHistoryEvent {
    uint64_t event_seq{0};
    std::string event_kind{};
    std::string outcome_class{}; // Canonical 5-way outcome class
    std::string exec_status{};
    int64_t x_input{0};
    bool had_prediction{false};
    int64_t predicted_y{0};
    int64_t observed_y{0};
    uint64_t pos_increment{0};
    uint64_t neg_increment{0};
    bool semantic_counterexample{false}; // True STRICTLY when subject_organ_id != 0 predicted wrong value
    bool provisional_bucket_conflict{false};
    uint64_t spent_ticks{0};
    uint32_t subject_organ_id{0};
    std::string ast_sha256{};

    bool operator==(const CellHistoryEvent& o) const noexcept = default;
};

struct ObservationShellConfig {
    bool enable_lineage_tracking{true};
    bool enable_pre_rank_stream_log{true};
    bool enable_posthoc_classifier{true};
};

struct SingleCellConfig {
    uint32_t point_bucket_tension_limit{2u};
    uint64_t step_fuel_budget{1200000ULL};
    uint64_t higher_order_quota_num{1ULL};
    uint64_t higher_order_quota_den{2ULL};
    uint32_t max_world_dag_nodes{6u};       // Frozen TaskProg synthesis node bound in nu
    uint32_t sham_burn_ticks{0u};           // External MatchedCostSham control on WorldScalar
    uint32_t higher_order_sham_ticks{0u};   // External MatchedCostSham control on TraceAst
    bool drop_higher_order_output{false};   // External OutputDropped control
    CallGraphPolicy call_policy{CallGraphPolicy::FrozenAcyclicDAG};
};

struct SingleCellState {
    PerceptualStore P{};
    std::vector<PersistentStructureEntry> G{};
    ProvisionalQuotientState Q{};
    std::vector<CellHistoryEvent> H{};
    DualLedgerMeter W{};
    std::vector<UnsatisfiedObligation> U{};

    uint64_t step_counter{0};
    uint32_t next_organ_id{1};
    uint64_t next_obligation_id{1};
    uint32_t active_value_organ_id{0}; // 0 => using provisional Q buckets only
    uint64_t current_context_discovery_ticks{0};
    bool current_context_consolidated{false};

    uint64_t total_pos_pole{0};
    uint64_t active_neg_pole{0};
    uint64_t historical_neg_pole{0};       // Bound strictly to concrete organ prediction mismatches
    uint64_t provisional_conflict_count{0}; // Observational bucket split count (not program neg_pole)

    bool has_work_tension(const SingleCellConfig& cfg) const noexcept {
        if (active_value_organ_id != 0u) return false;
        return Q.buckets.size() > cfg.point_bucket_tension_limit;
    }

    bool is_at_local_fixed_point(const SingleCellConfig& cfg) const noexcept {
        return U.empty() && active_neg_pole == 0u && !has_work_tension(cfg);
    }

    std::string deterministic_logical_digest() const {
        fn_shared::Sha256 h;
        h.update_u64(step_counter);
        h.update_u32(next_organ_id);
        h.update_u64(next_obligation_id);
        h.update_u32(active_value_organ_id);
        h.update_u64(current_context_discovery_ticks);
        h.update_u8(current_context_consolidated ? 1u : 0u);
        h.update_u64(total_pos_pole);
        h.update_u64(active_neg_pole);
        h.update_u64(historical_neg_pole);
        h.update_u64(provisional_conflict_count);
        h.update_u64(W.vm_ticks);
        h.update_u64(W.ast_meta_ops);
        h.update_u64(W.candidates_evaluated);
        h.update_u64(W.nodes_copied_or_checked);

        h.update_u32(static_cast<uint32_t>(P.sensory_episodes.size()));
        for (const auto& e : P.sensory_episodes) {
            h.update_u64(e.seq_id);
            h.update_i64(e.x_cur);
            h.update_u8(e.has_prev_x ? 1u : 0u);
            h.update_i64(e.x_prev);
            h.update_i64(e.y_obs);
        }
        h.update_u32(static_cast<uint32_t>(P.all_sensory_episodes.size()));
        for (const auto& e : P.all_sensory_episodes) {
            h.update_u64(e.seq_id);
            h.update_i64(e.x_cur);
            h.update_i64(e.y_obs);
        }
        h.update_u32(static_cast<uint32_t>(P.completed_contexts.size()));
        for (const auto& ctx : P.completed_contexts) {
            h.update_u64(ctx.context_id);
            h.update_u32(ctx.solved_by_organ_id);
            h.update_u64(ctx.discovery_ticks_spent);
            h.update_u8(ctx.consolidated_by_higher_order ? 1u : 0u);
            h.update_u32(static_cast<uint32_t>(ctx.episodes.size()));
            for (const auto& ep : ctx.episodes) {
                h.update_i64(ep.x_cur);
                h.update_i64(ep.y_obs);
            }
        }
        h.update_u32(static_cast<uint32_t>(G.size()));
        for (const auto& g : G) {
            h.update_u32(g.organ_id);
            h.update(g.ast_sha256);
            h.update_u64(g.kraft_bits);
            h.update_u64(g.birth_step);
            h.update_u64(g.birth_variation_ticks);
            h.update_u64(g.birth_replay_ticks);
            h.update_u8(g.active ? 1u : 0u);
            h.update_u64(g.pos_pole);
            h.update_u64(g.active_neg_pole);
            h.update_u64(g.historical_neg_pole);
        }
        h.update_u8(static_cast<uint8_t>(Q.kind));
        h.update_u32(static_cast<uint32_t>(Q.buckets.size()));
        for (const auto& b : Q.buckets) {
            h.update_u32(b.bucket_id);
            h.update_i64(b.representative_y);
            h.update_u8(b.conflicted ? 1u : 0u);
            h.update_u32(static_cast<uint32_t>(b.member_xs.size()));
            for (int64_t mx : b.member_xs) h.update_i64(mx);
        }
        h.update_u32(static_cast<uint32_t>(U.size()));
        for (const auto& u : U) {
            h.update_u64(u.obligation_id);
            h.update_u8(static_cast<uint8_t>(u.kind));
            h.update_i64(u.x_cur);
            h.update_i64(u.expected_y);
        }
        h.update_u32(static_cast<uint32_t>(H.size()));
        for (const auto& ev : H) {
            h.update_u64(ev.event_seq);
            h.update(ev.event_kind);
            h.update(ev.outcome_class);
            h.update_u64(ev.pos_increment);
            h.update_u64(ev.neg_increment);
            h.update_u8(ev.semantic_counterexample ? 1u : 0u);
            h.update_u64(ev.spent_ticks);
            h.update_u32(ev.subject_organ_id);
            h.update(ev.ast_sha256);
        }
        return h.digest_hex();
    }
};

struct PreRankAstRecord {
    uint32_t emit_index{0};
    std::string source_tag{};
    uint32_t emitter_organ_id{0};
    std::string ast_sha256{};
    ProgObj prog{};
    TaintSet consumed_parent_ids{};
    TaintSet called_parent_ids{};
};

struct StepExecutionReceipt {
    uint64_t step_index{0};
    bool had_prediction{false};
    int64_t predicted_y{0};
    std::string practice_outcome_class{};
    bool entered_variation{false};
    bool at_fixed_point_after{false};
    uint32_t committed_value_organ_id{0};
    uint32_t committed_method_organ_id{0};
    uint64_t alg_ticks_spent{0};
    uint64_t higher_order_variation_ticks_spent{0};
    uint64_t cpu_ns_spent{0};
    uint64_t wall_ns_spent{0};
    uint64_t observer_cpu_ns_spent{0};
    TaintSet step_called_organ_ids{};
    TaintSet higher_order_called_organ_ids{};
    std::vector<PreRankAstRecord> pre_rank_ast_stream{};
    std::vector<PreRankAstRecord> higher_order_pre_rank_ast_stream{};
};

inline std::vector<ProgOrganSlot> collect_active_organ_slots(const std::vector<PersistentStructureEntry>& G) {
    std::vector<ProgOrganSlot> out;
    for (const auto& g : G) {
        if (g.active) out.push_back(ProgOrganSlot{g.organ_id, g.prog});
    }
    return out;
}

// Runtime step-invariant check mirroring `single_cell_transition_invariants.lean`
inline bool verify_step_transition_invariants(
    const SingleCellState& before,
    const SingleCellState& after,
    const SingleCellConfig& cfg) noexcept {
    if (before.H.size() > after.H.size()) return false;
    for (size_t i = 0; i < before.H.size(); ++i) {
        if (!(before.H[i] == after.H[i])) return false;
    }
    if (after.W.vm_ticks < before.W.vm_ticks) return false;
    if (after.historical_neg_pole < before.historical_neg_pole) return false;
    if (after.Q.proved_mathematical_quotient) return false;
    for (const auto& b : after.Q.buckets) {
        if (b.proved_mathematical_quotient) return false;
    }
    if (!after.U.empty() && after.is_at_local_fixed_point(cfg)) return false;
    for (const auto& ev : after.H) {
        if (ev.semantic_counterexample && ev.subject_organ_id == 0u) return false;
    }
    return true;
}

// ============================================================================
// Domain-Lawful Exact Residual Check on Int128 (Constraint 5 / R3-P0-03)
//   - Add / Sub: checked Int128 bijection + int64 immediate fit + exact roundtrip
//   - Mul      : requires known[k] != 0 AND target[k] % known[k] == 0 AND exact roundtrip
//   - Div / Mod: non-injective -> NEVER assumed to have unique scalar inverse!
// ============================================================================
inline bool try_solve_exact_domain_residual(
    fn_shared::AluOp op,
    bool known_on_lhs,
    const std::vector<int64_t>& known_vals,
    const std::vector<int64_t>& target_vals,
    int64_t& out_const) noexcept {
    if (known_vals.empty() || known_vals.size() != target_vals.size()) return false;
    if (op == fn_shared::AluOp::Div || op == fn_shared::AluOp::Mod) {
        return false; // Non-injective integer ops: forbidden from inverse assumption
    }

    bool first_set = false;
    int64_t c_cand = 0;
    const __int128 kMinI64 = static_cast<__int128>(std::numeric_limits<int64_t>::min());
    const __int128 kMaxI64 = static_cast<__int128>(std::numeric_limits<int64_t>::max());

    for (size_t k = 0; k < known_vals.size(); ++k) {
        __int128 kv = static_cast<__int128>(known_vals[k]);
        __int128 tv = static_cast<__int128>(target_vals[k]);
        std::optional<__int128> c_opt;

        if (op == fn_shared::AluOp::Add) {
            c_opt = fn_shared::checked_sub_i128(tv, kv);
        } else if (op == fn_shared::AluOp::Sub) {
            if (known_on_lhs) {
                // known - c == target  <=>  c = known - target
                c_opt = fn_shared::checked_sub_i128(kv, tv);
            } else {
                // c - known == target  <=>  c = target + known
                c_opt = fn_shared::checked_add_i128(tv, kv);
            }
        } else if (op == fn_shared::AluOp::Mul) {
            if (kv == 0) return false; // 0 * c = target has either 0 or infinitely many solutions!
            auto rem = fn_shared::checked_emod_i128(tv, kv);
            if (!rem.has_value() || *rem != 0) return false;
            c_opt = fn_shared::checked_ediv_i128(tv, kv);
        } else {
            return false;
        }

        if (!c_opt.has_value() || *c_opt < kMinI64 || *c_opt > kMaxI64) return false;
        int64_t ck = static_cast<int64_t>(*c_opt);

        // Mandatory forward roundtrip verification under exact VM Alu2 semantics
        fn_shared::RuntimeVal lhs_rv = fn_shared::RuntimeVal::make_i128(known_on_lhs ? known_vals[k] : ck);
        fn_shared::RuntimeVal rhs_rv = fn_shared::RuntimeVal::make_i128(known_on_lhs ? ck : known_vals[k]);
        fn_shared::RuntimeVal check_rv{};
        if (fn_shared::vm_detail::eval_alu2(op, fn_shared::CarrierTag::Int128, 0u, lhs_rv, rhs_rv, check_rv) !=
                fn_shared::ExecStatus::Ok ||
            check_rv.lanes[0] != tv) {
            return false;
        }

        if (!first_set) {
            c_cand = ck;
            first_set = true;
        } else if (ck != c_cand) {
            return false;
        }
    }
    out_const = c_cand;
    return first_set;
}

// ============================================================================
// Shared Symmetric 5-Op Scalar DAG Pool Over Anchor Coordinates (R2-P0-01 Fixed)
// Used identically for single-context constant grounding (m = 1) and
// multi-context higher-order scalar sub-expressions (m >= 2).
// ZERO `{Div, Sub}` filter, ZERO `y0 - k*x0` loop, ZERO stage-quota bias!
// ============================================================================
struct ScalarDagNodeSpec {
    bool is_var{true};
    uint8_t var_slot{0};
    fn_shared::AluOp op{fn_shared::AluOp::Add};
    int32_t left_idx{-1};
    int32_t right_idx{-1};
    uint8_t tier{0};
    uint32_t dag_nodes{1};
    uint32_t alu_ops{0};
    bool is_fiber_alt{false};
    std::vector<int64_t> values{};
};

struct UniformScalarDagPool {
    std::vector<ScalarDagNodeSpec> nodes{};
    std::map<std::vector<int64_t>, int32_t> vec_to_rep_idx{};
    std::map<std::vector<int64_t>, std::vector<int32_t>> vec_to_fiber_idxs{};

    uint32_t count_merged_dag_nodes(const std::vector<int32_t>& roots) const {
        std::set<int32_t> vis;
        std::function<void(int32_t)> dfs = [&](int32_t u) {
            if (u < 0 || !vis.insert(u).second) return;
            const auto& nd = nodes[static_cast<size_t>(u)];
            if (!nd.is_var) {
                dfs(nd.left_idx);
                dfs(nd.right_idx);
            }
        };
        for (int32_t r : roots) dfs(r);
        return static_cast<uint32_t>(vis.size());
    }

    uint32_t count_merged_alu_ops(const std::vector<int32_t>& roots) const {
        std::set<int32_t> vis;
        uint32_t ops = 0u;
        std::function<void(int32_t)> dfs = [&](int32_t u) {
            if (u < 0 || !vis.insert(u).second) return;
            const auto& nd = nodes[static_cast<size_t>(u)];
            if (!nd.is_var) {
                ++ops;
                dfs(nd.left_idx);
                dfs(nd.right_idx);
            }
        };
        for (int32_t r : roots) dfs(r);
        return ops;
    }
};

inline UniformScalarDagPool build_uniform_scalar_dag_pool(
    const std::vector<std::array<int64_t, 4>>& anchor_tuples,
    uint8_t max_tier,
    ProvisionalQuotientState& q_state,
    FuelStack& fuel,
    DualLedgerMeter& meter) {
    UniformScalarDagPool pool;
    if (anchor_tuples.empty()) return pool;
    const size_t m = anchor_tuples.size();

    static constexpr std::array<fn_shared::AluOp, 5> kAll5Ops{
        fn_shared::AluOp::Add,
        fn_shared::AluOp::Sub,
        fn_shared::AluOp::Mul,
        fn_shared::AluOp::Div,
        fn_shared::AluOp::Mod,
    };

    auto vec_key_str = [](const std::vector<int64_t>& v) -> std::string {
        std::ostringstream oss;
        oss << "S:";
        for (int64_t x : v) oss << x << ",";
        return oss.str();
    };

    auto try_insert = [&](ScalarDagNodeSpec spec, size_t max_pool_cap) -> bool {
        auto it = pool.vec_to_rep_idx.find(spec.values);
        if (it != pool.vec_to_rep_idx.end()) {
            q_state.dormant_fiber_ast_shas[vec_key_str(spec.values)].push_back(
                "scalar_dag_op_" + std::to_string(static_cast<int>(spec.op)) + "_" +
                std::to_string(spec.left_idx) + "_" + std::to_string(spec.right_idx));
            auto& fib = pool.vec_to_fiber_idxs[spec.values];
            if (fib.size() < 6u) {
                spec.is_fiber_alt = true;
                int32_t fidx = static_cast<int32_t>(pool.nodes.size());
                fib.push_back(fidx);
                pool.nodes.push_back(std::move(spec));
            }
            return true;
        }
        if (pool.vec_to_rep_idx.size() >= max_pool_cap) return true;
        int32_t idx = static_cast<int32_t>(pool.nodes.size());
        pool.vec_to_rep_idx[spec.values] = idx;
        pool.vec_to_fiber_idxs[spec.values].push_back(idx);
        pool.nodes.push_back(std::move(spec));
        return true;
    };

    // Tier 0: Var(0..3)
    for (uint8_t v = 0; v < 4u; ++v) {
        if (!fuel.spend(1, &meter)) return pool;
        ScalarDagNodeSpec sp;
        sp.is_var = true;
        sp.var_slot = v;
        sp.tier = 0u;
        sp.dag_nodes = 1u;
        sp.values.reserve(m);
        for (size_t k = 0; k < m; ++k) sp.values.push_back(anchor_tuples[k][v]);
        int32_t idx = static_cast<int32_t>(pool.nodes.size());
        if (!pool.vec_to_rep_idx.count(sp.values)) pool.vec_to_rep_idx[sp.values] = idx;
        pool.vec_to_fiber_idxs[sp.values].push_back(idx);
        pool.nodes.push_back(std::move(sp));
    }

    auto eval_pair = [&](int32_t li, int32_t ri, fn_shared::AluOp op, uint8_t tier_out, size_t cap) -> bool {
        const auto& ln = pool.nodes[static_cast<size_t>(li)];
        const auto& rn = pool.nodes[static_cast<size_t>(ri)];
        std::vector<int64_t> out_v(m, 0);
        for (size_t k = 0; k < m; ++k) {
            int64_t lv = ln.values[k];
            int64_t rv = rn.values[k];
            if (op == fn_shared::AluOp::Div) {
                if (rv == 0) return true;
                if (static_cast<__int128>(lv) % static_cast<__int128>(rv) != 0) return true;
            } else if (op == fn_shared::AluOp::Mod) {
                if (rv == 0) return true;
            }
            if (!fuel.spend(1, &meter)) return false;
            fn_shared::RuntimeVal res_rv{};
            if (fn_shared::vm_detail::eval_alu2(
                    op, fn_shared::CarrierTag::Int128, 0u,
                    fn_shared::RuntimeVal::make_i128(lv),
                    fn_shared::RuntimeVal::make_i128(rv), res_rv) != fn_shared::ExecStatus::Ok) {
                return true;
            }
            __int128 v128 = res_rv.lanes[0];
            if (v128 < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
                v128 > static_cast<__int128>(std::numeric_limits<int64_t>::max())) {
                return true;
            }
            out_v[k] = static_cast<int64_t>(v128);
        }
        ScalarDagNodeSpec ns;
        ns.is_var = false;
        ns.op = op;
        ns.left_idx = li;
        ns.right_idx = ri;
        ns.tier = tier_out;
        ns.dag_nodes = pool.count_merged_dag_nodes({li, ri}) + 1u;
        ns.alu_ops = pool.count_merged_alu_ops({li, ri}) + 1u;
        ns.values = std::move(out_v);
        return try_insert(std::move(ns), cap);
    };

    const size_t n_t0 = pool.nodes.size();
    if (max_tier >= 1u) {
        // Tier 1: Interleave ALL 5 Alu2 ops fairly on every pair (i, j) in Tier 0 x Tier 0
        for (size_t i = 0; i < n_t0; ++i) {
            for (size_t j = 0; j < n_t0; ++j) {
                for (fn_shared::AluOp op : kAll5Ops) {
                    bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
                    bool skip_self = (op == fn_shared::AluOp::Sub || op == fn_shared::AluOp::Div || op == fn_shared::AluOp::Mod);
                    if (is_comm && j < i) continue;
                    if (skip_self && i == j) continue;
                    if (!eval_pair(static_cast<int32_t>(i), static_cast<int32_t>(j), op, 1u, 128u)) return pool;
                }
            }
        }
    }

    const size_t n_t1 = pool.nodes.size();
    if (max_tier >= 2u) {
        // Tier 2: Interleave ALL 5 Alu2 ops fairly on every pair (i, j) in Tier <=1 x Tier <=1
        for (size_t i = 0; i < n_t1; ++i) {
            for (size_t j = 0; j < n_t1; ++j) {
                if (i < n_t0 && j < n_t0) continue;
                for (fn_shared::AluOp op : kAll5Ops) {
                    bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
                    bool skip_self = (op == fn_shared::AluOp::Sub || op == fn_shared::AluOp::Div || op == fn_shared::AluOp::Mod);
                    if (is_comm && j < i) continue;
                    if (skip_self && i == j) continue;
                    if (!eval_pair(static_cast<int32_t>(i), static_cast<int32_t>(j), op, 2u, 16384u)) return pool;
                }
            }
        }
    }

    // Tiers 3..max_tier: Interleave ALL 5 ops and ALL 4 Tier-0 coordinates with strictly equal
    // per-(alu_ops, op) opportunity ordered by (dag_nodes, index) so Mod remainders never starve Mul/Add/Sub/Div!
    size_t prev_lo = n_t1;
    size_t prev_hi = pool.nodes.size();
    for (uint8_t t = 3u; t <= max_tier; ++t) {
        std::map<std::pair<uint32_t, uint8_t>, std::vector<size_t>> by_alu_op;
        for (size_t i = prev_lo; i < prev_hi; ++i) {
            if (pool.nodes[i].is_fiber_alt) continue;
            bool huge = false;
            for (int64_t v : pool.nodes[i].values) {
                if (v > 1000000LL || v < -1000000LL) { huge = true; break; }
            }
            if (huge) continue;
            by_alu_op[{pool.nodes[i].alu_ops, static_cast<uint8_t>(pool.nodes[i].op)}].push_back(i);
        }
        std::vector<size_t> expand_indices;
        for (size_t rank = 0; rank < 256u; ++rank) {
            for (auto& [k, bucket] : by_alu_op) {
                (void)k;
                if (rank < bucket.size()) expand_indices.push_back(bucket[rank]);
            }
        }

        size_t cap_t = (t == 3u) ? 65536u : 131072u;
        for (size_t i : expand_indices) {
            for (size_t v = 0; v < n_t0; ++v) {
                for (fn_shared::AluOp op : kAll5Ops) {
                    bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
                    if (!eval_pair(static_cast<int32_t>(i), static_cast<int32_t>(v), op, t, cap_t)) return pool;
                    if (!is_comm) {
                        if (!eval_pair(static_cast<int32_t>(v), static_cast<int32_t>(i), op, t, cap_t)) return pool;
                    }
                }
            }
        }
        prev_lo = prev_hi;
        prev_hi = pool.nodes.size();
    }
    return pool;
}

// ============================================================================
// Unified Epistemic Obligation Specification (R3-P0-06 / Mandatory Constraint 4)
// ============================================================================
enum class ObligationTargetKind : uint8_t {
    WorldScalar = 0, // Synthesize TaskProg mapping world observations -> Scalar
    TraceAst    = 1, // Synthesize LearnerProg mapping anchor observations -> TaskProg AstHandle
};

struct ObligationCase {
    std::vector<int64_t> inputs{};
    int64_t expected_scalar{0};
    std::vector<SensoryEpisode> verify_episodes{};
    uint64_t baseline_discovery_ticks{0};
};

struct EpistemicObligationSpec {
    ObligationTargetKind target_kind{ObligationTargetKind::WorldScalar};
    uint8_t param_argc{1};
    std::vector<ObligationCase> cases{};
};

// ============================================================================
// DAG-Sharing MetaProg Builder for Ast-Typed Expressions in Unified U
// ============================================================================
struct LearnerDagAssembler {
    ProgObj prog{};
    const UniformScalarDagPool& spool;
    std::map<uint8_t, int32_t> var_cache{};
    std::map<int64_t, int32_t> lit_cache{};
    std::map<std::tuple<uint8_t, int32_t, int32_t>, int32_t> alu_cache{};
    std::map<int32_t, int32_t> sdag_memo{};

    explicit LearnerDagAssembler(const UniformScalarDagPool& sp) : spool(sp) {
        prog.header.prog_kind = ProgKind::LearnerProg;
        prog.header.param_argc = 4u;
        prog.header.return_arity = 1u;
    }

    int32_t emit_var(uint8_t slot) {
        auto it = var_cache.find(slot);
        if (it != var_cache.end()) return it->second;
        int32_t id = prog.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), slot});
        var_cache[slot] = id;
        return id;
    }

    int32_t emit_lit(int64_t v) {
        auto it = lit_cache.find(v);
        if (it != lit_cache.end()) return it->second;
        MetaNode ln;
        ln.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
        ln.imm_i64 = v;
        int32_t id = prog.add_node(ln);
        lit_cache[v] = id;
        return id;
    }

    int32_t emit_scalar_spec(int32_t sidx) {
        auto it = sdag_memo.find(sidx);
        if (it != sdag_memo.end()) return it->second;
        const auto& sp = spool.nodes[static_cast<size_t>(sidx)];
        int32_t id = -1;
        if (sp.is_var) {
            id = emit_var(sp.var_slot);
        } else {
            int32_t l = emit_scalar_spec(sp.left_idx);
            int32_t r = emit_scalar_spec(sp.right_idx);
            auto key = std::make_tuple(static_cast<uint8_t>(sp.op), l, r);
            auto ait = alu_cache.find(key);
            if (ait != alu_cache.end()) {
                id = ait->second;
            } else {
                MetaNode an;
                an.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                an.subop = static_cast<uint8_t>(sp.op);
                an.ch = {l, r, -1, -1};
                id = prog.add_node(an);
                alu_cache[key] = id;
            }
        }
        sdag_memo[sidx] = id;
        return id;
    }

    int32_t emit_ast_header(uint8_t target_argc = 1u) {
        MetaNode hn;
        hn.op = static_cast<uint8_t>(MetaOp::AstConstruct);
        hn.subop = 0u;
        hn.bound_slot = static_cast<int8_t>(target_argc);
        return prog.add_node(hn);
    }

    int32_t emit_ast_push(int32_t h_prev, uint8_t target_op, uint8_t target_subop,
                          int32_t t_ch0, int32_t t_ch1, int32_t dyn_imm_node, int64_t static_imm = 0) {
        int32_t c0_n = (t_ch0 >= 0) ? emit_lit(t_ch0) : -1;
        int32_t c1_n = (t_ch1 >= 0) ? emit_lit(t_ch1) : -1;
        MetaNode pn;
        pn.op = static_cast<uint8_t>(MetaOp::AstConstruct);
        pn.subop = static_cast<uint8_t>(target_subop + 1u);
        pn.bound_slot = static_cast<int8_t>(target_op);
        pn.imm_i64 = static_imm;
        pn.ch = {h_prev, c0_n, c1_n, dyn_imm_node};
        return prog.add_node(pn);
    }
};

// ============================================================================
// SingleCellEngine: Pure Endogenous State-Transition Law (Zero Level Branches)
// ============================================================================
class SingleCellEngine {
public:
    // Transition into a new environmental context while archiving the previous context's
    // raw sensory episodes into P.completed_contexts (ZERO host-synthesized ASTs stored!).
    static void enter_new_context(SingleCellState& state) {
        if (state.P.sensory_episodes.size() >= 2u && state.active_neg_pole == 0u && state.U.empty()) {
            state.P.completed_contexts.push_back(CompletedContextRecord{
                state.P.completed_contexts.size(),
                state.P.sensory_episodes,
                state.active_value_organ_id,
                state.current_context_discovery_ticks,
                state.current_context_consolidated});
        }
        state.P.sensory_episodes.clear();
        state.Q = ProvisionalQuotientState{};
        state.U.clear();
        state.active_value_organ_id = 0u;
        state.active_neg_pole = 0u;
        state.current_context_discovery_ticks = 0u;
        state.current_context_consolidated = false;
    }

    static bool predict_only(
        const SingleCellState& state,
        int64_t x_cur,
        bool has_prev_x,
        int64_t x_prev,
        int64_t& y_pred_out,
        FuelStack& fuel,
        DualLedgerMeter& meter,
        bool enable_lineage_tracking = false) {
        if (state.active_value_organ_id != 0u) {
            const PersistentStructureEntry* act = nullptr;
            for (const auto& g : state.G) {
                if (g.active && g.organ_id == state.active_value_organ_id) { act = &g; break; }
            }
            if (act) {
                std::vector<MetaValue> args{MetaValue::make_scalar(x_cur)};
                if (act->prog.header.param_argc >= 2u) {
                    if (!has_prev_x) return false;
                    args.push_back(MetaValue::make_scalar(x_prev));
                }
                MetaHandleArena arena;
                auto slots = collect_active_organ_slots(state.G);
                auto er = eval_prog_obj(
                    act->prog, args, {}, {}, arena, fuel, meter, {}, 0, false,
                    &slots, enable_lineage_tracking);
                if (er.status != fn_shared::ExecStatus::Ok || er.val.kind != MetaValKind::Scalar) {
                    return false;
                }
                y_pred_out = static_cast<int64_t>(er.val.scalar.lanes[0]);
                return true;
            }
        }

        // Provisional Q_t lookup (innate exact equality `=` ONLY; NEVER Euclidean nearest-neighbor)
        if (state.Q.buckets.empty()) return false;
        if (state.Q.kind == ProvisionalQuotientKind::ChaosUndifferentiated) {
            if (!fuel.spend(1, &meter)) return false;
            y_pred_out = state.Q.buckets[0].representative_y;
            return true;
        }
        for (const auto& b : state.Q.buckets) {
            if (!fuel.spend(1, &meter)) return false;
            if (b.conflicted) continue;
            for (int64_t mx : b.member_xs) {
                if (mx == x_cur) {
                    y_pred_out = b.representative_y;
                    return true;
                }
            }
        }
        return false;
    }

    static StepExecutionReceipt step_practice(
        SingleCellState& state,
        int64_t x_cur,
        int64_t y_obs,
        const SingleCellConfig& cfg = {},
        const ObservationShellConfig& obs_cfg = {}) {
        StepExecutionReceipt rec;
        rec.step_index = state.step_counter++;

        uint64_t t0_ticks = state.W.vm_ticks;
        uint64_t c0_ns = read_thread_cpu_ns();
        uint64_t w0_ns = read_monotonic_wall_ns();
        uint64_t obs0_ns = state.W.observer_cpu_ns;

        FuelStack step_fuel(cfg.step_fuel_budget);

        bool has_prev_x = !state.P.sensory_episodes.empty();
        int64_t x_prev = has_prev_x ? state.P.sensory_episodes.back().x_cur : 0;

        // 1. Evaluate current response (distinguishing concrete organ prediction vs provisional bucket!)
        int64_t y_pred = 0;
        const uint32_t predictor_organ_id = state.active_value_organ_id;
        bool predicted = predict_only(
            state, x_cur, has_prev_x, x_prev, y_pred, step_fuel, state.W, obs_cfg.enable_lineage_tracking);
        rec.had_prediction = predicted;
        rec.predicted_y = y_pred;

        uint64_t pred_ticks = std::max<uint64_t>(1ULL, state.W.vm_ticks - t0_ticks);
        if (!predicted) {
            state.U.push_back(UnsatisfiedObligation{
                state.next_obligation_id++, rec.step_index, ObligationKind::UnknownPrediction,
                x_cur, has_prev_x, x_prev, y_obs});
            rec.practice_outcome_class = "InsufficientObservation";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "PracticeUnknown", "InsufficientObservation", "ProbeCapReached",
                x_cur, false, 0, y_obs, 0u, 0u, false, false, pred_ticks, predictor_organ_id, ""});
        } else if (y_pred == y_obs) {
            ++state.total_pos_pole;
            for (auto& g : state.G) {
                if (g.organ_id == predictor_organ_id) ++g.pos_pole;
            }
            rec.practice_outcome_class = "VerifiedMatch";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "PracticeMatch", "VerifiedMatch", "Ok",
                x_cur, true, y_pred, y_obs, 1u, 0u, false, false, pred_ticks, predictor_organ_id, ""});
        } else if (predictor_organ_id != 0u) {
            // R2-P0-04: Concrete active structure made a falsified prediction -> genuine semantic counterexample!
            ++state.active_neg_pole;
            ++state.historical_neg_pole;
            for (auto& g : state.G) {
                if (g.organ_id == predictor_organ_id) {
                    ++g.active_neg_pole;
                    ++g.historical_neg_pole;
                }
            }
            state.U.push_back(UnsatisfiedObligation{
                state.next_obligation_id++, rec.step_index, ObligationKind::ActiveMismatch,
                x_cur, has_prev_x, x_prev, y_obs});
            rec.practice_outcome_class = "VerifiedSemanticMismatch";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "PracticeMismatch", "VerifiedSemanticMismatch", "Ok",
                x_cur, true, y_pred, y_obs, 0u, 1u, true, false, pred_ticks, predictor_organ_id, ""});
        } else {
            // R2-P0-04: Provisional bucket disagreement (no program in G_t predicted!) -> classification conflict ONLY!
            ++state.provisional_conflict_count;
            rec.practice_outcome_class = "InsufficientObservation";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "ProvisionalClassificationSplit", "InsufficientObservation", "Ok_Undecided",
                x_cur, true, y_pred, y_obs, 0u, 0u, false, true, pred_ticks, 0u, ""});
        }

        // 2. Record sensory episode & update provisional buckets if no active organ yet
        bool single_var_collision = false;
        for (const auto& ep : state.P.sensory_episodes) {
            if (ep.x_cur == x_cur && ep.y_obs != y_obs) {
                single_var_collision = true;
                break;
            }
        }
        SensoryEpisode cur_ep{rec.step_index, x_cur, has_prev_x, x_prev, y_obs};
        state.P.sensory_episodes.push_back(cur_ep);
        state.P.all_sensory_episodes.push_back(cur_ep);

        if (state.active_value_organ_id == 0u) {
            if (single_var_collision) {
                state.Q.kind = ProvisionalQuotientKind::PointEqualitySplit;
                for (auto& b : state.Q.buckets) {
                    if (std::find(b.member_xs.begin(), b.member_xs.end(), x_cur) != b.member_xs.end()) {
                        b.conflicted = true;
                    }
                }
                state.U.push_back(UnsatisfiedObligation{
                    state.next_obligation_id++, rec.step_index,
                    ObligationKind::UnknownUnderCurrentRepresentationAndBudget,
                    x_cur, has_prev_x, x_prev, y_obs});
            } else if (state.Q.buckets.empty()) {
                ProvisionalBucket b0;
                b0.bucket_id = 0u;
                b0.representative_y = y_obs;
                b0.member_xs.push_back(x_cur);
                b0.proved_mathematical_quotient = false;
                state.Q.kind = ProvisionalQuotientKind::ChaosUndifferentiated;
                state.Q.proved_mathematical_quotient = false;
                state.Q.buckets.push_back(std::move(b0));
                state.U.clear();
            } else if (state.Q.kind == ProvisionalQuotientKind::ChaosUndifferentiated) {
                if (state.Q.buckets[0].representative_y == y_obs) {
                    if (std::find(state.Q.buckets[0].member_xs.begin(),
                                  state.Q.buckets[0].member_xs.end(), x_cur) == state.Q.buckets[0].member_xs.end()) {
                        state.Q.buckets[0].member_xs.push_back(x_cur);
                    }
                    state.U.clear();
                } else {
                    state.Q.kind = ProvisionalQuotientKind::PointEqualitySplit;
                    ProvisionalBucket b1;
                    b1.bucket_id = static_cast<uint32_t>(state.Q.buckets.size());
                    b1.representative_y = y_obs;
                    b1.member_xs.push_back(x_cur);
                    b1.proved_mathematical_quotient = false;
                    state.Q.buckets.push_back(std::move(b1));
                    if (!state.has_work_tension(cfg)) {
                        state.U.clear();
                    }
                }
            } else if (state.Q.kind == ProvisionalQuotientKind::PointEqualitySplit) {
                bool found_pt = false;
                for (auto& b : state.Q.buckets) {
                    if (std::find(b.member_xs.begin(), b.member_xs.end(), x_cur) != b.member_xs.end()) {
                        found_pt = true;
                        break;
                    }
                }
                if (!found_pt) {
                    ProvisionalBucket bn;
                    bn.bucket_id = static_cast<uint32_t>(state.Q.buckets.size());
                    bn.representative_y = y_obs;
                    bn.member_xs.push_back(x_cur);
                    bn.proved_mathematical_quotient = false;
                    state.Q.buckets.push_back(std::move(bn));
                }
                if (!state.has_work_tension(cfg)) {
                    state.U.clear();
                }
            }
        }

        // 3. Check Local Fixed Point BEFORE any structural generation
        if (state.is_at_local_fixed_point(cfg)) {
            rec.entered_variation = false;
            rec.at_fixed_point_after = true;
            finalize_step_clocks(state, rec, t0_ticks, c0_ns, w0_ns, obs0_ns);
            return rec;
        }

        // 4. Unified Structural Variation U(C_t, O_world)
        rec.entered_variation = true;
        EpistemicObligationSpec world_ob = build_world_obligation(state.P.sensory_episodes);
        bool world_solved = run_unified_variation(
            state, world_ob, cfg, obs_cfg, step_fuel,
            rec.pre_rank_ast_stream, rec.step_called_organ_ids, rec);

        // 5. If current world context is now resolved and >= 2 unconsolidated contexts exist in P_t,
        //    form TraceAst obligation O_trace and invoke the EXACT SAME run_unified_variation!
        if (world_solved && !state.current_context_consolidated && !step_fuel.exhausted) {
            EpistemicObligationSpec trace_ob = build_unconsolidated_trace_obligation(state);
            if (trace_ob.cases.size() > cfg.point_bucket_tension_limit && step_fuel.min_remaining() >= 256ULL) {
                uint64_t ho_t0 = state.W.vm_ticks;
                bool trace_solved = run_unified_variation(
                    state, trace_ob, cfg, obs_cfg, step_fuel,
                    rec.higher_order_pre_rank_ast_stream, rec.higher_order_called_organ_ids, rec);
                rec.higher_order_variation_ticks_spent = state.W.vm_ticks - ho_t0;
                if (trace_solved) {
                    for (auto& ctx : state.P.completed_contexts) {
                        if (ctx.episodes.size() >= 2u && !has_collision_in_episodes(ctx.episodes)) {
                            ctx.consolidated_by_higher_order = true;
                        }
                    }
                    state.current_context_consolidated = true;
                }
            }
        }

        rec.at_fixed_point_after = state.is_at_local_fixed_point(cfg);
        finalize_step_clocks(state, rec, t0_ticks, c0_ns, w0_ns, obs0_ns);
        return rec;
    }

    static bool query_clean(
        const SingleCellState& state,
        int64_t x_cur,
        bool has_prev_x,
        int64_t x_prev,
        int64_t& y_out) {
        FuelStack fs(50000ULL);
        DualLedgerMeter dm;
        return predict_only(state, x_cur, has_prev_x, x_prev, y_out, fs, dm, false);
    }

private:
    static bool has_collision_in_episodes(const std::vector<SensoryEpisode>& eps) noexcept {
        for (size_t i = 0; i < eps.size(); ++i) {
            for (size_t j = i + 1; j < eps.size(); ++j) {
                if (eps[i].x_cur == eps[j].x_cur && eps[i].y_obs != eps[j].y_obs) return true;
            }
        }
        return false;
    }

    static bool extract_two_distinct_anchors(
        const std::vector<SensoryEpisode>& eps,
        std::array<int64_t, 4>& out_anchors) noexcept {
        if (eps.size() < 2u) return false;
        const auto& a0 = eps[0];
        for (size_t k = 1u; k < eps.size(); ++k) {
            if (eps[k].x_cur != a0.x_cur || eps[k].y_obs != a0.y_obs) {
                out_anchors = {a0.x_cur, a0.y_obs, eps[k].x_cur, eps[k].y_obs};
                return true;
            }
        }
        return false;
    }

    static EpistemicObligationSpec build_world_obligation(const std::vector<SensoryEpisode>& eps) {
        EpistemicObligationSpec ob;
        ob.target_kind = ObligationTargetKind::WorldScalar;
        bool need_lag = has_collision_in_episodes(eps);
        ob.param_argc = need_lag ? 2u : 1u;
        for (const auto& ep : eps) {
            if (need_lag && !ep.has_prev_x) continue;
            ObligationCase c;
            c.inputs.push_back(ep.x_cur);
            if (need_lag) c.inputs.push_back(ep.x_prev);
            c.expected_scalar = ep.y_obs;
            ob.cases.push_back(std::move(c));
        }
        return ob;
    }

    static EpistemicObligationSpec build_unconsolidated_trace_obligation(const SingleCellState& state) {
        EpistemicObligationSpec ob;
        ob.target_kind = ObligationTargetKind::TraceAst;
        ob.param_argc = 4u;
        for (const auto& ctx : state.P.completed_contexts) {
            if (ctx.consolidated_by_higher_order || has_collision_in_episodes(ctx.episodes)) continue;
            std::array<int64_t, 4> anc{};
            if (!extract_two_distinct_anchors(ctx.episodes, anc)) continue;
            ObligationCase c;
            c.inputs = {anc[0], anc[1], anc[2], anc[3]};
            c.verify_episodes = ctx.episodes;
            c.baseline_discovery_ticks = std::max<uint64_t>(1ULL, ctx.discovery_ticks_spent);
            ob.cases.push_back(std::move(c));
        }
        if (!state.current_context_consolidated && !has_collision_in_episodes(state.P.sensory_episodes)) {
            std::array<int64_t, 4> anc{};
            if (extract_two_distinct_anchors(state.P.sensory_episodes, anc)) {
                ObligationCase c;
                c.inputs = {anc[0], anc[1], anc[2], anc[3]};
                c.verify_episodes = state.P.sensory_episodes;
                c.baseline_discovery_ticks = std::max<uint64_t>(1ULL, state.current_context_discovery_ticks);
                ob.cases.push_back(std::move(c));
            }
        }
        return ob;
    }

    static void finalize_step_clocks(
        SingleCellState& state,
        StepExecutionReceipt& rec,
        uint64_t t0_ticks,
        uint64_t c0_ns,
        uint64_t w0_ns,
        uint64_t obs0_ns) {
        uint64_t dc = read_thread_cpu_ns() - c0_ns;
        uint64_t dw = read_monotonic_wall_ns() - w0_ns;
        rec.alg_ticks_spent = state.W.vm_ticks - t0_ticks;
        rec.cpu_ns_spent = dc;
        rec.wall_ns_spent = dw;
        rec.observer_cpu_ns_spent = state.W.observer_cpu_ns - obs0_ns;
        state.W.cpu_time_ns += dc;
        state.W.wall_clock_ns += dw;
    }

    static bool check_task_prog_on_cases(
        const ProgObj& cand,
        const std::vector<ObligationCase>& cases,
        const std::vector<ProgOrganSlot>& active_slots,
        FuelStack& fuel,
        DualLedgerMeter& meter,
        bool enable_lineage_tracking) {
        if (cases.size() < 2u) return false;
        MetaHandleArena arena;
        for (const auto& c : cases) {
            std::vector<MetaValue> args;
            args.reserve(c.inputs.size());
            for (int64_t iv : c.inputs) args.push_back(MetaValue::make_scalar(iv));
            auto er = eval_prog_obj(
                cand, args, {}, {}, arena, fuel, meter, {}, 0, false,
                &active_slots, enable_lineage_tracking);
            if (er.status != fn_shared::ExecStatus::Ok || er.val.kind != MetaValKind::Scalar) return false;
            if (static_cast<int64_t>(er.val.scalar.lanes[0]) != c.expected_scalar) return false;
        }
        return true;
    }

    static bool check_learner_prog_on_cases(
        const ProgObj& cand,
        const std::vector<ObligationCase>& cases,
        const std::vector<ProgOrganSlot>& active_slots,
        CallGraphPolicy call_policy,
        FuelStack& fuel,
        DualLedgerMeter& meter,
        bool enable_lineage_tracking,
        TaintSet& out_consumed,
        TaintSet& out_called,
        uint64_t& out_replay_ticks) {
        if (cases.size() < 2u) return false;
        out_consumed.clear();
        out_called.clear();
        out_replay_ticks = 0ULL;
        for (const auto& c : cases) {
            MetaHandleArena rep_ar;
            std::vector<MetaValue> args;
            for (int64_t iv : c.inputs) args.push_back(MetaValue::make_scalar(iv));
            uint64_t rt0 = meter.vm_ticks;
            auto mr = eval_prog_obj(
                cand, args, {}, {}, rep_ar, fuel, meter, {}, 0, false,
                &active_slots, enable_lineage_tracking, call_policy);
            out_replay_ticks += (meter.vm_ticks - rt0);
            if (mr.status != fn_shared::ExecStatus::Ok || mr.val.kind != MetaValKind::AstHandle) return false;
            const ProgObj* built = rep_ar.get(mr.val.ast_handle);
            if (!built || built->header.prog_kind != ProgKind::TaskProg) return false;
            ProgObj built_copy = *built;
            std::string verr;
            if (!validate_prog_obj(built_copy, &fuel, &meter, &verr)) return false;

            for (const auto& ep : c.verify_episodes) {
                uint64_t et0 = meter.vm_ticks;
                auto r = eval_prog_obj(
                    *built, {MetaValue::make_scalar(ep.x_cur)}, {}, {}, rep_ar, fuel, meter,
                    {}, 0, false, &active_slots, false, call_policy);
                out_replay_ticks += (meter.vm_ticks - et0);
                if (r.status != fn_shared::ExecStatus::Ok || r.val.kind != MetaValKind::Scalar) return false;
                if (static_cast<int64_t>(r.val.scalar.lanes[0]) != ep.y_obs) return false;
            }
            if (enable_lineage_tracking) {
                out_consumed = taint_union(out_consumed, mr.consumed_organ_ids);
                out_called = taint_union(out_called, mr.called_organ_ids);
            }
        }
        return true;
    }

    // DAG-sharing binary combiner for TaskProg synthesis (shares Var and Lit leaves cleanly)
    static ProgObj combine_task_dag(const ProgObj& lhs, const ProgObj& rhs, fn_shared::AluOp op, uint8_t argc) {
        ProgObj out;
        out.header.prog_kind = ProgKind::TaskProg;
        out.header.param_argc = argc;
        std::map<std::pair<uint8_t, int64_t>, int32_t> leaf_map;

        auto import_prog = [&](const ProgObj& src) -> int32_t {
            std::vector<int32_t> remap(src.nodes.size(), -1);
            for (size_t i = 0; i < src.nodes.size(); ++i) {
                MetaNode nd = src.nodes[i];
                if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Var)) {
                    auto key = std::make_pair(uint8_t{1}, static_cast<int64_t>(nd.subop));
                    auto it = leaf_map.find(key);
                    if (it != leaf_map.end()) { remap[i] = it->second; continue; }
                    int32_t nid = out.add_node(nd);
                    leaf_map[key] = nid;
                    remap[i] = nid;
                } else if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Lit)) {
                    auto key = std::make_pair(uint8_t{0}, nd.imm_i64);
                    auto it = leaf_map.find(key);
                    if (it != leaf_map.end()) { remap[i] = it->second; continue; }
                    int32_t nid = out.add_node(nd);
                    leaf_map[key] = nid;
                    remap[i] = nid;
                } else {
                    for (int c = 0; c < 4; ++c) {
                        if (nd.ch[static_cast<size_t>(c)] >= 0) {
                            nd.ch[static_cast<size_t>(c)] = remap[static_cast<size_t>(nd.ch[static_cast<size_t>(c)])];
                        }
                    }
                    remap[i] = out.add_node(nd);
                }
            }
            return remap[static_cast<size_t>(src.header.root_idx)];
        };

        int32_t lr = import_prog(lhs);
        int32_t rr = import_prog(rhs);
        MetaNode top;
        top.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        top.subop = static_cast<uint8_t>(op);
        top.ch = {lr, rr, -1, -1};
        out.header.root_idx = out.add_node(top);
        return out;
    }

    static ProgObj make_task_lit(int64_t val, uint8_t argc) {
        ProgObj p;
        p.header.prog_kind = ProgKind::TaskProg;
        p.header.param_argc = argc;
        MetaNode ln;
        ln.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
        ln.imm_i64 = val;
        p.header.root_idx = p.add_node(ln);
        return p;
    }

    static bool depends_on_task_input(const ProgObj& p) noexcept {
        for (const auto& nd : p.nodes) {
            if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Var) ||
                nd.op == static_cast<uint8_t>(fn_shared::AstOp::CallOrgan)) {
                return true;
            }
        }
        return false;
    }

    static void record_variation_timeout(
        SingleCellState& state,
        const std::vector<PersistentStructureEntry>& saved_G,
        uint32_t saved_active_id,
        uint64_t var_t0,
        int64_t x_cur,
        int64_t y_obs) {
        state.G = saved_G;
        state.active_value_organ_id = saved_active_id;
        uint64_t spent = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
        state.H.push_back(CellHistoryEvent{
            state.H.size(), "VariationTimeoutRollback", "ResourceTimeoutOrFuelExhausted", "TrapFuel",
            x_cur, false, 0, y_obs, 0u, 0u, false, false, spent, 0u, ""});
    }

    // ========================================================================
    // ONE UNIFIED VARIATION OPERATOR U(C_t, O_t) -> Delta C_t
    // Operates over BOTH WorldScalar obligations (TaskProg) AND TraceAst
    // obligations (LearnerProg) with zero problem-specific templates.
    // ========================================================================
    static bool run_unified_variation(
        SingleCellState& state,
        const EpistemicObligationSpec& ob,
        const SingleCellConfig& cfg,
        const ObservationShellConfig& obs_cfg,
        FuelStack& fuel,
        std::vector<PreRankAstRecord>& stream_out,
        TaintSet& called_ids_out,
        StepExecutionReceipt& rec) {
        if (ob.cases.size() < 2u) return false;

        const auto saved_G = state.G;
        const uint32_t saved_active_id = state.active_value_organ_id;
        uint64_t var_t0 = state.W.vm_ticks;
        int64_t ref_x = state.P.sensory_episodes.empty() ? 0 : state.P.sensory_episodes.back().x_cur;
        int64_t ref_y = state.P.sensory_episodes.empty() ? 0 : state.P.sensory_episodes.back().y_obs;

        auto active_slots = collect_active_organ_slots(state.G);
        uint32_t emit_seq = 0;

        static constexpr std::array<fn_shared::AluOp, 5> kAll5Ops{
            fn_shared::AluOp::Add,
            fn_shared::AluOp::Sub,
            fn_shared::AluOp::Mul,
            fn_shared::AluOp::Div,
            fn_shared::AluOp::Mod,
        };

        auto log_pre_rank = [&](const ProgObj& cand,
                                const std::string& src_tag,
                                uint32_t emitter_id,
                                const TaintSet& consumed_ids,
                                const TaintSet& called_ids) -> std::string {
            ++state.W.candidates_evaluated;
            std::string csha = canonical_prog_sha256(cand);
            if (obs_cfg.enable_pre_rank_stream_log) {
                uint64_t tc0 = read_thread_cpu_ns();
                stream_out.push_back(PreRankAstRecord{
                    emit_seq, src_tag, emitter_id, csha, cand,
                    obs_cfg.enable_lineage_tracking ? consumed_ids : TaintSet{},
                    obs_cfg.enable_lineage_tracking ? called_ids : TaintSet{}});
                state.W.observer_cpu_ns += (read_thread_cpu_ns() - tc0);
            }
            ++emit_seq;
            return csha;
        };

        // -------------------------------------------------------------------
        // Mode 1: WorldScalar Target (TaskProg)
        // -------------------------------------------------------------------
        if (ob.target_kind == ObligationTargetKind::WorldScalar) {
            if (cfg.sham_burn_ticks > 0u) {
                (void)fuel.spend(std::min<uint64_t>(cfg.sham_burn_ticks, fuel.min_remaining()), &state.W);
            }

            auto try_commit_world = [&](const ProgObj& cand,
                                        const std::string& src_tag,
                                        uint32_t emitter_id,
                                        const TaintSet& consumed_ids,
                                        const TaintSet& called_ids,
                                        bool from_higher_order) -> bool {
                std::string csha = log_pre_rank(cand, src_tag, emitter_id, consumed_ids, called_ids);
                if (!check_task_prog_on_cases(cand, ob.cases, active_slots, fuel, state.W, obs_cfg.enable_lineage_tracking)) {
                    return false;
                }
                for (auto& old_g : state.G) {
                    if (old_g.organ_id == state.active_value_organ_id) old_g.active = false;
                }
                uint64_t disc_ticks = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
                uint32_t new_id = state.next_organ_id++;
                PersistentStructureEntry entry;
                entry.organ_id = new_id;
                entry.prog = cand;
                entry.ast_sha256 = csha;
                entry.kraft_bits = compute_prog_kraft_bits(cand);
                entry.birth_step = rec.step_index;
                entry.birth_variation_ticks = disc_ticks;
                entry.birth_replay_ticks = 0ULL;
                entry.active = true;
                entry.empirical_only = true;
                entry.pos_pole = ob.cases.size();
                if (obs_cfg.enable_lineage_tracking) {
                    entry.recorded_consumed_parent_ids = consumed_ids;
                    entry.recorded_called_parent_ids = called_ids;
                }
                state.G.push_back(entry);
                state.active_value_organ_id = new_id;
                state.active_neg_pole = 0u;
                state.U.clear();
                state.current_context_discovery_ticks = disc_ticks;
                state.current_context_consolidated = from_higher_order;
                rec.committed_value_organ_id = new_id;

                state.H.push_back(CellHistoryEvent{
                    state.H.size(), "StructureCommitted", "VerifiedMatch", "Ok",
                    ref_x, true, ref_y, ref_y, 1u, 0u, false, false, disc_ticks, new_id, csha});
                return true;
            };

            // U.0: Invoke active higher-order Ast-producing organs in G_t
            std::array<int64_t, 4> anc{};
            bool has_anc = (ob.param_argc == 1u) && extract_two_distinct_anchors(state.P.sensory_episodes, anc);
            uint64_t ho_cap = (fuel.min_remaining() * cfg.higher_order_quota_num) /
                              std::max<uint64_t>(1ULL, cfg.higher_order_quota_den);
            if (has_anc && ho_cap > 8ULL) {
                for (const auto& g : state.G) {
                    if (!g.active || g.prog.header.prog_kind != ProgKind::LearnerProg || g.prog.header.param_argc != 4u) continue;
                    if (!fuel.push_frame(ho_cap)) break;

                    MetaHandleArena ho_arena;
                    ProgObj wrapper;
                    wrapper.header.prog_kind = ProgKind::LearnerProg;
                    wrapper.header.param_argc = 4u;
                    int32_t v0 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
                    int32_t v1 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 1});
                    int32_t v2 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 2});
                    int32_t v3 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 3});
                    MetaNode cn;
                    cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                    cn.imm_i64 = static_cast<int64_t>(g.organ_id);
                    cn.ch = {v0, v1, v2, v3};
                    wrapper.header.root_idx = wrapper.add_node(cn);

                    auto mr = eval_prog_obj(
                        wrapper,
                        {MetaValue::make_scalar(anc[0]), MetaValue::make_scalar(anc[1]),
                         MetaValue::make_scalar(anc[2]), MetaValue::make_scalar(anc[3])},
                        {}, {}, ho_arena, fuel, state.W, {}, 0, false,
                        &active_slots, obs_cfg.enable_lineage_tracking, cfg.call_policy);
                    fuel.pop_frame();
                    fuel.exhausted = (fuel.physical_timeout || fuel.min_remaining() == 0ULL);

                    if (obs_cfg.enable_lineage_tracking) {
                        called_ids_out = taint_union(called_ids_out, mr.called_organ_ids);
                    }
                    if (mr.status == fn_shared::ExecStatus::Ok && mr.val.kind == MetaValKind::AstHandle) {
                        if (cfg.drop_higher_order_output) continue;
                        const ProgObj* built = ho_arena.get(mr.val.ast_handle);
                        if (built && built->header.prog_kind == ProgKind::TaskProg) {
                            ProgObj cand_copy = *built;
                            std::string verr;
                            if (validate_prog_obj(cand_copy, &fuel, &state.W, &verr)) {
                                if (try_commit_world(cand_copy, "G_higher_order", g.organ_id,
                                                     mr.consumed_organ_ids, mr.called_organ_ids, true)) {
                                    return true;
                                }
                            }
                        }
                    }
                }
            }

            // U.1: Shared Uniform 5-Op Scalar DAG Pool on anchor coordinates (m = 1)
            std::array<int64_t, 4> seed_anc{
                ob.cases[0].inputs[0], ob.cases[0].expected_scalar,
                ob.cases[1].inputs[0], ob.cases[1].expected_scalar};
            if (has_anc) seed_anc = anc;
            UniformScalarDagPool cpool = build_uniform_scalar_dag_pool({seed_anc}, 2u, state.Q, fuel, state.W);
            if (fuel.exhausted) {
                record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                return false;
            }

            struct WorldExprItem {
                ProgObj prog{};
                std::vector<int64_t> eval_vec{};
                bool dep_input{false};
            };
            std::vector<WorldExprItem> expr_pool;
            std::map<std::vector<int64_t>, size_t> obs_rep;
            std::vector<int64_t> target_vec;
            target_vec.reserve(ob.cases.size());
            for (const auto& c : ob.cases) target_vec.push_back(c.expected_scalar);

            auto register_world_expr = [&](const ProgObj& e) -> bool {
                if (!fuel.spend(1, &state.W)) return true;
                std::vector<int64_t> vec(ob.cases.size(), 0);
                MetaHandleArena ar;
                for (size_t k = 0; k < ob.cases.size(); ++k) {
                    std::vector<MetaValue> args;
                    for (int64_t iv : ob.cases[k].inputs) args.push_back(MetaValue::make_scalar(iv));
                    FuelStack sub_f(std::min<uint64_t>(64ULL, fuel.min_remaining()));
                    auto r = eval_prog_obj(e, args, {}, {}, ar, sub_f, state.W, {}, 0, false, &active_slots, false);
                    if (!fuel.spend(std::min<uint64_t>(r.ticks_spent, fuel.min_remaining()), nullptr)) {
                        fuel.exhausted = true;
                        return true;
                    }
                    if (r.status != fn_shared::ExecStatus::Ok || r.val.kind != MetaValKind::Scalar) return false;
                    vec[k] = static_cast<int64_t>(r.val.scalar.lanes[0]);
                }
                std::string sha = canonical_prog_sha256(e);
                if (obs_rep.count(vec)) {
                    std::ostringstream ks;
                    ks << "W:";
                    for (size_t k = 0; k < std::min<size_t>(vec.size(), 4u); ++k) ks << vec[k] << ",";
                    state.Q.dormant_fiber_ast_shas[ks.str()].push_back(sha);
                    return false;
                }
                bool dep = depends_on_task_input(e);
                obs_rep[vec] = expr_pool.size();
                expr_pool.push_back(WorldExprItem{e, vec, dep});
                if (try_commit_world(e, "U_primitive", 0u, {}, {}, false)) return true;

                // Domain-lawful exact residual check (Constraint 5 / R3-P0-03)
                if (dep) {
                    for (fn_shared::AluOp rop : {fn_shared::AluOp::Add, fn_shared::AluOp::Sub, fn_shared::AluOp::Mul}) {
                        for (bool lhs_known : {false, true}) {
                            if ((rop == fn_shared::AluOp::Add || rop == fn_shared::AluOp::Mul) && lhs_known) continue;
                            int64_t c_res = 0;
                            if (!try_solve_exact_domain_residual(rop, lhs_known, vec, target_vec, c_res)) continue;
                            ProgObj lit_p = make_task_lit(c_res, ob.param_argc);
                            ProgObj cand_r = lhs_known
                                ? combine_task_dag(e, lit_p, rop, ob.param_argc)
                                : combine_task_dag(lit_p, e, rop, ob.param_argc);
                            if (cand_r.nodes.size() <= cfg.max_world_dag_nodes) {
                                if (try_commit_world(cand_r, "U_primitive", 0u, {}, {}, false)) return true;
                                if (fuel.exhausted) return true;
                            }
                        }
                    }
                }
                return false;
            };

            // Atoms: Var(0..argc-1), active 1-arg TaskProg CallOrgans, and uniform scalar pool constants
            for (uint8_t v = 0; v < ob.param_argc; ++v) {
                ProgObj pv;
                pv.header.prog_kind = ProgKind::TaskProg;
                pv.header.param_argc = ob.param_argc;
                pv.header.root_idx = pv.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), v});
                if (register_world_expr(pv)) {
                    if (fuel.exhausted) {
                        record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                        return false;
                    }
                    return true;
                }
            }

            for (const auto& sl : active_slots) {
                if (sl.ast.header.prog_kind == ProgKind::TaskProg && sl.ast.header.param_argc == 1u) {
                    ProgObj pc;
                    pc.header.prog_kind = ProgKind::TaskProg;
                    pc.header.param_argc = ob.param_argc;
                    int32_t iv = pc.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
                    MetaNode cn;
                    cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                    cn.imm_i64 = static_cast<int64_t>(sl.organ_id);
                    cn.ch = {iv, -1, -1, -1};
                    pc.header.root_idx = pc.add_node(cn);
                    if (register_world_expr(pc)) {
                        if (fuel.exhausted) {
                            record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                            return false;
                        }
                        return true;
                    }
                }
            }

            std::vector<std::pair<std::tuple<uint32_t, uint64_t, int64_t>, int64_t>> ordered_consts;
            for (const auto& kv : cpool.vec_to_rep_idx) {
                int64_t cval = kv.first[0];
                uint32_t dn = cpool.nodes[static_cast<size_t>(kv.second)].dag_nodes;
                uint64_t mag = (cval < 0) ? static_cast<uint64_t>(-(cval + 1)) + 1ULL : static_cast<uint64_t>(cval);
                uint32_t rank_key = dn + (mag > 64ULL ? 4u : 0u);
                ordered_consts.push_back({{rank_key, mag, cval}, cval});
            }
            std::sort(ordered_consts.begin(), ordered_consts.end());
            if (ordered_consts.size() > 28u) ordered_consts.resize(28u);

            for (const auto& item : ordered_consts) {
                ProgObj pl = make_task_lit(item.second, ob.param_argc);
                if (register_world_expr(pl)) {
                    if (fuel.exhausted) {
                        record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                        return false;
                    }
                    return true;
                }
            }

            // Bottom-up DAG-sharing composition up to max_world_dag_nodes
            for (uint32_t target_sz = 2u; target_sz <= cfg.max_world_dag_nodes; ++target_sz) {
                size_t snap_n = expr_pool.size();
                for (fn_shared::AluOp op : kAll5Ops) {
                    bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
                    for (size_t i = 0; i < snap_n; ++i) {
                        size_t j0 = is_comm ? i : 0u;
                        for (size_t j = j0; j < snap_n; ++j) {
                            if (!expr_pool[i].dep_input && !expr_pool[j].dep_input) continue;
                            ProgObj comb = combine_task_dag(expr_pool[i].prog, expr_pool[j].prog, op, ob.param_argc);
                            if (comb.nodes.size() != target_sz) continue;
                            if (register_world_expr(comb)) {
                                if (fuel.exhausted) {
                                    record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                                    return false;
                                }
                                return true;
                            }
                            if (fuel.exhausted) {
                                record_variation_timeout(state, saved_G, saved_active_id, var_t0, ref_x, ref_y);
                                return false;
                            }
                        }
                    }
                }
            }

            // Unresolved within current representation & frozen bounds: keep U_t open with scoped reason!
            state.G = saved_G;
            state.active_value_organ_id = saved_active_id;
            const ObligationKind unresolved_kind = has_collision_in_episodes(state.P.sensory_episodes)
                ? ObligationKind::UnknownUnderCurrentRepresentationAndBudget
                : ObligationKind::UnresolvedWithinFrozenSyntaxNodeAndFuelBounds;
            if (state.U.empty()) {
                state.U.push_back(UnsatisfiedObligation{
                    state.next_obligation_id++, rec.step_index, unresolved_kind, ref_x, false, 0, ref_y});
            } else {
                state.U.back().kind = unresolved_kind;
            }
            uint64_t spent = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "UnknownUnderCurrentRepresentationAndBudget", "InsufficientObservation", "InsufficientProbes",
                ref_x, false, 0, ref_y, 0u, 0u, false, false, spent, 0u, ""});
            return false;
        }

        // -------------------------------------------------------------------
        // Mode 2: TraceAst Target (LearnerProg) Under the EXACT SAME U Pipeline
        //   - Same build_uniform_scalar_dag_pool (S_pool)
        //   - Independent Rule A-Call (CallOrgan over G_t)
        //   - Independent Rule A-Alu2 + Domain-Lawful Residual
        //   - Independent Rule A-Splice (MetaOp::AstSplice over A_pool x A_inner)
        // -------------------------------------------------------------------
        if (cfg.higher_order_sham_ticks > 0u) {
            (void)fuel.spend(std::min<uint64_t>(cfg.higher_order_sham_ticks, fuel.min_remaining()), &state.W);
        }

        std::vector<std::array<int64_t, 4>> anchor_tuples;
        uint64_t raw_baseline_sum = 0ULL;
        for (const auto& c : ob.cases) {
            if (c.inputs.size() < 4u) return false;
            anchor_tuples.push_back({c.inputs[0], c.inputs[1], c.inputs[2], c.inputs[3]});
            raw_baseline_sum += c.baseline_discovery_ticks;
        }

        UniformScalarDagPool spool = build_uniform_scalar_dag_pool(anchor_tuples, 4u, state.Q, fuel, state.W);
        if (fuel.exhausted) return false;

        auto try_commit_learner = [&](ProgObj cand,
                                      const std::string& src_tag,
                                      uint32_t emitter_id) -> bool {
            if (cand.nodes.size() > kNMetaMax) return false;
            std::string verr;
            if (!validate_prog_obj(cand, &fuel, &state.W, &verr)) return false;

            TaintSet cand_consumed{};
            TaintSet cand_called{};
            uint64_t rep_ticks = 0ULL;

            // Pre-evaluate first case to capture real VM call/consume taint for PreRankConstructedAstStream
            {
                MetaHandleArena p_ar;
                std::vector<MetaValue> a0;
                for (int64_t iv : ob.cases[0].inputs) a0.push_back(MetaValue::make_scalar(iv));
                auto pr = eval_prog_obj(
                    cand, a0, {}, {}, p_ar, fuel, state.W, {}, 0, false,
                    &active_slots, obs_cfg.enable_lineage_tracking, cfg.call_policy);
                if (obs_cfg.enable_lineage_tracking) {
                    cand_called = pr.called_organ_ids;
                    cand_consumed = pr.consumed_organ_ids;
                    called_ids_out = taint_union(called_ids_out, pr.called_organ_ids);
                }
                if (pr.status != fn_shared::ExecStatus::Ok || pr.val.kind != MetaValKind::AstHandle) {
                    (void)log_pre_rank(cand, src_tag, emitter_id, cand_consumed, cand_called);
                    return false;
                }
            }

            std::string msha = log_pre_rank(cand, src_tag, emitter_id, cand_consumed, cand_called);
            for (const auto& g : state.G) {
                if (g.ast_sha256 == msha) return false;
            }

            if (!check_learner_prog_on_cases(
                    cand, ob.cases, active_slots, cfg.call_policy, fuel, state.W,
                    obs_cfg.enable_lineage_tracking, cand_consumed, cand_called, rep_ticks)) {
                return false;
            }
            if (obs_cfg.enable_lineage_tracking) {
                called_ids_out = taint_union(called_ids_out, cand_called);
            }

            uint64_t kbits = compute_prog_kraft_bits(cand);
            if (rep_ticks + (kbits / 32ULL) >= raw_baseline_sum) return false;

            uint32_t new_mid = state.next_organ_id++;
            std::vector<ProgOrganSlot> check_slots = active_slots;
            check_slots.push_back(ProgOrganSlot{new_mid, cand});
            if (!verify_organ_call_graph(check_slots, cfg.call_policy, &verr)) {
                --state.next_organ_id;
                return false;
            }

            uint64_t var_spent = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
            PersistentStructureEntry me;
            me.organ_id = new_mid;
            me.prog = cand;
            me.ast_sha256 = msha;
            me.kraft_bits = kbits;
            me.birth_step = rec.step_index;
            me.birth_variation_ticks = var_spent;
            me.birth_replay_ticks = rep_ticks;
            me.active = true;
            me.empirical_only = true;
            me.pos_pole = ob.cases.size();
            if (obs_cfg.enable_lineage_tracking) {
                me.recorded_consumed_parent_ids = cand_consumed;
                me.recorded_called_parent_ids = cand_called;
            }
            state.G.push_back(me);
            rec.committed_method_organ_id = new_mid;
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "TraceMethodCommitted", "VerifiedMatch", "Ok",
                ref_x, true, ref_y, ref_y, 1u, 0u, false, false,
                std::max<uint64_t>(1ULL, rep_ticks), new_mid, msha});
            return true;
        };

        // Interleave scalar DAG expressions fairly across (alu_ops, op) in natural BFS expansion order
        std::vector<int32_t> ordered_s_idxs;
        std::map<std::pair<uint32_t, uint8_t>, std::vector<int32_t>> s_by_alu_op;
        for (size_t si = 0; si < spool.nodes.size(); ++si) {
            if (spool.nodes[si].is_fiber_alt) continue;
            if (spool.nodes[si].is_var) {
                ordered_s_idxs.push_back(static_cast<int32_t>(si));
                continue;
            }
            if (spool.nodes[si].alu_ops > 3u) continue;
            s_by_alu_op[{spool.nodes[si].alu_ops, static_cast<uint8_t>(spool.nodes[si].op)}].push_back(
                static_cast<int32_t>(si));
        }
        for (size_t rank = 0; rank < 256u; ++rank) {
            for (auto& [k, bucket] : s_by_alu_op) {
                (void)k;
                if (rank < bucket.size()) ordered_s_idxs.push_back(bucket[rank]);
            }
        }

        // -------------------------------------------------------------------
        // Independent Rule A-Call: CallOrgan(g, s0, s1, s2, s3) over active G_t
        // (Tests identity, single-slot Tier-1, and ALL 6 slot pairs x ALL 5 ops)
        // -------------------------------------------------------------------
        struct CallArgSlotExpr {
            bool is_self_alu{false};
            uint8_t base_var{0};
            fn_shared::AluOp self_op{fn_shared::AluOp::Add};
            int32_t spool_idx{-1};
        };
        struct AstCallCandSpec {
            uint32_t organ_id{0};
            std::array<CallArgSlotExpr, 4> args{};
            ProgObj prog{};
        };
        std::vector<AstCallCandSpec> a_call_pool;

        auto emit_call_slot = [](LearnerDagAssembler& asm_b, const CallArgSlotExpr& ce) -> int32_t {
            if (ce.spool_idx >= 0) return asm_b.emit_scalar_spec(ce.spool_idx);
            int32_t v = asm_b.emit_var(ce.base_var);
            if (!ce.is_self_alu) return v;
            MetaNode an;
            an.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
            an.subop = static_cast<uint8_t>(ce.self_op);
            an.ch = {v, v, -1, -1};
            return asm_b.prog.add_node(an);
        };

        for (const auto& g : state.G) {
            if (!g.active || g.prog.header.prog_kind != ProgKind::LearnerProg || g.prog.header.param_argc != 4u) continue;
            std::vector<std::array<CallArgSlotExpr, 4>> call_arg_tuples;
            auto make_id_tup = []() -> std::array<CallArgSlotExpr, 4> {
                return {CallArgSlotExpr{false, 0, fn_shared::AluOp::Add, -1},
                        CallArgSlotExpr{false, 1, fn_shared::AluOp::Add, -1},
                        CallArgSlotExpr{false, 2, fn_shared::AluOp::Add, -1},
                        CallArgSlotExpr{false, 3, fn_shared::AluOp::Add, -1}};
            };
            call_arg_tuples.push_back(make_id_tup());

            // All 6 pairs of slots (p, q) and all 5 Alu2 ops (zero preference for slots (0,2) or Mul!)
            for (uint8_t p = 0; p < 4u; ++p) {
                for (uint8_t q = static_cast<uint8_t>(p + 1u); q < 4u; ++q) {
                    for (fn_shared::AluOp op : kAll5Ops) {
                        auto tup = make_id_tup();
                        tup[p] = CallArgSlotExpr{true, p, op, -1};
                        tup[q] = CallArgSlotExpr{true, q, op, -1};
                        call_arg_tuples.push_back(tup);
                    }
                }
            }

            // Single-slot Tier-1 substitutions across all 4 slots
            for (size_t si = 4u; si < std::min<size_t>(spool.nodes.size(), 24u); ++si) {
                if (spool.nodes[si].tier != 1u) continue;
                for (uint8_t p = 0; p < 4u; ++p) {
                    auto tup = make_id_tup();
                    tup[p] = CallArgSlotExpr{false, p, fn_shared::AluOp::Add, static_cast<int32_t>(si)};
                    call_arg_tuples.push_back(tup);
                }
            }

            for (const auto& tup : call_arg_tuples) {
                if (fuel.exhausted || fuel.min_remaining() < 64ULL) return false;
                LearnerDagAssembler asm_c(spool);
                int32_t a0 = emit_call_slot(asm_c, tup[0]);
                int32_t a1 = emit_call_slot(asm_c, tup[1]);
                int32_t a2 = emit_call_slot(asm_c, tup[2]);
                int32_t a3 = emit_call_slot(asm_c, tup[3]);
                MetaNode cn;
                cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                cn.imm_i64 = static_cast<int64_t>(g.organ_id);
                cn.ch = {a0, a1, a2, a3};
                asm_c.prog.header.root_idx = asm_c.prog.add_node(cn);
                if (asm_c.prog.nodes.size() > kNMetaMax) continue;

                if (cfg.drop_higher_order_output) {
                    MetaHandleArena d_ar;
                    std::vector<MetaValue> d_in;
                    for (int64_t iv : ob.cases[0].inputs) d_in.push_back(MetaValue::make_scalar(iv));
                    auto dr = eval_prog_obj(
                        asm_c.prog, d_in, {}, {}, d_ar, fuel, state.W, {}, 0, false,
                        &active_slots, obs_cfg.enable_lineage_tracking, cfg.call_policy);
                    if (obs_cfg.enable_lineage_tracking) {
                        called_ids_out = taint_union(called_ids_out, dr.called_organ_ids);
                    }
                    continue;
                }

                a_call_pool.push_back(AstCallCandSpec{g.organ_id, tup, asm_c.prog});
            }
        }

        // Collect ALL higher-order candidates across independent rules (A-Call, A-Alu2, A-Splice)
        // and evaluate strictly in ascending AST size order (`cand.nodes.size()`), ensuring zero
        // rule-ordering bias between primitive construction and organ composition!
        struct PendingMetaCand {
            uint32_t node_count{0};
            uint32_t gen_seq{0};
            std::string src_tag{};
            uint32_t emitter_id{0};
            ProgObj prog{};
        };
        std::vector<PendingMetaCand> pending_meta_cands;
        uint32_t meta_gen_seq = 0;
        auto enqueue_meta_cand = [&](ProgObj p, const std::string& tag, uint32_t em_id) {
            if (p.nodes.size() <= kNMetaMax) {
                pending_meta_cands.push_back(PendingMetaCand{
                    static_cast<uint32_t>(p.nodes.size()), meta_gen_seq++, tag, em_id, std::move(p)});
            }
        };

        for (const auto& ac : a_call_pool) {
            enqueue_meta_cand(ac.prog, "U_call_organ", ac.organ_id);
        }

        // -------------------------------------------------------------------
        // Independent Rule A-Alu2 + Domain-Lawful Residual over S_pool
        // -------------------------------------------------------------------
        struct UnaryTaskSchema {
            bool is_ident_var0{false};
            fn_shared::AluOp self_op{fn_shared::AluOp::Add};
        };
        std::vector<UnaryTaskSchema> unary_schemas;
        unary_schemas.push_back(UnaryTaskSchema{true, fn_shared::AluOp::Add});
        for (fn_shared::AluOp op : kAll5Ops) {
            unary_schemas.push_back(UnaryTaskSchema{false, op});
        }

        for (const auto& us : unary_schemas) {
            LearnerDagAssembler asm_u(spool);
            int32_t h = asm_u.emit_ast_header(1u);
            h = asm_u.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Var), 0u, -1, -1, -1);
            if (!us.is_ident_var0) {
                h = asm_u.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                        static_cast<uint8_t>(us.self_op), 0, 0, -1);
            }
            asm_u.prog.header.root_idx = h;
            enqueue_meta_cand(std::move(asm_u.prog), "U_ast_construct", 0u);
        }

        const size_t s_limit = ordered_s_idxs.size();
        for (const auto& us : unary_schemas) {
            for (size_t ord = 0; ord < s_limit; ++ord) {
                if (fuel.exhausted) return false;
                int32_t s_idx = ordered_s_idxs[ord];
                for (fn_shared::AluOp bop : kAll5Ops) {
                    if (!fuel.spend(1, &state.W)) return false;
                    // Check whether 1-constant `bop(u(x), s)` matches at least the first anchor episode
                    bool matches_first_ep = true;
                    {
                        const auto& ep0 = ob.cases[0].verify_episodes[0];
                        int64_t sv0 = spool.nodes[static_cast<size_t>(s_idx)].values[0];
                        fn_shared::RuntimeVal u0 = fn_shared::RuntimeVal::make_i128(ep0.x_cur);
                        if (!us.is_ident_var0) {
                            fn_shared::RuntimeVal tmp{};
                            if (fn_shared::vm_detail::eval_alu2(us.self_op, fn_shared::CarrierTag::Int128, 0u, u0, u0, tmp) !=
                                fn_shared::ExecStatus::Ok) {
                                matches_first_ep = false;
                            } else {
                                u0 = tmp;
                            }
                        }
                        if (matches_first_ep) {
                            fn_shared::RuntimeVal b0{};
                            if (fn_shared::vm_detail::eval_alu2(
                                    bop, fn_shared::CarrierTag::Int128, 0u, u0, fn_shared::RuntimeVal::make_i128(sv0), b0) !=
                                    fn_shared::ExecStatus::Ok ||
                                static_cast<int64_t>(b0.lanes[0]) != ep0.y_obs) {
                                matches_first_ep = false;
                            }
                        }
                    }
                    if (matches_first_ep) {
                        LearnerDagAssembler asm_b(spool);
                        int32_t h = asm_b.emit_ast_header(1u);
                        h = asm_b.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Var), 0u, -1, -1, -1);
                        int32_t u_node_idx = 0;
                        if (!us.is_ident_var0) {
                            h = asm_b.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                    static_cast<uint8_t>(us.self_op), 0, 0, -1);
                            u_node_idx = 1;
                        }
                        int32_t ds = asm_b.emit_scalar_spec(s_idx);
                        h = asm_b.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Lit), 0u, -1, -1, ds);
                        int32_t lit_node_idx = u_node_idx + 1;
                        h = asm_b.emit_ast_push(h, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                static_cast<uint8_t>(bop), u_node_idx, lit_node_idx, -1);
                        asm_b.prog.header.root_idx = h;
                        enqueue_meta_cand(std::move(asm_b.prog), "U_ast_construct", 0u);
                    }

                    // Domain-Lawful Exact Residual across all m contexts (Constraint 5 / R3-P0-03)
                    for (fn_shared::AluOp rop : {fn_shared::AluOp::Add, fn_shared::AluOp::Sub, fn_shared::AluOp::Mul}) {
                        std::vector<int64_t> req_r(ob.cases.size(), 0);
                        bool all_ctx_valid = true;
                        for (size_t ck = 0; ck < ob.cases.size(); ++ck) {
                            int64_t sv = spool.nodes[static_cast<size_t>(s_idx)].values[ck];
                            std::vector<int64_t> known_ep;
                            std::vector<int64_t> targ_ep;
                            for (const auto& ep : ob.cases[ck].verify_episodes) {
                                fn_shared::RuntimeVal u_rv = fn_shared::RuntimeVal::make_i128(ep.x_cur);
                                if (!us.is_ident_var0) {
                                    fn_shared::RuntimeVal tmp{};
                                    if (fn_shared::vm_detail::eval_alu2(
                                            us.self_op, fn_shared::CarrierTag::Int128, 0u, u_rv, u_rv, tmp) !=
                                        fn_shared::ExecStatus::Ok) {
                                        all_ctx_valid = false;
                                        break;
                                    }
                                    u_rv = tmp;
                                }
                                fn_shared::RuntimeVal sub_rv{};
                                if (fn_shared::vm_detail::eval_alu2(
                                        bop, fn_shared::CarrierTag::Int128, 0u,
                                        u_rv, fn_shared::RuntimeVal::make_i128(sv), sub_rv) !=
                                    fn_shared::ExecStatus::Ok) {
                                    all_ctx_valid = false;
                                    break;
                                }
                                __int128 sv128 = sub_rv.lanes[0];
                                if (sv128 < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
                                    sv128 > static_cast<__int128>(std::numeric_limits<int64_t>::max())) {
                                    all_ctx_valid = false;
                                    break;
                                }
                                known_ep.push_back(static_cast<int64_t>(sv128));
                                targ_ep.push_back(ep.y_obs);
                            }
                            if (!all_ctx_valid) break;
                            int64_t r_ck = 0;
                            if (!try_solve_exact_domain_residual(rop, false, known_ep, targ_ep, r_ck)) {
                                all_ctx_valid = false;
                                break;
                            }
                            req_r[ck] = r_ck;
                        }
                        if (!all_ctx_valid) continue;
                        auto it_f = spool.vec_to_fiber_idxs.find(req_r);
                        if (it_f == spool.vec_to_fiber_idxs.end()) continue;
                        for (int32_t r_sidx : it_f->second) {
                            LearnerDagAssembler asm_r(spool);
                            int32_t hr = asm_r.emit_ast_header(1u);
                            int32_t d_res = asm_r.emit_scalar_spec(r_sidx);
                            hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Lit), 0u, -1, -1, d_res);
                            hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Var), 0u, -1, -1, -1);
                            int32_t u_idx = 1;
                            if (!us.is_ident_var0) {
                                hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                         static_cast<uint8_t>(us.self_op), 1, 1, -1);
                                u_idx = 2;
                            }
                            int32_t d_s = asm_r.emit_scalar_spec(s_idx);
                            hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Lit), 0u, -1, -1, d_s);
                            int32_t m_idx = u_idx + 1;
                            hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                     static_cast<uint8_t>(bop), u_idx, m_idx, -1);
                            int32_t prod_idx = m_idx + 1;
                            hr = asm_r.emit_ast_push(hr, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                     static_cast<uint8_t>(rop), 0, prod_idx, -1);
                            asm_r.prog.header.root_idx = hr;
                            enqueue_meta_cand(std::move(asm_r.prog), "U_ast_construct", 0u);
                        }
                    }
                }
            }
        }

        // -------------------------------------------------------------------
        // Independent Rule A-Splice: MetaOp::AstSplice(A_outer, idx, A_inner)
        // -------------------------------------------------------------------
        for (const auto& outer_spec : a_call_pool) {
            for (const auto& inner_us : unary_schemas) {
                if (inner_us.is_ident_var0) continue;
                for (int32_t splice_idx : {0, 1, 2}) {
                    LearnerDagAssembler asm_sp(spool);
                    int32_t a0 = emit_call_slot(asm_sp, outer_spec.args[0]);
                    int32_t a1 = emit_call_slot(asm_sp, outer_spec.args[1]);
                    int32_t a2 = emit_call_slot(asm_sp, outer_spec.args[2]);
                    int32_t a3 = emit_call_slot(asm_sp, outer_spec.args[3]);
                    MetaNode cn;
                    cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                    cn.imm_i64 = static_cast<int64_t>(outer_spec.organ_id);
                    cn.ch = {a0, a1, a2, a3};
                    int32_t h_outer = asm_sp.prog.add_node(cn);

                    int32_t h_in = asm_sp.emit_ast_header(1u);
                    h_in = asm_sp.emit_ast_push(h_in, static_cast<uint8_t>(fn_shared::AstOp::Var), 0u, -1, -1, -1);
                    h_in = asm_sp.emit_ast_push(h_in, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                                static_cast<uint8_t>(inner_us.self_op), 0, 0, -1);
                    int32_t idx_n = asm_sp.emit_lit(splice_idx);

                    MetaNode sp_n;
                    sp_n.op = static_cast<uint8_t>(MetaOp::AstSplice);
                    sp_n.ch = {h_outer, idx_n, h_in, -1};
                    asm_sp.prog.header.root_idx = asm_sp.prog.add_node(sp_n);
                    enqueue_meta_cand(std::move(asm_sp.prog), "U_ast_splice", outer_spec.organ_id);
                }
            }
        }

        for (const auto& outer_us : unary_schemas) {
            if (outer_us.is_ident_var0) continue;
            for (const auto& inner_call : a_call_pool) {
                LearnerDagAssembler asm_sp2(spool);
                int32_t h_out = asm_sp2.emit_ast_header(1u);
                h_out = asm_sp2.emit_ast_push(h_out, static_cast<uint8_t>(fn_shared::AstOp::Var), 0u, -1, -1, -1);
                h_out = asm_sp2.emit_ast_push(h_out, static_cast<uint8_t>(fn_shared::AstOp::Alu2),
                                              static_cast<uint8_t>(outer_us.self_op), 0, 0, -1);

                int32_t a0 = emit_call_slot(asm_sp2, inner_call.args[0]);
                int32_t a1 = emit_call_slot(asm_sp2, inner_call.args[1]);
                int32_t a2 = emit_call_slot(asm_sp2, inner_call.args[2]);
                int32_t a3 = emit_call_slot(asm_sp2, inner_call.args[3]);
                MetaNode cn;
                cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                cn.imm_i64 = static_cast<int64_t>(inner_call.organ_id);
                cn.ch = {a0, a1, a2, a3};
                int32_t h_in = asm_sp2.prog.add_node(cn);
                int32_t idx_n = asm_sp2.emit_lit(0);

                MetaNode sp_n;
                sp_n.op = static_cast<uint8_t>(MetaOp::AstSplice);
                sp_n.ch = {h_out, idx_n, h_in, -1};
                asm_sp2.prog.header.root_idx = asm_sp2.prog.add_node(sp_n);
                enqueue_meta_cand(std::move(asm_sp2.prog), "U_ast_splice", inner_call.organ_id);
            }
        }

        std::sort(pending_meta_cands.begin(), pending_meta_cands.end(),
                  [](const PendingMetaCand& a, const PendingMetaCand& b) {
                      if (a.node_count != b.node_count) return a.node_count < b.node_count;
                      return a.gen_seq < b.gen_seq;
                  });

        for (auto& pm : pending_meta_cands) {
            if (fuel.exhausted || fuel.min_remaining() < 64ULL) return false;
            if (try_commit_learner(std::move(pm.prog), pm.src_tag, pm.emitter_id)) return true;
        }

        return false;
    }
};

// ============================================================================
// External Observer Utilities ONLY (Strictly Separated from SingleCellEngine)
// ============================================================================
namespace single_cell_observer {

enum class PostHocObservedLevel : uint8_t {
    Level0_PerceptualOnly              = 0,
    Level1_FirstOrderStructure         = 1,
    Level2_TraceOrCandidateMethodOnly  = 2,
    Level3_VerifiedConstructiveMethod  = 3,
    Level4_ReflexiveHigherOrderClosure = 4,
};

inline const char* post_hoc_level_name(PostHocObservedLevel lv) noexcept {
    switch (lv) {
        case PostHocObservedLevel::Level0_PerceptualOnly: return "Level0_PerceptualOnly";
        case PostHocObservedLevel::Level1_FirstOrderStructure: return "Level1_FirstOrderStructure";
        case PostHocObservedLevel::Level2_TraceOrCandidateMethodOnly: return "Level2_TraceOrCandidateMethodOnly";
        case PostHocObservedLevel::Level3_VerifiedConstructiveMethod: return "Level3_VerifiedConstructiveMethod";
        case PostHocObservedLevel::Level4_ReflexiveHigherOrderClosure: return "Level4_ReflexiveHigherOrderClosure";
    }
    return "Level0_PerceptualOnly";
}

inline PostHocObservedLevel classify_post_hoc_outcome(
    const SingleCellState& state,
    bool altered_new_task_pre_rank_stream_vs_sham,
    bool altered_next_method_pre_rank_stream_vs_sham) noexcept {
    if (altered_new_task_pre_rank_stream_vs_sham && altered_next_method_pre_rank_stream_vs_sham) {
        return PostHocObservedLevel::Level4_ReflexiveHigherOrderClosure;
    }
    if (altered_new_task_pre_rank_stream_vs_sham) {
        return PostHocObservedLevel::Level3_VerifiedConstructiveMethod;
    }
    bool has_higher = false;
    bool has_first = false;
    for (const auto& g : state.G) {
        if (g.prog.header.prog_kind == ProgKind::LearnerProg) has_higher = true;
        else has_first = true;
    }
    if (has_higher) return PostHocObservedLevel::Level2_TraceOrCandidateMethodOnly;
    if (has_first) return PostHocObservedLevel::Level1_FirstOrderStructure;
    return PostHocObservedLevel::Level0_PerceptualOnly;
}

} // namespace single_cell_observer

} // namespace fn_exp4
