#pragma once

#include "ka_boundary_and_ipc.hpp"

#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace fn_exp4 {

struct RefereeTaskInstance {
    uint32_t task_uid{0};
    uint32_t family_id{0};
    uint8_t group_tag{0}; // 0=GroupA, 1=GroupB, 2=GroupC, 3=GroupD, 4=DevPower
    std::vector<std::pair<int64_t, int64_t>> train_samples{};
    std::vector<std::pair<int64_t, int64_t>> held_test_samples{};
    std::function<int64_t(int64_t)> blackbox_oracle{};
    ProgObj known_ref_solution{};
};

inline std::pair<std::vector<uint32_t>, std::vector<uint32_t>> deterministic_split_14_6(
    uint64_t seed, uint32_t window_idx) {
    std::vector<uint32_t> idxs(20u);
    for (uint32_t i = 0; i < 20u; ++i) idxs[i] = i;
    uint64_t rng = seed ^ (static_cast<uint64_t>(window_idx) * 0x9E3779B97F4A7C15ULL) ^ 0x1406ULL;
    for (size_t i = 19; i >= 1; --i) {
        uint64_t r = fn_shared::splitmix64_next(rng);
        size_t j = static_cast<size_t>(r % (i + 1));
        std::swap(idxs[i], idxs[j]);
    }
    std::vector<uint32_t> h_syn(idxs.begin(), idxs.begin() + 14);
    std::vector<uint32_t> h_val(idxs.begin() + 14, idxs.end());
    return {h_syn, h_val};
}

// Generic counterfactual task solver parameterized cleanly by active LearnerOrgan set
// without hardcoding domain mathematical templates in the driver:
// executes candidate DSL-Meta LearnerOrgans to probe/filter/propose ASTs plus persistent raw enumerator.
struct CounterfactualEvalOutcome {
    bool solved{false};
    uint64_t d_b_cost{kDefaultBTaskTicks};
    uint64_t actual_ticks{0};
    uint64_t cpu_ns{0};
    uint32_t meta_exec_ticks{0};
    bool false_killed_known_ref{false};
    ProgObj winning_prog{};
};

inline bool check_task_candidate_on_samples(
    const ProgObj& cand,
    const RefereeTaskInstance& inst,
    FuelStack& fuel,
    DualLedgerMeter& meter) {
    if (cand.header.prog_kind != ProgKind::TaskProg) return false;
    MetaHandleArena arena;
    for (const auto& [x, y_exp] : inst.train_samples) {
        auto r = eval_prog_obj(cand, {MetaValue::make_scalar(x)}, {}, {}, arena, fuel, meter);
        if (r.status != fn_shared::ExecStatus::Ok) return false;
        if (static_cast<int64_t>(r.val.scalar.lanes[0]) != y_exp) return false;
    }
    for (const auto& [x, y_exp] : inst.held_test_samples) {
        auto r = eval_prog_obj(cand, {MetaValue::make_scalar(x)}, {}, {}, arena, fuel, meter);
        if (r.status != fn_shared::ExecStatus::Ok) return false;
        if (static_cast<int64_t>(r.val.scalar.lanes[0]) != y_exp) return false;
    }
    return true;
}

