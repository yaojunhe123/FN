#pragma once

#include "exp4_cow_and_whitebox.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <set>
#include <string>
#include <vector>

namespace fn_exp4 {

enum class SurgicalStateId : uint8_t {
    S_00_Ancestor      = 0, // (empty, empty, w0)
    S_10_ParamsOnly    = 1, // (empty, empty, w_M5)
    S_01_FlatOrgans    = 2, // (O_M5, severed_edges -> NullMetaVal on DownstreamBus, w0)
    S_01_StructAndTopo = 3, // (O_M5, E_M5 active routing, w0)
    S_11_FullEvolved   = 4, // (O_M5, E_M5 active routing, w_M5)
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

inline ProgObj make_compute_matched_sham_organ(uint32_t loop_iters) {
    ProgObj sham;
    sham.header.prog_kind = ProgKind::LearnerProg;
    sham.header.in_port_mask = kInFrontierStats;
    sham.header.out_port_kind = OutPortKind::PruneDecision; // Always returns 1 (no prune, pure fuel burn)
    sham.header.param_argc = 8;

    MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 1;
    int32_t il0 = sham.add_node(l0);
    MetaNode lhi; lhi.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lhi.imm_i64 = static_cast<int64_t>(loop_iters);
    int32_t ilhi = sham.add_node(lhi);
    MetaNode linit; linit.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); linit.imm_i64 = 1;
    int32_t iinit = sham.add_node(linit);
    MetaNode vbody; vbody.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vbody.subop = 3; // returns acc
    int32_t ibody = sham.add_node(vbody);
    MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange);
    fr.subop = 2; // idx slot=2, acc slot=3 matching shared_kernel
    fr.ch = {il0, ilhi, iinit, ibody};
    sham.header.root_idx = sham.add_node(fr);
    return sham;
}

class LearnerCausalSurgeon {
public:
    static MechanismExecView build_mechanism_for_state(
        SurgicalStateId sid,
        const std::vector<Exp4LearnerRecord>& learners,
        const std::vector<fn_shared::LearnerTopologyEdge>& edges,
        const std::set<uint32_t>& knocked_out_ids,
        const std::vector<fn_shared::OrganPayload>& frozen_k0,
        const std::array<uint16_t, 15>& w_m5,
        const std::array<uint16_t, 15>& w_0 = uniform_s03_op_weights()) {
        MechanismExecView mech;
        mech.k_organs = frozen_k0;
        mech.op_prior_weights = (sid == SurgicalStateId::S_10_ParamsOnly || sid == SurgicalStateId::S_11_FullEvolved)
                                    ? w_m5
                                    : w_0;
        mech.enable_nonuniform_weights = (sid == SurgicalStateId::S_10_ParamsOnly || sid == SurgicalStateId::S_11_FullEvolved);

        if (sid == SurgicalStateId::S_00_Ancestor || sid == SurgicalStateId::S_10_ParamsOnly) {
            mech.enable_topology_routing = false;
            return mech;
        }

        const bool use_edges = (sid == SurgicalStateId::S_01_StructAndTopo || sid == SurgicalStateId::S_11_FullEvolved);
        mech.enable_topology_routing = use_edges;
        std::set<uint32_t> drop = use_edges
                                      ? compute_dependency_closure(knocked_out_ids, edges)
                                      : knocked_out_ids;

        for (const auto& l : learners) {
            if (l.active && !drop.count(l.organ_id)) {
                mech.active_learners.push_back(l.ast);
            }
        }
        if (use_edges) {
            for (const auto& e : edges) {
                if (!drop.count(e.from_organ_id) && !drop.count(e.to_organ_id)) {
                    mech.topology_edges.push_back(e);
                }
            }
        }
        return mech;
    }

