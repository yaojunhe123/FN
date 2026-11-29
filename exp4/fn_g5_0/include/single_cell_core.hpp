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
#include <utility>
#include <vector>

namespace fn_exp4 {

// ============================================================================
// Minimal Single-Cell Epistemic State & Deterministic Transition Law
//
// State: C_t = (P_t, G_t, Q_t, H_t, W_t, U_t)
//   - P_t : Concrete perceptual episodes + recorded formation traces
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

// Records how a scalar constant in C_derived was produced from anchor coordinates (x0, y0, x1, y1)
// via <= 2 steps of innate Alu2 operations.
struct ConstDerivRecipe {
    uint8_t depth{0}; // 0 = direct anchor coord Var(coord_idx), 1..2 = Alu2(alu_op, left, right)
    uint8_t coord_idx{0};
    fn_shared::AluOp alu_op{fn_shared::AluOp::Add};
    int32_t left_recipe{-1};
    int32_t right_recipe{-1};
    int64_t value{0};

    bool operator==(const ConstDerivRecipe& o) const noexcept = default;
};

struct FormationTraceEpisode {
    uint64_t trace_id{0};
    int64_t x0{0};
    int64_t y0{0};
    int64_t x1{0};
    int64_t y1{0};
    ProgObj target_structure{};
    std::vector<ProgObj> trace_constructor_progs{}; // Concrete derivation traces in P_t (NOT active organs in G_t)
    uint64_t discovery_ticks_spent{0};

    bool operator==(const FormationTraceEpisode& o) const noexcept = default;
};

struct PerceptualStore {
    std::vector<SensoryEpisode> sensory_episodes{};      // Current active context episodes
    std::vector<SensoryEpisode> all_sensory_episodes{};  // Complete lifetime sensory archive (never cleared)
    std::vector<FormationTraceEpisode> formation_traces{};

    bool operator==(const PerceptualStore& o) const noexcept = default;
};

struct PersistentStructureEntry {
    uint32_t organ_id{0};
    ProgObj prog{};
    std::string ast_sha256{};
    uint64_t kraft_bits{0};
    uint64_t birth_step{0};
    bool active{true};
    uint64_t pos_pole{0};
    uint64_t active_neg_pole{0};
    uint64_t historical_neg_pole{0}; // Never decremented or deleted
    // Passive provenance fields (populated ONLY when ObservationShellConfig::enable_lineage_tracking is true)
    TaintSet recorded_consumed_parent_ids{};
    TaintSet recorded_called_parent_ids{};