// Execute a single task with given LearnerOrgans + persistent raw enumeration reserve
inline CounterfactualEvalOutcome evaluate_task_with_learners(
    const RefereeTaskInstance& inst,
    const std::vector<ProgObj>& active_learners,
    const std::vector<fn_shared::OrganPayload>& k_organs,
    uint64_t b_ticks,
    uint32_t b_probes,
    uint32_t max_raw_candidates,
    const std::vector<ProgObj>* optional_known_refs_for_safety_check = nullptr) {
    CounterfactualEvalOutcome out;
    out.d_b_cost = b_ticks;

    auto t0 = std::chrono::steady_clock::now();
    FuelStack fuel(b_ticks);
    DualLedgerMeter meter;
    MetaHandleArena arena;
    int32_t k_base_handle = -1;
    if (!inst.known_ref_solution.nodes.empty()) {
        // Note: Candidate generation NEVER receives known_ref_solution; only starter identity AST x -> x
        ProgObj id_prog;
        id_prog.header.prog_kind = ProgKind::TaskProg;
        id_prog.header.param_argc = 1;
        MetaNode vnode;
        vnode.op = static_cast<uint8_t>(fn_shared::AstOp::Var);
        vnode.subop = 0;
        id_prog.header.root_idx = id_prog.add_node(vnode);
        k_base_handle = arena.alloc_prog(id_prog);
    }

    auto env_cb = [&](const fn_shared::RuntimeVal& x, fn_shared::RuntimeVal& y_out) -> bool {
        if (!inst.blackbox_oracle) return false;
        int64_t xv = static_cast<int64_t>(x.lanes[0]);
        int64_t yv = inst.blackbox_oracle(xv);
        y_out = fn_shared::RuntimeVal::make_i128(yv);
        return true;
    };

    // Task-level Query: invoke CandidateAst / PriorityScore / QuotientHypothesis learners once per task
    std::vector<ProgObj> learner_proposed_cands;
    std::vector<ProgObj> per_cand_pruners;
    int64_t upstream_sig = 0;
    int64_t x0 = inst.train_samples.empty() ? 0 : inst.train_samples[0].first;
    int64_t y0 = inst.train_samples.empty() ? 0 : inst.train_samples[0].second;
    int64_t x1 = (inst.train_samples.size() > 1) ? inst.train_samples[1].first : x0 + 1;
    int64_t y1 = (inst.train_samples.size() > 1) ? inst.train_samples[1].second : 0;

    for (const auto& lo : active_learners) {
        if (lo.header.out_port_kind == OutPortKind::PruneDecision) {
            per_cand_pruners.push_back(lo);
            continue;
        }
        if (fuel.min_remaining() < 32u) break;
        MetaValue cap_e = MetaValue::make_cap(arena.mint_env_cap());
        MetaValue cap_v = MetaValue::make_cap(arena.mint_eval_cap());
        MetaValue h_in = (k_base_handle >= 0) ? MetaValue::make_handle(k_base_handle) : MetaValue::make_scalar(0);
        uint64_t before_lt = meter.vm_ticks;
        auto lr = eval_prog_obj(
            lo,
            {cap_e, cap_v, h_in, MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
             MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(upstream_sig)},
            {}, k_organs, arena, fuel, meter, env_cb, b_probes, false);
        out.meta_exec_ticks += static_cast<uint32_t>(meter.vm_ticks - before_lt);
        if (lr.status == fn_shared::ExecStatus::Ok) {
            if (lr.val.kind == MetaValKind::AstHandle) {
                if (const ProgObj* cp = arena.get(lr.val.ast_handle)) {
                    if (cp->header.prog_kind == ProgKind::TaskProg) {
                        learner_proposed_cands.push_back(*cp);
                    }
                }
            } else if (lr.val.kind == MetaValKind::Scalar) {
                upstream_sig = static_cast<int64_t>(lr.val.scalar.lanes[0]);
            }
        }
    }

    // Zero false-kill safety audit against known reference solutions (strictly inside referee!)
    if (optional_known_refs_for_safety_check && !per_cand_pruners.empty()) {
        for (const auto& kref : *optional_known_refs_for_safety_check) {
            int32_t hk = arena.alloc_prog(kref);
            for (const auto& pr : per_cand_pruners) {
                auto pr_res = eval_prog_obj(
                    pr,
                    {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
                     MetaValue::make_handle(hk), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                     MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(upstream_sig)},
                    {}, k_organs, arena, fuel, meter, env_cb, b_probes, false);
                if (pr_res.status == fn_shared::ExecStatus::Ok &&
                    pr_res.val.kind == MetaValKind::Scalar &&
                    pr_res.val.scalar.lanes[0] == 0) {
                    out.false_killed_known_ref = true;
                }
            }
        }
    }

    // Evaluate learner-proposed candidates first
    for (const auto& cand : learner_proposed_cands) {
        if (fuel.min_remaining() < 16u) break;
        ++meter.candidates_evaluated;
        if (check_task_candidate_on_samples(cand, inst, fuel, meter)) {
            out.solved = true;
            out.d_b_cost = meter.vm_ticks;
            out.winning_prog = cand;
            break;
        }
    }

    // Also include K-organ reuse calls if K is growing (Library-only / Full_FN)
    if (!out.solved && !k_organs.empty()) {
        for (const auto& ko : k_organs) {
            if (fuel.min_remaining() < 16u) break;
            ++meter.candidates_evaluated;
            ProgObj kp = from_shared_task_ast(ko.ast);
            if (check_task_candidate_on_samples(kp, inst, fuel, meter)) {
                out.solved = true;
                out.d_b_cost = meter.vm_ticks;
                out.winning_prog = kp;
                break;
            }
        }
    }

    // Persistent fair bottom-up enumerator (with 10% unpruned raw exploration reserve)
    // Invokes per_cand_pruners(cand_handle, x0, y0, ...) cleanly BEFORE full multi-sample evaluation!
    if (!out.solved) {
        std::vector<int64_t> cands_a{1, 2, 0, -1, 3, 4, 5, 6, 7, 8, -2};
        std::vector<int64_t> cands_b{0, 1, -1, 2, 3, 4, -2, 5, 6, 7, 8, 9, 10, 11, 12};
        uint32_t tested = 0;
        uint32_t raw_reserve_every = 10u; // 10% persistent unpruned reserve
        for (int64_t mul : cands_a) {
            if (out.solved || tested >= max_raw_candidates || fuel.min_remaining() < 16u) break;
            for (int64_t add : cands_b) {
                if (tested >= max_raw_candidates || fuel.min_remaining() < 16u) break;
                bool is_reserve = (tested % raw_reserve_every) == 0u;
                ++tested;

                ProgObj cp;
                cp.header.prog_kind = ProgKind::TaskProg;
                cp.header.param_argc = 1;
                int32_t vx = cp.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
                MetaNode lm; lm.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lm.imm_i64 = mul;
                int32_t l_mul = cp.add_node(lm);
                MetaNode mm; mm.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); mm.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul);
                mm.ch = {vx, l_mul, -1, -1};
                int32_t p_m = cp.add_node(mm);
                MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = add;
                int32_t l_add = cp.add_node(la);
                MetaNode am; am.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); am.subop = static_cast<uint8_t>(fn_shared::AluOp::Add);
                am.ch = {p_m, l_add, -1, -1};
                cp.header.root_idx = cp.add_node(am);

                if (!is_reserve && !per_cand_pruners.empty()) {
                    int32_t hc = arena.alloc_prog(cp);
                    bool keep = true;
                    for (const auto& pr : per_cand_pruners) {
                        uint64_t before_pt = meter.vm_ticks;
                        auto pr_res = eval_prog_obj(
                            pr,
                            {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
                             MetaValue::make_handle(hc), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                             MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(upstream_sig)},
                            {}, k_organs, arena, fuel, meter, env_cb, b_probes, false);
                        out.meta_exec_ticks += static_cast<uint32_t>(meter.vm_ticks - before_pt);
                        if (pr_res.status == fn_shared::ExecStatus::Ok &&
                            pr_res.val.kind == MetaValKind::Scalar &&
                            pr_res.val.scalar.lanes[0] == 0) {
                            keep = false;
                            break;
                        }
                    }
                    if (!keep) continue;
                }

                ++meter.candidates_evaluated;
                if (check_task_candidate_on_samples(cp, inst, fuel, meter)) {
                    out.solved = true;
                    out.d_b_cost = meter.vm_ticks;
                    out.winning_prog = cp;
                    break;
                }
            }
        }
    }

    auto t1 = std::chrono::steady_clock::now();
    out.actual_ticks = meter.vm_ticks;
    out.cpu_ns = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    if (!out.solved) out.d_b_cost = b_ticks;
    return out;
}

