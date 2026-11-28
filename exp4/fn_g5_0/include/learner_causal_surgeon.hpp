#pragma once

#include "exp4_cow_and_whitebox.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <set>
#include <string>
#include <vector>

namespace fn_exp4 {

enum class SurgicalStateId : uint8_t {
    S_00_Ancestor      = 0, // (empty, empty, w0)
    S_10_ParamsOnly    = 1, // (empty, empty, w_M5)
    S_01_FlatOrgans    = 2, // (O_M5, severed, w0)
    S_01_StructAndTopo = 3, // (O_M5, E_M5, w0)
    S_11_FullEvolved   = 4, // (O_M5, E_M5, w_M5)
};

struct SurgicalEvalMetric {
    double solve_rate{0.0};
    double mean_d_b{0.0};
    uint32_t solved_count{0};
    uint32_t total_tasks{0};
};

// Pre-unseal 4-key deterministic ranking rule (P1-06):
//  1) higher accum_net_saved_ticks
//  2) lower kraft_bits
//  3) earlier birth_epoch
//  4) smaller ast_sha256 lex -> smaller organ_id
inline std::vector<uint32_t> select_pre_unseal_surgical_targets(
    const std::vector<Exp4LearnerRecord>& learners) {
    std::vector<const Exp4LearnerRecord*> active;
    for (const auto& l : learners) {
        if (l.active) active.push_back(&l);
    }
    std::sort(active.begin(), active.end(), [](const Exp4LearnerRecord* a, const Exp4LearnerRecord* b) {
        if (a->accum_net_saved_ticks != b->accum_net_saved_ticks)
            return a->accum_net_saved_ticks > b->accum_net_saved_ticks;
        if (a->kraft_bits != b->kraft_bits)
            return a->kraft_bits < b->kraft_bits;
        if (a->birth_epoch != b->birth_epoch)
            return a->birth_epoch < b->birth_epoch;
        if (a->ast_sha256 != b->ast_sha256)
            return a->ast_sha256 < b->ast_sha256;
        return a->organ_id < b->organ_id;
    });
    std::vector<uint32_t> ids;
    for (const auto* l : active) ids.push_back(l->organ_id);
    return ids;
}

// Compute transitive closure of downstream hard dependents if organ_ids are removed
inline std::set<uint32_t> compute_dependency_closure(
    const std::set<uint32_t>& knocked_out,
    const std::vector<fn_shared::LearnerTopologyEdge>& edges) {
    std::set<uint32_t> cl = knocked_out;
    bool changed = true;
    while (changed) {
        changed = false;
        for (const auto& e : edges) {
            if (cl.count(e.from_organ_id) && !cl.count(e.to_organ_id)) {
                cl.insert(e.to_organ_id);
                changed = true;
            }
        }
    }
    return cl;
}

// Clean Transplant Static Firewall: verifies the transplant bundle contains ZERO K-organs!
struct CleanTransplantPackage {
    std::vector<ProgObj> learner_organs_only{};
    uint32_t k_organs_carried{0};
    bool zero_k_verified{false};
};

inline CleanTransplantPackage build_clean_transplant_to_s03(
    uint32_t target_organ_id,
    const std::vector<Exp4LearnerRecord>& m5_learners,
    const std::vector<fn_shared::OrganPayload>& attempted_k_leak = {}) {
    CleanTransplantPackage pkg;
    pkg.k_organs_carried = static_cast<uint32_t>(attempted_k_leak.size());
    if (pkg.k_organs_carried > 0u) {
        pkg.zero_k_verified = false;
        return pkg;
    }
    std::set<uint32_t> needed{target_organ_id};
    bool added = true;
    while (added) {
        added = false;
        for (const auto& l : m5_learners) {
            if (needed.count(l.organ_id)) {
                for (uint32_t p : l.parent_learner_ids) {
                    if (!needed.count(p)) {
                        needed.insert(p);
                        added = true;
                    }
                }
            }
        }
    }
    for (const auto& l : m5_learners) {
        if (needed.count(l.organ_id) && l.ast.header.prog_kind == ProgKind::LearnerProg) {
            pkg.learner_organs_only.push_back(l.ast);
        }
    }
    pkg.zero_k_verified = (pkg.k_organs_carried == 0u);
    return pkg;
}

// Construct compute-matched Sham LearnerOrgan burning `target_ticks` without changing search order or pruning
inline ProgObj make_compute_matched_sham_organ(uint32_t loop_iters) {
    ProgObj sham;
    sham.header.prog_kind = ProgKind::LearnerProg;
    sham.header.in_port_mask = kInFrontierStats;
    sham.header.out_port_kind = OutPortKind::PruneDecision; // returns constant 1 (no prune)
    sham.header.param_argc = 8;

    MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 1;
    int32_t il0 = sham.add_node(l0);
    MetaNode lhi; lhi.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lhi.imm_i64 = static_cast<int64_t>(loop_iters);
    int32_t ilhi = sham.add_node(lhi);
    MetaNode linit; linit.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); linit.imm_i64 = 1;
    int32_t iinit = sham.add_node(linit);
    MetaNode vbody; vbody.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vbody.subop = 3; // returns acc
    int32_t ibody = sham.add_node(vbody);
    MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange); fr.bound_slot = 2;
    fr.ch = {il0, ilhi, iinit, ibody};
    sham.header.root_idx = sham.add_node(fr);
    return sham;
}