    bool logical_equals(const PersistentStructureEntry& o) const noexcept {
        return organ_id == o.organ_id &&
               prog == o.prog &&
               ast_sha256 == o.ast_sha256 &&
               kraft_bits == o.kraft_bits &&
               birth_step == o.birth_step &&
               active == o.active &&
               pos_pole == o.pos_pole &&
               active_neg_pole == o.active_neg_pole &&
               historical_neg_pole == o.historical_neg_pole;
    }
};

enum class ObligationKind : uint8_t {
    UnknownPrediction = 0,
    ActiveMismatch    = 1,
    StateCollision    = 2,
};

inline const char* obligation_kind_name(ObligationKind k) noexcept {
    switch (k) {
        case ObligationKind::UnknownPrediction: return "UnknownPrediction";
        case ObligationKind::ActiveMismatch: return "ActiveMismatch";
        case ObligationKind::StateCollision: return "StateCollision";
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
    std::string event_kind{};       // Canonical outcome or structural transition tag
    std::string outcome_class{};    // One of the 5 canonical outcome classes when applicable
    std::string exec_status{};
    int64_t x_input{0};
    bool had_prediction{false};
    int64_t predicted_y{0};
    int64_t observed_y{0};
    uint64_t pos_increment{0};
    uint64_t neg_increment{0};
    bool semantic_counterexample{false};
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
    uint32_t point_bucket_tension_limit{2u}; // <=2 point buckets stay sensory; >2 triggers compact structure search
    uint64_t step_fuel_budget{80000ULL};
    uint64_t higher_order_quota_num{1ULL};   // At most 1/2 of step fuel spent on existing G_t constructors
    uint64_t higher_order_quota_den{2ULL};
    uint32_t sham_burn_ticks{0u};            // Non-zero ONLY in external MatchedCostSham ablation test
    bool drop_higher_order_output{false};    // True ONLY in external OutputDropped control test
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
    uint32_t active_value_organ_id{0}; // 0 => using provisional Q buckets
    uint64_t total_pos_pole{0};
    uint64_t active_neg_pole{0};
    uint64_t historical_neg_pole{0};   // Monotone non-decreasing across entire lifetime

    bool has_work_tension(const SingleCellConfig& cfg) const noexcept {
        if (active_value_organ_id != 0u) return false;
        return Q.buckets.size() > cfg.point_bucket_tension_limit;
    }

    // Constraint 1: Local fixed point requires U_t == empty AND active_neg_pole == 0 AND no work tension.
    // Returning Unknown inserts into U_t, so Unknown is NEVER a fixed point.
    bool is_at_local_fixed_point(const SingleCellConfig& cfg) const noexcept {
        return U.empty() && active_neg_pole == 0u && !has_work_tension(cfg);
    }

    std::string deterministic_logical_digest() const {
        fn_shared::Sha256 h;
        h.update_u64(step_counter);
        h.update_u32(next_organ_id);
        h.update_u64(next_obligation_id);
        h.update_u32(active_value_organ_id);
        h.update_u64(total_pos_pole);
        h.update_u64(active_neg_pole);
        h.update_u64(historical_neg_pole);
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
        h.update_u32(static_cast<uint32_t>(G.size()));
        for (const auto& g : G) {
            h.update_u32(g.organ_id);
            h.update(g.ast_sha256);
            h.update_u64(g.kraft_bits);
            h.update_u64(g.birth_step);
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
            h.update_u64(ev.spent_ticks);
            h.update_u32(ev.subject_organ_id);
            h.update(ev.ast_sha256);
        }
        return h.digest_hex();
    }
};

struct PreRankAstRecord {
    uint32_t emit_index{0};
    std::string source_tag{}; // "G_higher_order" or "nu0_primitive"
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
    uint64_t cpu_ns_spent{0};
    uint64_t wall_ns_spent{0};
    uint64_t observer_cpu_ns_spent{0};
    TaintSet step_called_organ_ids{};
    std::vector<PreRankAstRecord> pre_rank_ast_stream{};
};

// ---------------------------------------------------------------------------
// Helper: Build active ProgOrganSlot list from G_t (preserving stable organ_id)
// ---------------------------------------------------------------------------
inline std::vector<ProgOrganSlot> collect_active_organ_slots(const std::vector<PersistentStructureEntry>& G) {
    std::vector<ProgOrganSlot> out;
    for (const auto& g : G) {
        if (g.active) out.push_back(ProgOrganSlot{g.organ_id, g.prog});
    }
    return out;
}

// ---------------------------------------------------------------------------
// Publicly Registered 2-Step Innate Alu2 Sensory Constant Derivation
// Operates ONLY on two experienced anchor episodes (x0, y0) and (x1, y1).
// ---------------------------------------------------------------------------
struct DerivedConstPool {
    std::vector<ConstDerivRecipe> recipes{};
    std::map<int64_t, std::vector<int32_t>> val_to_recipe_idxs{};
    std::map<std::pair<int64_t, uint8_t>, size_t> val_depth_counts{};
};

inline void add_derived_recipe(DerivedConstPool& pool, const ConstDerivRecipe& r, size_t max_alts_per_val_depth = 8u) {
    size_t& cnt = pool.val_depth_counts[{r.value, r.depth}];
    if (cnt >= max_alts_per_val_depth) return;
    auto& vec = pool.val_to_recipe_idxs[r.value];
    if (vec.size() >= 24u) return;
    int32_t ridx = static_cast<int32_t>(pool.recipes.size());
    pool.recipes.push_back(r);
    vec.push_back(ridx);
    ++cnt;
}

inline DerivedConstPool build_sensory_derived_constants(
    int64_t x0, int64_t y0, int64_t x1, int64_t y1,
    FuelStack& fuel, DualLedgerMeter& meter) {
    DerivedConstPool pool;
    const std::array<int64_t, 4> seeds{x0, y0, x1, y1};
    for (uint8_t i = 0; i < 4u; ++i) {
        if (!fuel.spend(1, &meter)) return pool;
        ConstDerivRecipe r;
        r.depth = 0u;
        r.coord_idx = i;
        r.value = seeds[i];
        add_derived_recipe(pool, r);
    }

    static constexpr std::array<fn_shared::AluOp, 5> kDerivOps{
        fn_shared::AluOp::Sub,
        fn_shared::AluOp::Div,
        fn_shared::AluOp::Add,
        fn_shared::AluOp::Mul,
        fn_shared::AluOp::Mod,
    };

    // Depth 1: binary primitive operations over the 4 anchor coordinates
    const size_t n0 = pool.recipes.size();
    for (fn_shared::AluOp op : kDerivOps) {
        bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
        bool skip_self = (op == fn_shared::AluOp::Sub || op == fn_shared::AluOp::Div || op == fn_shared::AluOp::Mod);
        for (size_t i = 0; i < n0; ++i) {
            size_t j_start = is_comm ? i : 0u;
            for (size_t j = j_start; j < n0; ++j) {
                if (skip_self && i == j) continue;
                int64_t lv = pool.recipes[i].value;
                int64_t rv_in = pool.recipes[j].value;
                if ((op == fn_shared::AluOp::Div || op == fn_shared::AluOp::Mod) && rv_in == 0) continue;
                if (op == fn_shared::AluOp::Div && (static_cast<__int128>(lv) % static_cast<__int128>(rv_in) != 0)) continue;
                if (!fuel.spend(1, &meter)) return pool;
                fn_shared::RuntimeVal rv{};
                auto st = fn_shared::vm_detail::eval_alu2(
                    op, fn_shared::CarrierTag::Int128, 0u,
                    fn_shared::RuntimeVal::make_i128(lv),
                    fn_shared::RuntimeVal::make_i128(rv_in),
                    rv);
                if (st != fn_shared::ExecStatus::Ok) continue;
                __int128 v128 = rv.lanes[0];
                if (v128 < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
                    v128 > static_cast<__int128>(std::numeric_limits<int64_t>::max())) continue;
                ConstDerivRecipe nr;
                nr.depth = 1u;
                nr.alu_op = op;
                nr.left_recipe = static_cast<int32_t>(i);
                nr.right_recipe = static_cast<int32_t>(j);
                nr.value = static_cast<int64_t>(v128);
                add_derived_recipe(pool, nr);
            }
        }
    }

    // Depth 2: exact ratios/differences combining depth-1 relational deltas (e.g. (y1-y0)/(x1-x0))
    const size_t n1 = pool.recipes.size();
    for (fn_shared::AluOp op : {fn_shared::AluOp::Div, fn_shared::AluOp::Sub}) {
        for (size_t i = n0; i < n1; ++i) {
            for (size_t j = n0; j < n1; ++j) {
                if (i == j) continue;
                int64_t lv = pool.recipes[i].value;
                int64_t rv_in = pool.recipes[j].value;
                if (op == fn_shared::AluOp::Div) {
                    if (rv_in == 0) continue;
                    if (static_cast<__int128>(lv) % static_cast<__int128>(rv_in) != 0) continue;
                }
                if (!fuel.spend(1, &meter)) return pool;
                fn_shared::RuntimeVal rv{};
                auto st = fn_shared::vm_detail::eval_alu2(
                    op, fn_shared::CarrierTag::Int128, 0u,
                    fn_shared::RuntimeVal::make_i128(lv),
                    fn_shared::RuntimeVal::make_i128(rv_in),
                    rv);
                if (st != fn_shared::ExecStatus::Ok) continue;
                __int128 v128 = rv.lanes[0];
                if (v128 < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
                    v128 > static_cast<__int128>(std::numeric_limits<int64_t>::max())) continue;
                ConstDerivRecipe nr;
                nr.depth = 2u;
                nr.alu_op = op;
                nr.left_recipe = static_cast<int32_t>(i);
                nr.right_recipe = static_cast<int32_t>(j);
                nr.value = static_cast<int64_t>(v128);
                add_derived_recipe(pool, nr);
            }
        }
    }

    // Residual step on anchor (x0, y0): for any derived rate k, y0 - k * x0 and y0 + k * x0
    const size_t n2 = pool.recipes.size();
    int32_t x0_ridx = 0; // seeds[0] == x0
    int32_t y0_ridx = 1; // seeds[1] == y0
    for (size_t k = 0; k < n2; ++k) {
        if (!fuel.spend(2, &meter)) return pool;
        fn_shared::RuntimeVal prod_rv{};
        if (fn_shared::vm_detail::eval_alu2(
                fn_shared::AluOp::Mul, fn_shared::CarrierTag::Int128, 0u,
                fn_shared::RuntimeVal::make_i128(pool.recipes[k].value),
                fn_shared::RuntimeVal::make_i128(x0), prod_rv) != fn_shared::ExecStatus::Ok) {
            continue;
        }
        __int128 p128 = prod_rv.lanes[0];
        if (p128 < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
            p128 > static_cast<__int128>(std::numeric_limits<int64_t>::max())) continue;
        ConstDerivRecipe prod_r;
        prod_r.depth = static_cast<uint8_t>(pool.recipes[k].depth + 1u);
        prod_r.alu_op = fn_shared::AluOp::Mul;
        prod_r.left_recipe = static_cast<int32_t>(k);
        prod_r.right_recipe = x0_ridx;
        prod_r.value = static_cast<int64_t>(p128);
        int32_t prod_idx = static_cast<int32_t>(pool.recipes.size());
        pool.recipes.push_back(prod_r);

        fn_shared::RuntimeVal rem_rv{};
        if (fn_shared::vm_detail::eval_alu2(
                fn_shared::AluOp::Sub, fn_shared::CarrierTag::Int128, 0u,
                fn_shared::RuntimeVal::make_i128(y0), prod_rv, rem_rv) == fn_shared::ExecStatus::Ok) {
            __int128 r128 = rem_rv.lanes[0];
            if (r128 >= static_cast<__int128>(std::numeric_limits<int64_t>::min()) &&
                r128 <= static_cast<__int128>(std::numeric_limits<int64_t>::max())) {
                ConstDerivRecipe rem_r;
                rem_r.depth = static_cast<uint8_t>(prod_r.depth + 1u);
                rem_r.alu_op = fn_shared::AluOp::Sub;
                rem_r.left_recipe = y0_ridx;
                rem_r.right_recipe = prod_idx;
                rem_r.value = static_cast<int64_t>(r128);
                add_derived_recipe(pool, rem_r);
            }
        }
    }
    return pool;
}

// ---------------------------------------------------------------------------
// Mechanically record concrete FormationTrace ProgObjs showing how `target`
// was constructed from anchor inputs (Var(0)=x0, Var(1)=y0, Var(2)=x1, Var(3)=y1).
// Stored strictly as trace episodes in P_t (NOT pre-committed to G_t).
// ---------------------------------------------------------------------------
inline std::vector<ProgObj> build_formation_trace_constructor_progs(
    const ProgObj& target,
    const DerivedConstPool& pool) {
    std::vector<ProgObj> results;
    if (target.header.prog_kind != ProgKind::TaskProg || target.nodes.empty()) return results;

    std::vector<size_t> lit_node_positions;
    std::vector<std::vector<int32_t>> choices_per_lit;
    for (size_t ni = 0; ni < target.nodes.size(); ++ni) {
        if (target.nodes[ni].op == static_cast<uint8_t>(fn_shared::AstOp::Lit)) {
            auto it = pool.val_to_recipe_idxs.find(target.nodes[ni].imm_i64);
            if (it == pool.val_to_recipe_idxs.end() || it->second.empty()) return results;
            lit_node_positions.push_back(ni);
            choices_per_lit.push_back(it->second);
        }
    }

    std::vector<int32_t> picked(lit_node_positions.size(), 0);
    std::vector<std::pair<std::pair<size_t, std::string>, ProgObj>> candidates;
    std::function<void(size_t)> gen = [&](size_t depth) {
        if (candidates.size() >= 1024u) return;
        if (depth == lit_node_positions.size()) {
            ProgObj ctor;
            ctor.header.prog_kind = ProgKind::LearnerProg;
            ctor.header.param_argc = 4u;
            ctor.header.return_arity = 1u;

            std::array<int32_t, 4> coord_nodes{-1, -1, -1, -1};
            for (uint8_t c = 0; c < 4u; ++c) {
                coord_nodes[c] = ctor.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), c});
            }
            std::map<int32_t, int32_t> recipe_to_node;
            std::function<int32_t(int32_t)> emit_recipe = [&](int32_t ridx) -> int32_t {
                auto it = recipe_to_node.find(ridx);
                if (it != recipe_to_node.end()) return it->second;
                const auto& r = pool.recipes[static_cast<size_t>(ridx)];
                int32_t nid = -1;
                if (r.depth == 0u) {
                    nid = coord_nodes[r.coord_idx & 3u];
                } else {
                    int32_t ln = emit_recipe(r.left_recipe);
                    int32_t rn = emit_recipe(r.right_recipe);
                    MetaNode an;
                    an.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                    an.subop = static_cast<uint8_t>(r.alu_op);
                    an.ch = {ln, rn, -1, -1};
                    nid = ctor.add_node(an);
                }
                recipe_to_node[ridx] = nid;
                return nid;
            };
            std::map<int64_t, int32_t> idx_lit_cache;
            auto emit_idx_lit = [&](int32_t v) -> int32_t {
                if (v < 0) return -1;
                auto it = idx_lit_cache.find(v);
                if (it != idx_lit_cache.end()) return it->second;
                MetaNode ln;
                ln.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
                ln.imm_i64 = v;
                int32_t id = ctor.add_node(ln);
                idx_lit_cache[v] = id;
                return id;
            };

            MetaNode hdr_n;
            hdr_n.op = static_cast<uint8_t>(MetaOp::AstConstruct);
            hdr_n.subop = 0u;
            hdr_n.bound_slot = static_cast<int8_t>(target.header.param_argc);
            hdr_n.imm_i64 = 0;
            int32_t cur_h = ctor.add_node(hdr_n);

            size_t lit_ord = 0;
            for (const auto& tnd : target.nodes) {
                if (tnd.ch[2] >= 0 || tnd.ch[3] >= 0) return;
                int32_t c0_n = (tnd.ch[0] >= 0) ? emit_idx_lit(tnd.ch[0]) : -1;
                int32_t c1_n = (tnd.ch[1] >= 0) ? emit_idx_lit(tnd.ch[1]) : -1;
                int32_t dyn_imm_n = -1;
                int64_t static_imm = tnd.imm_i64;
                if (tnd.op == static_cast<uint8_t>(fn_shared::AstOp::Lit)) {
                    dyn_imm_n = emit_recipe(picked[lit_ord++]);
                    static_imm = 0;
                }
                MetaNode push_n;
                push_n.op = static_cast<uint8_t>(MetaOp::AstConstruct);
                push_n.subop = static_cast<uint8_t>(tnd.subop + 1u);
                push_n.bound_slot = static_cast<int8_t>(tnd.op);
                push_n.carrier = tnd.carrier;
                push_n.modulus = tnd.modulus;
                push_n.imm_i64 = static_imm;
                push_n.ch = {cur_h, c0_n, c1_n, dyn_imm_n};
                cur_h = ctor.add_node(push_n);
                if (ctor.nodes.size() > kNMetaMax) return;
            }
            ctor.header.root_idx = cur_h;
            std::string err;
            if (validate_prog_obj(ctor, nullptr, nullptr, &err)) {
                std::string sha = canonical_prog_sha256(ctor);
                candidates.push_back({{ctor.nodes.size(), sha}, std::move(ctor)});
            }
            return;
        }
        for (int32_t ridx : choices_per_lit[depth]) {
            picked[depth] = ridx;
            gen(depth + 1u);
        }
    };
    gen(0u);
    std::sort(candidates.begin(), candidates.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    std::set<std::string> seen_shas;
    for (auto& kv : candidates) {
        if (seen_shas.insert(kv.first.second).second) {
            results.push_back(std::move(kv.second));
            if (results.size() >= 128u) break;
        }
    }
    return results;
}