    static SurgicalEvalMetric eval_tasks_under_state(
        SurgicalStateId sid,
        const std::vector<RefereeTaskInstance>& tasks,
        const std::vector<Exp4LearnerRecord>& learners,
        const std::vector<fn_shared::LearnerTopologyEdge>& edges,
        const std::set<uint32_t>& knocked_out_ids,
        const std::vector<fn_shared::OrganPayload>& frozen_k0,
        const std::array<uint16_t, 15>& w_m5 = uniform_s03_op_weights(),
        uint64_t b_ticks = kDefaultBTaskTicks) {
        MechanismExecView mech = build_mechanism_for_state(
            sid, learners, edges, knocked_out_ids, frozen_k0, w_m5, uniform_s03_op_weights());

        uint32_t solved = 0;
        uint64_t sum_db = 0;
        for (const auto& t : tasks) {
            auto r = evaluate_task_with_mechanism(t, mech, b_ticks, kDefaultBTaskProbes);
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

    // P1-06 / P1-07: True isolated C0 Worker 16-stream Parent Ablation with >= 80% child functional threshold!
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
        const fs::path& worker_elf_path,
        const Exp4LearnerRecord& parent_l3,
        const std::vector<RefereeTaskInstance>& window_tasks_20,
        const std::vector<fn_shared::OrganPayload>& k_organs,
        int64_t ref_child_delta_j_ticks = 1LL,
        double min_equiv_ratio = 0.80) {
        ParentAblationSeedResult res;
        uint32_t intact_ok = 0, ablated_ok = 0, sham_ok = 0;
        ProgObj sham_parent = make_compute_matched_sham_organ(4u);

        std::vector<TaskPracticeTrace> traces_20;
        traces_20.reserve(window_tasks_20.size());
        for (const auto& t : window_tasks_20) {
            TaskPracticeTrace pt;
            pt.task_uid = t.task_uid;
            pt.observed_io = t.train_samples;
            traces_20.push_back(std::move(pt));
        }

        auto child_passes_80pct_threshold = [&](const Phi0MetaEvolver::WindowEvoReport& wr,
                                                const std::vector<Exp4LearnerRecord>& post_learners) -> bool {
            if (wr.commits_accepted == 0u) return false;
            int64_t req = static_cast<int64_t>(std::floor(
                min_equiv_ratio * static_cast<double>(std::max<int64_t>(1LL, ref_child_delta_j_ticks))));
            for (uint32_t nid : wr.newly_committed_ids) {
                for (const auto& lr : post_learners) {
                    if (lr.organ_id == nid && lr.accum_net_saved_ticks >= req) return true;
                }
            }
            return false;
        };

        for (uint32_t stream = 0; stream < 16u; ++stream) {
            uint64_t sub_seed = seed ^ (static_cast<uint64_t>(stream + 1u) * 0xBF58476D1CE4E5B9ULL);
            auto run_one = [&](const std::vector<Exp4LearnerRecord>& init_l) -> bool {
                std::vector<Exp4LearnerRecord> loc = init_l;
                std::vector<fn_shared::LearnerTopologyEdge> edges;
                std::vector<MetaGraveyardEntry> gy;
                WindowReplayReferee ref;
                Phi0MetaEvolver ev;
                MechanismExecView m;
                m.k_organs = k_organs;
                m.enable_topology_routing = true;
                for (const auto& lr : loc) if (lr.active) m.active_learners.push_back(lr.ast);
                std::string fsha = fn_shared::sha256_text_hex(
                    "parent_ablation|" + std::to_string(sub_seed) + "|" + std::to_string(loc.size()));
                auto wr = ev.run_window_isolated_via_c0(
                    birth_window, sub_seed, worker_elf_path, window_tasks_20, traces_20, m, fsha,
                    loc, edges, gy, ref, kDefaultBAuxTicks, kDefaultBAuxCpuSec, birth_window);
                return child_passes_80pct_threshold(wr, loc);
            };
            if (run_one({parent_l3})) ++intact_ok;
            if (run_one({})) ++ablated_ok;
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