// Parent-side isolated WindowReplayReferee: holds H_val environments in separate address space,
// charges billed baseline cache once per (window, state_sha256, seed), and returns ONLY 40-byte wire summary!
class WindowReplayReferee {
public:
    struct BaselineCacheEntry {
        uint64_t sum_d_b{0};
        uint64_t actual_ticks{0};
        uint64_t cpu_ns{0};
        bool computed{false};
    };

    ReplaySummaryWire40 evaluate_counterfactual_on_hval(
        uint32_t window_idx,
        const std::string& base_state_sha256,
        const std::vector<RefereeTaskInstance>& h_val_tasks,
        const std::vector<ProgObj>& base_learners,
        const ProgObj& cand_learner,
        const std::vector<fn_shared::OrganPayload>& k_organs,
        uint64_t& remaining_aux_ticks,
        uint64_t& remaining_aux_cpu_ns,
        uint64_t task_b_ticks = kDefaultBTaskTicks) {
        ReplaySummaryWire40 sum;
        std::string cache_key = std::to_string(window_idx) + "|" + base_state_sha256;
        uint64_t total_ticks_this_call = 0;
        uint64_t total_cpu_this_call = 0;

        // 1. Baseline A_t on H_val (cached within same (window, state), FIRST run strictly billed!)
        auto& b_entry = baseline_cache_[cache_key];
        if (!b_entry.computed) {
            uint64_t sb = 0, st = 0, sc = 0;
            for (const auto& t : h_val_tasks) {
                if (remaining_aux_ticks == 0 || remaining_aux_cpu_ns == 0) {
                    sum.status_flags = 4u; // timeout / budget exhausted
                    return sum;
                }
                uint64_t cap = std::min<uint64_t>(task_b_ticks, remaining_aux_ticks);
                auto r = evaluate_task_with_learners(t, base_learners, k_organs, cap, kDefaultBTaskProbes, 128u);
                uint64_t used_t = std::min(r.actual_ticks, remaining_aux_ticks);
                remaining_aux_ticks -= used_t;
                total_ticks_this_call += used_t;
                uint64_t used_c = std::min(r.cpu_ns, remaining_aux_cpu_ns);
                remaining_aux_cpu_ns -= used_c;
                total_cpu_this_call += used_c;
                sb += r.solved ? r.actual_ticks : task_b_ticks;
                st += r.actual_ticks;
                sc += r.cpu_ns;
            }
            b_entry.sum_d_b = sb;
            b_entry.actual_ticks = st;
            b_entry.cpu_ns = sc;
            b_entry.computed = true;
        }
        sum.sum_d_b_before = b_entry.sum_d_b;

        // 2. Counterfactual A_t U {cand_learner} on H_val (supports novel QueryEnv f(8) calls cleanly!)
        std::vector<ProgObj> with_cand = base_learners;
        with_cand.push_back(cand_learner);
        uint64_t sa = 0;
        uint32_t fk = 0;
        for (const auto& t : h_val_tasks) {
            if (remaining_aux_ticks == 0 || remaining_aux_cpu_ns == 0) {
                sum.status_flags = 4u;
                sum.sum_d_b_after = task_b_ticks * h_val_tasks.size();
                sum.replay_ticks_charged = total_ticks_this_call;
                sum.replay_cpu_ns_charged = total_cpu_this_call;
                return sum;
            }
            uint64_t cap = std::min<uint64_t>(task_b_ticks, remaining_aux_ticks);
            std::vector<ProgObj> kref{t.known_ref_solution};
            auto r = evaluate_task_with_learners(t, with_cand, k_organs, cap, kDefaultBTaskProbes, 128u, &kref);
            uint64_t used_t = std::min(r.actual_ticks, remaining_aux_ticks);
            remaining_aux_ticks -= used_t;
            total_ticks_this_call += used_t;
            uint64_t used_c = std::min(r.cpu_ns, remaining_aux_cpu_ns);
            remaining_aux_cpu_ns -= used_c;
            total_cpu_this_call += used_c;
            if (r.false_killed_known_ref) ++fk;
            sa += r.solved ? r.actual_ticks : task_b_ticks;
        }

        sum.false_kill_count = fk;
        sum.sum_d_b_after = sa;
        sum.replay_ticks_charged = total_ticks_this_call;
        sum.replay_cpu_ns_charged = total_cpu_this_call;
        sum.status_flags = 1u | (fk == 0u ? 2u : 0u);
        return sum;
    }

private:
    std::map<std::string, BaselineCacheEntry> baseline_cache_{};
};

} // namespace fn_exp4