// ============================================================================
// SingleCellEngine: Pure Endogenous State-Transition Law (Zero Level Branches)
// ============================================================================
class SingleCellEngine {
public:
    // Enter a new environmental context while preserving 100% of G_t, P.all_sensory_episodes,
    // P.formation_traces, H_t, W_t, and historical_neg_pole.
    static void enter_new_context(SingleCellState& state) {
        state.P.sensory_episodes.clear();
        state.Q = ProvisionalQuotientState{};
        state.U.clear();
        state.active_value_organ_id = 0u;
        state.active_neg_pole = 0u;
    }

    // Query cell's current response on x_cur (without feedback yet)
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
        return false; // Unseen point after chaos rupture -> Unknown!
    }

    // Full practice + endogenous variation step: (C_t, x_cur, y_obs) -> (C_{t+1}, StepExecutionReceipt)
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

        // 1. Attempt prediction under current state
        int64_t y_pred = 0;
        bool predicted = predict_only(
            state, x_cur, has_prev_x, x_prev, y_pred, step_fuel, state.W, obs_cfg.enable_lineage_tracking);
        rec.had_prediction = predicted;
        rec.predicted_y = y_pred;

        uint64_t pred_ticks = std::max<uint64_t>(1ULL, state.W.vm_ticks - t0_ticks);
        if (!predicted) {
            // Constraint 1: Unknown MUST create an unsatisfied obligation in U_t (NEVER a fixed point!)
            state.U.push_back(UnsatisfiedObligation{
                state.next_obligation_id++, rec.step_index, ObligationKind::UnknownPrediction,
                x_cur, has_prev_x, x_prev, y_obs});
            rec.practice_outcome_class = "InsufficientObservation";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "PracticeUnknown", "InsufficientObservation", "ProbeCapReached",
                x_cur, false, 0, y_obs, 0u, 0u, false, pred_ticks, state.active_value_organ_id, ""});
        } else if (y_pred == y_obs) {
            ++state.total_pos_pole;
            for (auto& g : state.G) {
                if (g.organ_id == state.active_value_organ_id) ++g.pos_pole;
            }
            rec.practice_outcome_class = "VerifiedMatch";
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "PracticeMatch", "VerifiedMatch", "Ok",
                x_cur, true, y_pred, y_obs, 1u, 0u, false, pred_ticks, state.active_value_organ_id, ""});
        } else {
            ++state.active_neg_pole;
            ++state.historical_neg_pole; // Strictly monotone; never erased!
            for (auto& g : state.G) {
                if (g.organ_id == state.active_value_organ_id) {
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
                x_cur, true, y_pred, y_obs, 0u, 1u, true, pred_ticks, state.active_value_organ_id, ""});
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
                // Single-variable point buckets cannot consistently represent colliding x_cur: quarantine bucket!
                state.Q.kind = ProvisionalQuotientKind::PointEqualitySplit;
                for (auto& b : state.Q.buckets) {
                    if (std::find(b.member_xs.begin(), b.member_xs.end(), x_cur) != b.member_xs.end()) {
                        b.conflicted = true;
                    }
                }
                state.U.push_back(UnsatisfiedObligation{
                    state.next_obligation_id++, rec.step_index, ObligationKind::StateCollision,
                    x_cur, has_prev_x, x_prev, y_obs});
                if (state.active_neg_pole == 0u) state.active_neg_pole = 1u;
            } else if (state.Q.buckets.empty()) {
                // Initial chaos bucket pi_0(x) = 0 (provisional only!)
                ProvisionalBucket b0;
                b0.bucket_id = 0u;
                b0.representative_y = y_obs;
                b0.member_xs.push_back(x_cur);
                b0.proved_mathematical_quotient = false;
                state.Q.kind = ProvisionalQuotientKind::ChaosUndifferentiated;
                state.Q.proved_mathematical_quotient = false;
                state.Q.buckets.push_back(std::move(b0));
                state.U.clear();
                state.active_neg_pole = 0u;
            } else if (state.Q.kind == ProvisionalQuotientKind::ChaosUndifferentiated) {
                if (state.Q.buckets[0].representative_y == y_obs) {
                    if (std::find(state.Q.buckets[0].member_xs.begin(),
                                  state.Q.buckets[0].member_xs.end(), x_cur) == state.Q.buckets[0].member_xs.end()) {
                        state.Q.buckets[0].member_xs.push_back(x_cur);
                    }
                    state.U.clear();
                    state.active_neg_pole = 0u;
                } else {
                    // Rupture chaos bucket into provisional point-equality buckets!
                    state.Q.kind = ProvisionalQuotientKind::PointEqualitySplit;
                    ProvisionalBucket b1;
                    b1.bucket_id = static_cast<uint32_t>(state.Q.buckets.size());
                    b1.representative_y = y_obs;
                    b1.member_xs.push_back(x_cur);
                    b1.proved_mathematical_quotient = false;
                    state.Q.buckets.push_back(std::move(b1));
                    // Point-equality split resolves already-seen points ONLY if below tension limit;
                    // unseen future points will return Unknown -> U_t != empty!
                    if (!state.has_work_tension(cfg)) {
                        state.U.clear();
                        state.active_neg_pole = 0u;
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
                    state.active_neg_pole = 0u;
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

        // 4. Endogenous Structural Variation nu: (P_t, G_t, Q_t, U_t) -> Delta C_t
        rec.entered_variation = true;
        run_endogenous_variation(state, cfg, obs_cfg, step_fuel, rec);
        rec.at_fixed_point_after = state.is_at_local_fixed_point(cfg);
        finalize_step_clocks(state, rec, t0_ticks, c0_ns, w0_ns, obs0_ns);
        return rec;
    }

    // Query prediction on a fresh test input without mutating state (for post-step verification)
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

    static bool check_candidate_on_episodes(
        const ProgObj& cand,
        const std::vector<SensoryEpisode>& eps,
        const std::vector<ProgOrganSlot>& active_slots,
        FuelStack& fuel,
        DualLedgerMeter& meter,
        bool enable_lineage_tracking) {
        if (eps.empty()) return false;
        MetaHandleArena arena;
        uint64_t verified = 0;
        for (const auto& ep : eps) {
            if (cand.header.param_argc >= 2u && !ep.has_prev_x) continue;
            std::vector<MetaValue> in_args{MetaValue::make_scalar(ep.x_cur)};
            if (cand.header.param_argc >= 2u) in_args.push_back(MetaValue::make_scalar(ep.x_prev));
            auto er = eval_prog_obj(
                cand, in_args, {}, {}, arena, fuel, meter, {}, 0, false,
                &active_slots, enable_lineage_tracking);
            if (er.status != fn_shared::ExecStatus::Ok || er.val.kind != MetaValKind::Scalar) {
                return false;
            }
            if (static_cast<int64_t>(er.val.scalar.lanes[0]) != ep.y_obs) {
                return false;
            }
            ++verified;
        }
        return verified >= 2u;
    }

    static void run_endogenous_variation(
        SingleCellState& state,
        const SingleCellConfig& cfg,
        const ObservationShellConfig& obs_cfg,
        FuelStack& fuel,
        StepExecutionReceipt& rec) {
        const auto& eps = state.P.sensory_episodes;
        if (eps.size() < 2u) return;

        // Snapshot G_t so rejected speculation restores G_t identically while keeping H_t and W_t
        const auto saved_G = state.G;
        const uint32_t saved_active_id = state.active_value_organ_id;
        uint64_t var_t0 = state.W.vm_ticks;

        // Determine if single-variable collision requires legal history-lag state expansion (x_t, x_{t-1})
        bool has_single_var_collision = false;
        for (size_t i = 0; i < eps.size(); ++i) {
            for (size_t j = i + 1; j < eps.size(); ++j) {
                if (eps[i].x_cur == eps[j].x_cur && eps[i].y_obs != eps[j].y_obs) {
                    has_single_var_collision = true;
                    break;
                }
            }
            if (has_single_var_collision) break;
        }

        // Select first two distinct anchor episodes from P_t
        const SensoryEpisode& a0 = eps[0];
        size_t idx1 = 1u;
        for (size_t k = 1u; k < eps.size(); ++k) {
            if (eps[k].x_cur != a0.x_cur || eps[k].y_obs != a0.y_obs) { idx1 = k; break; }
        }
        const SensoryEpisode& a1 = eps[idx1];

        auto active_slots = collect_active_organ_slots(state.G);
        uint32_t emit_seq = 0;

        auto emit_and_test = [&](const ProgObj& cand,
                                 const std::string& src_tag,
                                 uint32_t emitter_id,
                                 const TaintSet& consumed_ids,
                                 const TaintSet& called_ids,
                                 const DerivedConstPool* opt_pool) -> bool {
            ++state.W.candidates_evaluated;
            std::string csha = canonical_prog_sha256(cand);
            if (obs_cfg.enable_pre_rank_stream_log) {
                uint64_t tc0 = read_thread_cpu_ns();
                rec.pre_rank_ast_stream.push_back(PreRankAstRecord{
                    emit_seq, src_tag, emitter_id, csha, cand,
                    obs_cfg.enable_lineage_tracking ? consumed_ids : TaintSet{},
                    obs_cfg.enable_lineage_tracking ? called_ids : TaintSet{}});
                state.W.observer_cpu_ns += (read_thread_cpu_ns() - tc0);
            }
            ++emit_seq;

            if (!check_candidate_on_episodes(cand, eps, active_slots, fuel, state.W, obs_cfg.enable_lineage_tracking)) {
                return false;
            }

            // Candidate resolved all current episodes! Commit into G_t.
            for (auto& old_g : state.G) {
                if (old_g.organ_id == state.active_value_organ_id) {
                    old_g.active = false;
                }
            }
            uint32_t new_id = state.next_organ_id++;
            PersistentStructureEntry entry;
            entry.organ_id = new_id;
            entry.prog = cand;
            entry.ast_sha256 = csha;
            entry.kraft_bits = compute_prog_kraft_bits(cand);
            entry.birth_step = rec.step_index;
            entry.active = true;
            entry.pos_pole = eps.size();
            entry.active_neg_pole = 0u;
            entry.historical_neg_pole = 0u;
            if (obs_cfg.enable_lineage_tracking) {
                entry.recorded_consumed_parent_ids = consumed_ids;
                entry.recorded_called_parent_ids = called_ids;
            }
            state.G.push_back(entry);
            state.active_value_organ_id = new_id;
            state.active_neg_pole = 0u;
            state.U.clear();
            rec.committed_value_organ_id = new_id;

            uint64_t discovery_ticks = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
            state.H.push_back(CellHistoryEvent{
                state.H.size(), "StructureCommitted", "VerifiedMatch", "Ok",
                eps.back().x_cur, true, eps.back().y_obs, eps.back().y_obs,
                1u, 0u, false, discovery_ticks, new_id, csha});

            // Record concrete formation trace into P_t (sensory trace of how this structure formed)
            if (opt_pool != nullptr && cand.header.param_argc == 1u) {
                auto trace_ctors = build_formation_trace_constructor_progs(cand, *opt_pool);
                if (!trace_ctors.empty()) {
                    state.P.formation_traces.push_back(FormationTraceEpisode{
                        state.P.formation_traces.size(),
                        a0.x_cur, a0.y_obs, a1.x_cur, a1.y_obs,
                        cand, std::move(trace_ctors), discovery_ticks});
                }
            }
            return true;
        };

        // -------------------------------------------------------------------
        // Stage nu.A: Execute existing AstHandle-producing structures in G_t
        // (At birth G_0 == empty, so zero candidates come from here!)
        // -------------------------------------------------------------------
        if (cfg.sham_burn_ticks > 0u) {
            (void)fuel.spend(std::min<uint64_t>(cfg.sham_burn_ticks, fuel.min_remaining()), &state.W);
        }

        uint64_t ho_cap = (fuel.min_remaining() * cfg.higher_order_quota_num) /
                          std::max<uint64_t>(1ULL, cfg.higher_order_quota_den);
        if (!has_single_var_collision && ho_cap > 8ULL) {
            for (const auto& g : state.G) {
                if (!g.active || g.prog.header.prog_kind != ProgKind::LearnerProg) continue;
                if (g.prog.header.param_argc != 4u) continue;
                if (!fuel.push_frame(ho_cap)) break;

                MetaHandleArena ho_arena;
                ProgObj wrapper;
                wrapper.header.prog_kind = ProgKind::LearnerProg;
                wrapper.header.param_argc = 4u;
                int32_t v0 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
                int32_t v1 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 1});
                int32_t v2 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 2});
                int32_t v3 = wrapper.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 3});
                MetaNode call_n;
                call_n.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                call_n.subop = 0u;
                call_n.imm_i64 = static_cast<int64_t>(g.organ_id);
                call_n.ch = {v0, v1, v2, v3};
                wrapper.header.root_idx = wrapper.add_node(call_n);

                auto mr = eval_prog_obj(
                    wrapper,
                    {MetaValue::make_scalar(a0.x_cur), MetaValue::make_scalar(a0.y_obs),
                     MetaValue::make_scalar(a1.x_cur), MetaValue::make_scalar(a1.y_obs)},
                    {}, {}, ho_arena, fuel, state.W, {}, 0, false,
                    &active_slots, obs_cfg.enable_lineage_tracking, cfg.call_policy);
                fuel.pop_frame();
                fuel.exhausted = (fuel.physical_timeout || fuel.min_remaining() == 0ULL);

                if (obs_cfg.enable_lineage_tracking) {
                    rec.step_called_organ_ids = taint_union(rec.step_called_organ_ids, mr.called_organ_ids);
                }

                if (mr.status == fn_shared::ExecStatus::Ok && mr.val.kind == MetaValKind::AstHandle) {
                    if (cfg.drop_higher_order_output) {
                        // Control_OutputDropped: organ executed and spent ticks, output handle intentionally ignored!
                        continue;
                    }
                    const ProgObj* built = ho_arena.get(mr.val.ast_handle);
                    if (built && built->header.prog_kind == ProgKind::TaskProg) {
                        ProgObj cand_copy = *built;
                        std::string verr;
                        if (validate_prog_obj(cand_copy, &fuel, &state.W, &verr)) {
                            if (emit_and_test(cand_copy, "G_higher_order", g.organ_id,
                                              mr.consumed_organ_ids, mr.called_organ_ids, nullptr)) {
                                try_sublate_formation_traces(state, cfg, obs_cfg, fuel, rec);
                                return;
                            }
                        }
                    }
                }
            }
        }

        // -------------------------------------------------------------------
        // Stage nu.B: Base Innate Primitive Expansion nu_0 (Size-Lexicographic)
        // -------------------------------------------------------------------
        DerivedConstPool cpool = build_sensory_derived_constants(
            a0.x_cur, a0.y_obs, a1.x_cur, a1.y_obs, fuel, state.W);
        if (fuel.exhausted) {
            record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
            return;
        }

        uint8_t target_argc = has_single_var_collision ? 2u : 1u;
        std::vector<ProgObj> expr_pool;
        std::map<std::string, size_t> obs_sig_rep;

        auto register_expr = [&](const ProgObj& e) -> bool {
            if (!fuel.spend(1, &state.W)) return true;
            // Compute observational signature on up to first 4 sensory episodes (retaining dormant members in Q_t!)
            std::ostringstream sig;
            MetaHandleArena ar;
            bool any_ok = false;
            for (size_t k = 0; k < std::min<size_t>(eps.size(), 4u); ++k) {
                if (target_argc >= 2u && !eps[k].has_prev_x) continue;
                std::vector<MetaValue> in_v{MetaValue::make_scalar(eps[k].x_cur)};
                if (target_argc >= 2u) in_v.push_back(MetaValue::make_scalar(eps[k].x_prev));
                FuelStack sub_f(std::min<uint64_t>(64ULL, fuel.min_remaining()));
                auto r = eval_prog_obj(e, in_v, {}, {}, ar, sub_f, state.W, {}, 0, false, &active_slots, false);
                if (!fuel.spend(std::min<uint64_t>(r.ticks_spent, fuel.min_remaining()), nullptr)) {
                    fuel.exhausted = true;
                    return true;
                }
                if (r.status == fn_shared::ExecStatus::Ok && r.val.kind == MetaValKind::Scalar) {
                    sig << static_cast<int64_t>(r.val.scalar.lanes[0]) << ",";
                    any_ok = true;
                } else {
                    sig << "T,";
                }
            }
            if (!any_ok) return false;
            std::string key = sig.str();
            std::string sha = canonical_prog_sha256(e);
            if (obs_sig_rep.count(key)) {
                state.Q.dormant_fiber_ast_shas[key].push_back(sha);
                return false;
            }
            obs_sig_rep[key] = expr_pool.size();
            expr_pool.push_back(e);
            return emit_and_test(e, "nu0_primitive", 0u, {}, {}, &cpool);
        };

        // Size-1 atoms: Var(0), optional legal lag Var(1), active Order-0 CallOrgan, and sensory-derived Lit(c)
        for (uint8_t v = 0; v < target_argc; ++v) {
            ProgObj pv;
            pv.header.prog_kind = ProgKind::TaskProg;
            pv.header.param_argc = target_argc;
            pv.header.root_idx = pv.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), v});
            if (register_expr(pv)) {
                if (fuel.exhausted) record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
                else try_sublate_formation_traces(state, cfg, obs_cfg, fuel, rec);
                return;
            }
        }

        for (const auto& sl : active_slots) {
            if (sl.ast.header.prog_kind == ProgKind::TaskProg && sl.ast.header.param_argc == 1u) {
                ProgObj pc;
                pc.header.prog_kind = ProgKind::TaskProg;
                pc.header.param_argc = target_argc;
                int32_t iv = pc.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
                MetaNode cn;
                cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan);
                cn.imm_i64 = static_cast<int64_t>(sl.organ_id);
                cn.ch = {iv, -1, -1, -1};
                pc.header.root_idx = pc.add_node(cn);
                if (register_expr(pc)) {
                    if (fuel.exhausted) record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
                    else try_sublate_formation_traces(state, cfg, obs_cfg, fuel, rec);
                    return;
                }
            }
        }

        // Select up to 24 sensory-derived constants across derivation stages (depth 0 seeds, depth 1 ops,
        // depth 2 exact ratios/deltas, depth >=3 anchor residuals), ordered within each stage by (|value|, value)
        // so large depth-1 products (e.g. y1*y1) never starve out small exact ratios (e.g. (y1-y0)/(x1-x0)).
        std::array<std::vector<std::pair<std::pair<uint64_t, int64_t>, int64_t>>, 4> stage_buckets;
        for (const auto& [dval, ridxs] : cpool.val_to_recipe_idxs) {
            uint8_t min_d = 255u;
            for (int32_t ri : ridxs) min_d = std::min(min_d, cpool.recipes[static_cast<size_t>(ri)].depth);
            size_t b_idx = (min_d >= 3u) ? 3u : static_cast<size_t>(min_d);
            uint64_t mag = (dval < 0) ? static_cast<uint64_t>(-(dval + 1)) + 1ULL : static_cast<uint64_t>(dval);
            stage_buckets[b_idx].push_back({{mag, dval}, dval});
        }
        for (auto& sb : stage_buckets) std::sort(sb.begin(), sb.end());

        static constexpr std::array<size_t, 4> kStageQuotas{4u, 8u, 6u, 6u};
        std::vector<int64_t> ordered_consts;
        std::set<int64_t> chosen_consts;
        for (size_t stg = 0; stg < 4u; ++stg) {
            size_t added = 0;
            for (const auto& item : stage_buckets[stg]) {
                if (ordered_consts.size() >= 24u || added >= kStageQuotas[stg]) break;
                if (chosen_consts.insert(item.second).second) {
                    ordered_consts.push_back(item.second);
                    ++added;
                }
            }
        }
        for (size_t stg = 0; stg < 4u && ordered_consts.size() < 24u; ++stg) {
            for (const auto& item : stage_buckets[stg]) {
                if (ordered_consts.size() >= 24u) break;
                if (chosen_consts.insert(item.second).second) {
                    ordered_consts.push_back(item.second);
                }
            }
        }

        for (int64_t dval : ordered_consts) {
            ProgObj pl;
            pl.header.prog_kind = ProgKind::TaskProg;
            pl.header.param_argc = target_argc;
            MetaNode ln;
            ln.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
            ln.imm_i64 = dval;
            pl.header.root_idx = pl.add_node(ln);
            if (register_expr(pl)) {
                if (fuel.exhausted) record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
                else try_sublate_formation_traces(state, cfg, obs_cfg, fuel, rec);
                return;
            }
        }

        // Bottom-up size-lexicographic binary composition (sizes up to 5 nodes)
        static constexpr std::array<fn_shared::AluOp, 5> kSynthOps{
            fn_shared::AluOp::Add,
            fn_shared::AluOp::Sub,
            fn_shared::AluOp::Mul,
            fn_shared::AluOp::Div,
            fn_shared::AluOp::Mod,
        };

        auto combine_two = [](const ProgObj& lhs, const ProgObj& rhs, fn_shared::AluOp op, uint8_t argc) -> ProgObj {
            ProgObj out;
            out.header.prog_kind = ProgKind::TaskProg;
            out.header.param_argc = argc;
            out.nodes = lhs.nodes;
            int32_t l_root = lhs.header.root_idx;
            int32_t offset = static_cast<int32_t>(out.nodes.size());
            for (MetaNode rn : rhs.nodes) {
                for (int c = 0; c < 4; ++c) {
                    if (rn.ch[static_cast<size_t>(c)] >= 0) rn.ch[static_cast<size_t>(c)] += offset;
                }
                out.add_node(rn);
            }
            int32_t r_root = rhs.header.root_idx + offset;
            MetaNode top;
            top.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
            top.subop = static_cast<uint8_t>(op);
            top.ch = {l_root, r_root, -1, -1};
            out.header.root_idx = out.add_node(top);
            return out;
        };

        auto depends_on_input = [](const ProgObj& p) noexcept -> bool {
            for (const auto& nd : p.nodes) {
                if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Var) ||
                    nd.op == static_cast<uint8_t>(fn_shared::AstOp::CallOrgan)) {
                    return true;
                }
            }
            return false;
        };

        for (uint32_t target_sz = 3u; target_sz <= 5u; ++target_sz) {
            size_t snap_n = expr_pool.size();
            for (fn_shared::AluOp op : kSynthOps) {
                bool is_comm = (op == fn_shared::AluOp::Add || op == fn_shared::AluOp::Mul);
                for (size_t i = 0; i < snap_n; ++i) {
                    bool dep_i = depends_on_input(expr_pool[i]);
                    size_t j_start = is_comm ? i : 0u;
                    for (size_t j = j_start; j < snap_n; ++j) {
                        if (expr_pool[i].nodes.size() + expr_pool[j].nodes.size() + 1u != target_sz) continue;
                        if (!dep_i && !depends_on_input(expr_pool[j])) continue;
                        ProgObj comb = combine_two(expr_pool[i], expr_pool[j], op, target_argc);
                        if (register_expr(comb)) {
                            if (fuel.exhausted) {
                                record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
                            } else {
                                try_sublate_formation_traces(state, cfg, obs_cfg, fuel, rec);
                            }
                            return;
                        }
                        if (fuel.exhausted) {
                            record_variation_timeout(state, saved_G, saved_active_id, var_t0, eps.back().x_cur, eps.back().y_obs);
                            return;
                        }
                    }
                }
            }
        }

        // Unresolved within search space / sensory identifiability: restore G_t, keep U_t open and H_t/W_t monotone!
        state.G = saved_G;
        state.active_value_organ_id = saved_active_id;
        uint64_t spent = std::max<uint64_t>(1ULL, state.W.vm_ticks - var_t0);
        state.H.push_back(CellHistoryEvent{
            state.H.size(), "VariationUnresolved", "InsufficientObservation", "InsufficientProbes",
            eps.back().x_cur, false, 0, eps.back().y_obs, 0u, 0u, false, spent, 0u, ""});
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
            x_cur, false, 0, y_obs, 0u, 0u, false, spent, 0u, ""});
    }

    // -----------------------------------------------------------------------
    // Same Sublation Law Applied to P_t.formation_traces:
    // Anti-unifies pairs of concrete formation traces via innate AntiUnifyRaw
    // and commits to G_t ONLY if closed, replay-verified, and net work-saving.
    // -----------------------------------------------------------------------
    static void try_sublate_formation_traces(
        SingleCellState& state,
        const SingleCellConfig& cfg,
        const ObservationShellConfig& obs_cfg,
        FuelStack& fuel,
        StepExecutionReceipt& rec) {
        if (state.P.formation_traces.size() < 2u || fuel.min_remaining() < 200ULL) return;
        const size_t n_tr = state.P.formation_traces.size();
        const auto& tr_last = state.P.formation_traces[n_tr - 1u];

        for (size_t i = 0; i + 1u < n_tr; ++i) {
            const auto& tr_prev = state.P.formation_traces[i];
            for (int pass = 0; pass < 2; ++pass) {
                for (const auto& cp_a : tr_prev.trace_constructor_progs) {
                    for (const auto& cp_b : tr_last.trace_constructor_progs) {
                        bool same_sz = (cp_a.nodes.size() == cp_b.nodes.size());
                        if ((pass == 0) != same_sz) continue;
                        if (pass == 0) {
                            bool head_match = true;
                            for (size_t ni = 0; ni < cp_a.nodes.size(); ++ni) {
                                if (cp_a.nodes[ni].op != cp_b.nodes[ni].op ||
                                    cp_a.nodes[ni].subop != cp_b.nodes[ni].subop) {
                                    head_match = false;
                                    break;
                                }
                            }
                            if (!head_match) continue;
                        }
                        if (fuel.exhausted || fuel.min_remaining() < 64ULL) return;
                        MetaHandleArena au_arena;
                    int32_t ha = au_arena.alloc_prog(cp_a);
                    int32_t hb = au_arena.alloc_prog(cp_b);
                    auto au = au_arena.anti_unify_raw(ha, hb, fuel, state.W);
                    if (!au.ok) continue;
                    const ProgObj* cand_ptr = au_arena.get(au.schema_handle);
                    if (!cand_ptr) continue;

                    ProgObj cand_method = *cand_ptr;
                    std::string verr;
                    // Reject if AntiUnifyRaw left unbound pattern holes (Var >= param_argc=4)
                    if (!validate_prog_obj(cand_method, &fuel, &state.W, &verr)) continue;

                    std::string msha = canonical_prog_sha256(cand_method);
                    bool already_in_G = false;
                    for (const auto& g : state.G) {
                        if (g.ast_sha256 == msha) { already_in_G = true; break; }
                    }
                    if (already_in_G) continue;

                    // Endogenous replay verification on BOTH historical formation traces
                    auto active_slots = collect_active_organ_slots(state.G);
                    uint64_t replay_ticks = 0;
                    bool both_reconstructed = true;
                    for (const FormationTraceEpisode* tr : {&tr_prev, &tr_last}) {
                        MetaHandleArena rep_ar;
                        uint64_t rt0 = state.W.vm_ticks;
                        auto mr = eval_prog_obj(
                            cand_method,
                            {MetaValue::make_scalar(tr->x0), MetaValue::make_scalar(tr->y0),
                             MetaValue::make_scalar(tr->x1), MetaValue::make_scalar(tr->y1)},
                            {}, {}, rep_ar, fuel, state.W, {}, 0, false,
                            &active_slots, obs_cfg.enable_lineage_tracking, cfg.call_policy);
                        replay_ticks += (state.W.vm_ticks - rt0);
                        if (mr.status != fn_shared::ExecStatus::Ok || mr.val.kind != MetaValKind::AstHandle) {
                            both_reconstructed = false;
                            break;
                        }
                        const ProgObj* built = rep_ar.get(mr.val.ast_handle);
                        if (!built) { both_reconstructed = false; break; }
                        auto r0 = eval_prog_obj(*built, {MetaValue::make_scalar(tr->x0)}, {}, {}, rep_ar, fuel, state.W);
                        auto r1 = eval_prog_obj(*built, {MetaValue::make_scalar(tr->x1)}, {}, {}, rep_ar, fuel, state.W);
                        if (r0.status != fn_shared::ExecStatus::Ok || r1.status != fn_shared::ExecStatus::Ok ||
                            static_cast<int64_t>(r0.val.scalar.lanes[0]) != tr->y0 ||
                            static_cast<int64_t>(r1.val.scalar.lanes[0]) != tr->y1) {
                            both_reconstructed = false;
                            break;
                        }
                    }
                    if (!both_reconstructed) continue;

                    uint64_t raw_sum = tr_prev.discovery_ticks_spent + tr_last.discovery_ticks_spent;
                    uint64_t method_cost = replay_ticks + (compute_prog_kraft_bits(cand_method) / 32ULL);
                    if (method_cost < raw_sum) {
                        std::vector<ProgOrganSlot> check_slots = active_slots;
                        uint32_t new_mid = state.next_organ_id++;
                        check_slots.push_back(ProgOrganSlot{new_mid, cand_method});
                        if (!verify_organ_call_graph(check_slots, cfg.call_policy, &verr)) {
                            --state.next_organ_id;
                            continue;
                        }

                        PersistentStructureEntry me;
                        me.organ_id = new_mid;
                        me.prog = cand_method;
                        me.ast_sha256 = msha;
                        me.kraft_bits = compute_prog_kraft_bits(cand_method);
                        me.birth_step = rec.step_index;
                        me.active = true;
                        me.pos_pole = 2u;
                        state.G.push_back(me);
                        rec.committed_method_organ_id = new_mid;
                        state.H.push_back(CellHistoryEvent{
                            state.H.size(), "TraceMethodSublated", "VerifiedMatch", "Ok",
                            tr_last.x1, true, tr_last.y1, tr_last.y1,
                            1u, 0u, false, std::max<uint64_t>(1ULL, replay_ticks), new_mid, msha});
                        return;
                    }
                }
            }
            }
        }
    }
};

// ============================================================================
// External Observer Utilities ONLY (Strictly Separated from SingleCellEngine)
// Constraint 5: Level 0..4 is post-hoc external description, NEVER kernel logic!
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
    if (altered_next_method_pre_rank_stream_vs_sham) {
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
    if (has_higher || !state.P.formation_traces.empty()) {
        return has_higher ? PostHocObservedLevel::Level2_TraceOrCandidateMethodOnly
                          : (has_first ? PostHocObservedLevel::Level1_FirstOrderStructure
                                       : PostHocObservedLevel::Level0_PerceptualOnly);
    }
    if (has_first) return PostHocObservedLevel::Level1_FirstOrderStructure;
    return PostHocObservedLevel::Level0_PerceptualOnly;
}

} // namespace single_cell_observer

} // namespace fn_exp4