class LearnerCausalSurgeon {
public:
    static SurgicalEvalMetric eval_tasks_under_state(
        SurgicalStateId sid,
        const std::vector<RefereeTaskInstance>& tasks,
        const std::vector<Exp4LearnerRecord>& learners,
        const std::vector<fn_shared::LearnerTopologyEdge>& edges,
        const std::set<uint32_t>& knocked_out_ids,
        const std::vector<fn_shared::OrganPayload>& frozen_k0,
        uint64_t b_ticks = kDefaultBTaskTicks) {
        std::vector<ProgObj> active;
        if (sid != SurgicalStateId::S_00_Ancestor && sid != SurgicalStateId::S_10_ParamsOnly) {
            std::set<uint32_t> drop = (sid == SurgicalStateId::S_01_FlatOrgans)
                                          ? knocked_out_ids
                                          : compute_dependency_closure(knocked_out_ids, edges);
            for (const auto& l : learners) {
                if (l.active && !drop.count(l.organ_id)) {
                    active.push_back(l.ast);
                }
            }
        }
        uint32_t solved = 0;
        uint64_t sum_db = 0;
        for (const auto& t : tasks) {
            auto r = evaluate_task_with_learners(t, active, frozen_k0, b_ticks, kDefaultBTaskProbes, 128u);
            if (r.solved) ++solved;
            sum_db += r.d_b_cost;
        }
        SurgicalEvalMetric m;
        m.total_tasks = static_cast<uint32_t>(tasks.size());
        m.solved_count = solved;
        m.solve_rate = m.total_tasks ? (static_cast<double>(solved) / m.total_tasks) : 0.0;
        m.mean_d_b = m.total_tasks ? (static_cast<double>(sum_db) / m.total_tasks) : static_cast<double>(b_ticks);
        return m;
    }

    // P1-07: L4-Causal Parent Ablation over 16 sub-streams per seed, aggregated strictly to 1 seed-level scalar!
    struct ParentAblationSeedResult {
        double intact_success_rate{0.0};
        double ablated_success_rate{0.0};
        double sham_success_rate{0.0};
        double seed_delta_vs_ablated{0.0};
        double seed_delta_vs_sham{0.0};
    };

    static ParentAblationSeedResult run_16stream_parent_ablation_for_seed(
        uint64_t seed,
        uint32_t birth_window,
        const Exp4LearnerRecord& parent_l3,
        const std::vector<RefereeTaskInstance>& window_tasks_20,
        const std::vector<fn_shared::OrganPayload>& k_organs) {
        ParentAblationSeedResult res;
        uint32_t intact_ok = 0, ablated_ok = 0, sham_ok = 0;
        ProgObj sham_parent = make_compute_matched_sham_organ(4u);

        for (uint32_t stream = 0; stream < 16u; ++stream) {
            uint64_t sub_seed = seed ^ (static_cast<uint64_t>(stream + 1u) * 0xBF58476D1CE4E5B9ULL);
            auto run_one = [&](const std::vector<Exp4LearnerRecord>& init_l) -> bool {
                std::vector<Exp4LearnerRecord> loc = init_l;
                std::vector<fn_shared::LearnerTopologyEdge> edges;
                std::vector<MetaGraveyardEntry> gy;
                WindowReplayReferee ref;
                Phi0MetaEvolver ev;
                auto wr = ev.run_window(birth_window, sub_seed, window_tasks_20, loc, edges, k_organs, gy, ref,
                                        kDefaultBAuxTicks, kDefaultBAuxCpuSec, birth_window, 1LL, 0LL);
                return wr.commits_accepted > 0u;
            };
            // 1. Intact parent L3
            if (run_one({parent_l3})) ++intact_ok;
            // 2. Parent ablated (O_0 = empty)
            if (run_one({})) ++ablated_ok;
            // 3. Compute-matched Sham parent
            Exp4LearnerRecord sham_rec = parent_l3;
            sham_rec.ast = sham_parent;
            sham_rec.ast_sha256 = canonical_prog_sha256(sham_parent);
            sham_rec.behavioral_fp_sha256 = compute_32trace_behavioral_fp(sham_parent);
            if (run_one({sham_rec})) ++sham_ok;
        }
        res.intact_success_rate = static_cast<double>(intact_ok) / 16.0;
        res.ablated_success_rate = static_cast<double>(ablated_ok) / 16.0;
        res.sham_success_rate = static_cast<double>(sham_ok) / 16.0;
        res.seed_delta_vs_ablated = res.intact_success_rate - res.ablated_success_rate;
        res.seed_delta_vs_sham = res.intact_success_rate - res.sham_success_rate;
        return res;
    }
};

} // namespace fn_exp4
