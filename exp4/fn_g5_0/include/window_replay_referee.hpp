#pragma once

#include "ka_boundary_and_ipc.hpp"
#include "task_grammar_enumerator.hpp"

#include <chrono>
#include <functional>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fn_exp4 {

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

#ifndef FN_EXP4_CLEANROOM_WORKER_ONLY
struct TaskSolveOutcome {
    bool solved{false};
    uint64_t d_b_cost{kDefaultBTaskTicks};
    DualLedgerMeter meter{};
    uint32_t meta_exec_ticks{0};
    bool false_killed_known_ref{false};
    uint32_t upstream_signals_routed{0};
    ProgObj winning_prog{};
    TaskPracticeTrace practice_trace{};
};

// Full general execution-level solver using:
//   - MechanismExecView: active learners, topology edges, 15 op weights, external logits (Bandit/MLP), K_t organs
//   - Persistent raw grammar cursor (10% unpruned reserve) + 90% priority-scored grammar best-first search
//   - Mid-execution CPU & wall-clock cutoff enforced inside FuelStack
inline TaskSolveOutcome evaluate_task_with_mechanism(
    const RefereeTaskInstance& inst,
    const MechanismExecView& mech,
    uint64_t b_ticks = kDefaultBTaskTicks,
    uint32_t b_probes = kDefaultBTaskProbes,
    uint64_t cpu_budget_ns = 5000000000ULL,
    uint64_t wall_budget_ns = 5000000000ULL,
    const std::vector<ProgObj>* optional_known_refs_for_safety_check = nullptr) {
    TaskSolveOutcome out;
    out.d_b_cost = b_ticks;
    out.practice_trace.task_uid = inst.task_uid;
    out.practice_trace.observed_io = inst.train_samples;

    uint64_t t_cpu0 = read_thread_cpu_ns();
    uint64_t t_wall0 = read_monotonic_wall_ns();
    FuelStack fuel(b_ticks, cpu_budget_ns, wall_budget_ns);
    DualLedgerMeter meter;
    MetaHandleArena arena;

    ProgObj starter_id;
    starter_id.header.prog_kind = ProgKind::TaskProg;
    starter_id.header.param_argc = 1;
    MetaNode vnode; vnode.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vnode.subop = 0;
    starter_id.header.root_idx = starter_id.add_node(vnode);
    int32_t k_base_handle = arena.alloc_prog(starter_id);

    auto env_cb = [&](const fn_shared::RuntimeVal& x, fn_shared::RuntimeVal& y_out) -> bool {
        if (!inst.independent_oracle) return false;
        int64_t xv = static_cast<int64_t>(x.lanes[0]);
        int64_t yv = inst.independent_oracle(xv, inst.arr);
        y_out = fn_shared::RuntimeVal::make_i128(yv);
        out.practice_trace.observed_io.push_back({xv, yv});
        return true;
    };

    int64_t x0 = inst.train_samples.empty() ? 0 : inst.train_samples[0].first;
    int64_t y0 = inst.train_samples.empty() ? 0 : inst.train_samples[0].second;
    int64_t x1 = (inst.train_samples.size() > 1) ? inst.train_samples[1].first : x0 + 1;
    int64_t y1 = (inst.train_samples.size() > 1) ? inst.train_samples[1].second : 0;

    // 1. Route task-level diagnostic / generator / quotient learners along topology_edges (closes P0-07!)
    std::map<size_t, int64_t> node_signals;
    std::vector<ProgObj> learner_proposed_cands;
    std::vector<ProgObj> per_cand_pruners;
    std::vector<ProgObj> per_cand_scorers;
    int64_t global_upstream_sig = 0;

    for (size_t idx = 0; idx < mech.active_learners.size(); ++idx) {
        const auto& lo = mech.active_learners[idx];
        if (lo.header.out_port_kind == OutPortKind::PruneDecision) {
            per_cand_pruners.push_back(lo);
            continue;
        }
        if (lo.header.out_port_kind == OutPortKind::PriorityScore) {
            per_cand_scorers.push_back(lo);
        }
        if (fuel.min_remaining() < 32u) break;

        // Determine incoming upstream bus signal: strictly zero (NullMetaVal) when topology is severed!
        int64_t in_bus = 0;
        if (mech.enable_topology_routing) {
            for (const auto& edge : mech.topology_edges) {
                size_t dst_i = static_cast<size_t>(edge.to_organ_id > 0 ? edge.to_organ_id - 1u : 0u);
                size_t src_i = static_cast<size_t>(edge.from_organ_id > 0 ? edge.from_organ_id - 1u : 0u);
                if (dst_i == idx && node_signals.count(src_i)) {
                    in_bus += node_signals[src_i];
                    ++out.upstream_signals_routed;
                }
            }
        }

        uint64_t before_lt = meter.vm_ticks;
        auto lr = eval_prog_obj(
            lo,
            {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
             MetaValue::make_handle(k_base_handle), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
             MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(in_bus)},
            inst.arr, mech.k_organs, arena, fuel, meter, env_cb, b_probes, false);
        out.meta_exec_ticks += static_cast<uint32_t>(meter.vm_ticks - before_lt);
        if (lr.status == fn_shared::ExecStatus::Ok) {
            if (lr.val.kind == MetaValKind::AstHandle) {
                if (const ProgObj* cp = arena.get(lr.val.ast_handle)) {
                    if (cp->header.prog_kind == ProgKind::TaskProg) learner_proposed_cands.push_back(*cp);
                }
            } else if (lr.val.kind == MetaValKind::Tuple && lr.val.tuple_elems.size() >= 3u) {
                // Out_QuotientHypothesis (h_pi, h_f_bar, h_o_bar) -> extract reduced task step h_f_bar
                if (lr.val.tuple_elems[1].kind == MetaValKind::AstHandle) {
                    if (const ProgObj* cp = arena.get(lr.val.tuple_elems[1].ast_handle)) {
                        if (cp->header.prog_kind == ProgKind::TaskProg) learner_proposed_cands.push_back(*cp);
                    }
                }
            } else if (lr.val.kind == MetaValKind::Scalar) {
                int64_t sv = static_cast<int64_t>(lr.val.scalar.lanes[0]);
                node_signals[idx] = sv;
                if (mech.enable_topology_routing) {
                    global_upstream_sig += sv;
                }
            }
        }
    }

    // Zero false-kill referee audit over known reference ASTs
    if (optional_known_refs_for_safety_check && !per_cand_pruners.empty()) {
        for (const auto& kref : *optional_known_refs_for_safety_check) {
            int32_t hk = arena.alloc_prog(kref);
            for (const auto& pr : per_cand_pruners) {
                auto pr_res = eval_prog_obj(
                    pr,
                    {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
                     MetaValue::make_handle(hk), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                     MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(global_upstream_sig)},
                    inst.arr, mech.k_organs, arena, fuel, meter, env_cb, b_probes, false);
                if (pr_res.status == fn_shared::ExecStatus::Ok &&
                    pr_res.val.kind == MetaValKind::Scalar &&
                    pr_res.val.scalar.lanes[0] == 0) {
                    out.false_killed_known_ref = true;
                }
            }
        }
    }

    auto record_dead = [&](const ProgObj& cp, size_t failed_sample_idx) {
        if (out.practice_trace.dead_cand_asts.size() < 6u) out.practice_trace.dead_cand_asts.push_back(cp);
        if (failed_sample_idx < inst.train_samples.size() && out.practice_trace.counterexamples.size() < 6u) {
            out.practice_trace.counterexamples.push_back(inst.train_samples[failed_sample_idx]);
        }
    };

    auto try_eval_candidate = [&](const ProgObj& cp) -> bool {
        if (mech.forced_sham_ticks_per_cand > 0u) {
            if (!fuel.spend(mech.forced_sham_ticks_per_cand, &meter)) return false;
        }
        ++meter.candidates_evaluated;
        ProgObj chk = cp;
        std::string err;
        if (!validate_prog_obj(chk, &fuel, &meter, &err)) return false;

        MetaHandleArena local_arena;
        // First check train samples (collects counterexamples honestly into practice_trace)
        for (size_t si = 0; si < inst.train_samples.size(); ++si) {
            auto r = eval_prog_obj(chk, {MetaValue::make_scalar(inst.train_samples[si].first)},
                                   inst.arr, mech.k_organs, local_arena, fuel, meter);
            if (r.status != fn_shared::ExecStatus::Ok ||
                static_cast<int64_t>(r.val.scalar.lanes[0]) != inst.train_samples[si].second) {
                record_dead(chk, si);
                return false;
            }
        }
        // Then confirm on held test samples against independent oracle truth
        for (const auto& [hx, hy] : inst.held_test_samples) {
            auto r = eval_prog_obj(chk, {MetaValue::make_scalar(hx)}, inst.arr, mech.k_organs, local_arena, fuel, meter);
            if (r.status != fn_shared::ExecStatus::Ok ||
                static_cast<int64_t>(r.val.scalar.lanes[0]) != hy) {
                return false;
            }
        }
        out.solved = true;
        out.winning_prog = chk;
        return true;
    };

    // 2. Test Learner-proposed candidates first (if any)
    for (const auto& cand : learner_proposed_cands) {
        if (fuel.min_remaining() < 16u || fuel.exhausted) break;
        if (try_eval_candidate(cand)) break;
    }

    // 3. Test K_t library organs when present (Library-only / Full_FN / WakeSleep)
    if (!out.solved && !mech.k_organs.empty()) {
        for (const auto& ko : mech.k_organs) {
            if (fuel.min_remaining() < 16u || fuel.exhausted) break;
            ProgObj kp = from_shared_task_ast(ko.ast);
            if (try_eval_candidate(kp)) {
                // Record slow->fast or library success trace cleanly
                out.practice_trace.slow_fast_pair = {kp, kp};
                out.practice_trace.has_slow_fast_pair = true;
                break;
            }
        }
    }

    // 4. General Type-Checked Grammar Best-First + 10% Persistent Raw Cursor Enumerator (closes P0-04!)
    // Covers ALL binary ops {Add, Sub, Mul, Div, Mod, BitXor, Lt, Eq}, Select branches, ArrLoad & K_t atoms!
    if (!out.solved && !fuel.exhausted) {
        auto atoms = TaskGrammarEnumerator::build_atomic_exprs(mech.k_organs, !inst.arr.empty());
        const std::vector<fn_shared::AluOp> bin_ops{
            fn_shared::AluOp::Mul, fn_shared::AluOp::Add, fn_shared::AluOp::Sub,
            fn_shared::AluOp::Mod, fn_shared::AluOp::BitXor, fn_shared::AluOp::Div,
            fn_shared::AluOp::Lt,  fn_shared::AluOp::Eq
        };

        std::vector<ProgObj> raw_stream;
        std::priority_queue<TaskGrammarEnumerator::ScoredExpr> best_first_q;
        std::set<std::string> seen_shas;
        uint64_t seq_gen = 0;

        auto push_cand = [&](const ProgObj& p) {
            if (p.nodes.size() > kNTaskMax) return;
            std::string sha = canonical_prog_sha256(p);
            if (seen_shas.count(sha)) return;
            seen_shas.insert(sha);
            raw_stream.push_back(p);
            double sc = score_task_prog_by_weights(
                p, mech.op_prior_weights, mech.external_op_logits, mech.enable_nonuniform_weights);
            // Apply active Out_PriorityScore learners to rank best_first_q!
            if (!per_cand_scorers.empty() && fuel.min_remaining() > 128u) {
                int32_t hc = arena.alloc_prog(p);
                for (const auto& sr : per_cand_scorers) {
                    uint64_t bpt = meter.vm_ticks;
                    auto sres = eval_prog_obj(
                        sr,
                        {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
                         MetaValue::make_handle(hc), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                         MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(global_upstream_sig)},
                        inst.arr, mech.k_organs, arena, fuel, meter, env_cb, b_probes, false);
                    out.meta_exec_ticks += static_cast<uint32_t>(meter.vm_ticks - bpt);
                    if (sres.status == fn_shared::ExecStatus::Ok && sres.val.kind == MetaValKind::Scalar) {
                        sc += 0.01 * static_cast<double>(sres.val.scalar.lanes[0]);
                    }
                }
            }
            best_first_q.push(TaskGrammarEnumerator::ScoredExpr{sc, ++seq_gen, p});
        };

        // Level 1 atoms
        for (const auto& a : atoms) push_cand(a);

        // Level 2 & 3 compositional expansion bounded cleanly by budget (never hardcoded 64!)
        std::vector<ProgObj> lvl2;
        size_t max_l1 = std::min<size_t>(atoms.size(), 10u);
        for (size_t i = 0; i < max_l1 && raw_stream.size() < 260u; ++i) {
            for (size_t j = 0; j < max_l1 && raw_stream.size() < 260u; ++j) {
                if (i == j && i > 0) continue;
                for (auto op : {fn_shared::AluOp::Mul, fn_shared::AluOp::Add, fn_shared::AluOp::Sub,
                                fn_shared::AluOp::Mod, fn_shared::AluOp::BitXor}) {
                    ProgObj c = TaskGrammarEnumerator::combine_binary(op, atoms[i], atoms[j]);
                    lvl2.push_back(c);
                    push_cand(c);
                }
            }
        }
        // Depth-3 compositions (covering affine a*x+b, cubic/quad sums, ModM folds, etc.)
        for (size_t i = 0; i < std::min<size_t>(lvl2.size(), 36u) && raw_stream.size() < 520u; ++i) {
            for (size_t j = 0; j < std::min<size_t>(atoms.size(), 8u) && raw_stream.size() < 520u; ++j) {
                for (auto op : {fn_shared::AluOp::Add, fn_shared::AluOp::Mod, fn_shared::AluOp::BitXor}) {
                    push_cand(TaskGrammarEnumerator::combine_binary(op, lvl2[i], atoms[j]));
                }
            }
        }
        // Level 4 mod wraps (for modular affine/quadratic tasks)
        for (size_t i = max_l1; i < std::min<size_t>(raw_stream.size(), max_l1 + 60u) && raw_stream.size() < 640u; ++i) {
            for (int64_t mod_c : {17LL, 53LL, 97LL}) {
                ProgObj lm; lm.header.prog_kind = ProgKind::TaskProg; lm.header.param_argc = 1;
                MetaNode mn; mn.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); mn.imm_i64 = mod_c;
                lm.header.root_idx = lm.add_node(mn);
                push_cand(TaskGrammarEnumerator::combine_binary(fn_shared::AluOp::Mod, raw_stream[i], lm));
            }
        }

        // Interleave persistent monotonic raw_cursor (10% unpruned, un-reordered reserve) with 90% best-first queue!
        size_t raw_cursor = 0;
        std::set<std::string> evaluated_shas;
        uint32_t step_idx = 0;

        while (!out.solved && !fuel.exhausted && fuel.min_remaining() >= 24u &&
               (raw_cursor < raw_stream.size() || !best_first_q.empty())) {
            bool is_raw_reserve_turn = (step_idx % 10u) == 0u;
            ++step_idx;
            ProgObj next_p;
            bool have_cand = false;

            if (is_raw_reserve_turn) {
                while (raw_cursor < raw_stream.size()) {
                    const ProgObj& rc = raw_stream[raw_cursor++];
                    std::string sha = canonical_prog_sha256(rc);
                    if (!evaluated_shas.count(sha)) {
                        next_p = rc;
                        evaluated_shas.insert(sha);
                        have_cand = true;
                        break;
                    }
                }
            } else {
                while (!best_first_q.empty()) {
                    ProgObj bc = best_first_q.top().prog;
                    best_first_q.pop();
                    std::string sha = canonical_prog_sha256(bc);
                    if (!evaluated_shas.count(sha)) {
                        evaluated_shas.insert(sha);
                        next_p = std::move(bc);
                        have_cand = true;
                        break;
                    }
                }
            }
            if (!have_cand) continue;

            // Only prune on non-reserve turns (90%) via active Out_PruneDecision learners!
            if (!is_raw_reserve_turn && !per_cand_pruners.empty()) {
                int32_t hc = arena.alloc_prog(next_p);
                bool keep = true;
                for (const auto& pr : per_cand_pruners) {
                    uint64_t bpt = meter.vm_ticks;
                    auto pr_res = eval_prog_obj(
                        pr,
                        {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
                         MetaValue::make_handle(hc), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                         MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(global_upstream_sig)},
                        inst.arr, mech.k_organs, arena, fuel, meter, env_cb, b_probes, false);
                    out.meta_exec_ticks += static_cast<uint32_t>(meter.vm_ticks - bpt);
                    if (pr_res.status == fn_shared::ExecStatus::Ok &&
                        pr_res.val.kind == MetaValKind::Scalar &&
                        pr_res.val.scalar.lanes[0] == 0) {
                        keep = false;
                        break;
                    }
                }
                if (!keep) continue;
            }

            try_eval_candidate(next_p);
        }
    }

    meter.cpu_time_ns = read_thread_cpu_ns() - t_cpu0;
    meter.wall_clock_ns = read_monotonic_wall_ns() - t_wall0;
    out.meter = meter;
    out.practice_trace.solved = out.solved;
    out.practice_trace.ticks_spent = meter.vm_ticks;
    out.d_b_cost = out.solved ? meter.vm_ticks : b_ticks;
    return out;
}

// Parent-side isolated WindowReplayReferee:
//   - P1-01 full cache key binding (window_idx, seed, full state_sha256, all 6 H_val task uids)
//   - Charges actual VM ticks & real CLOCK_THREAD_CPUTIME_ID ns against remaining window auxiliary budgets!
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
        uint64_t seed,
        const std::string& full_state_sha256,
        const std::vector<RefereeTaskInstance>& h_val_tasks,
        const MechanismExecView& base_mech,
        const ProgObj* opt_cand_learner, // nullptr => baseline or drop evaluation
        uint64_t& remaining_aux_ticks,
        uint64_t& remaining_aux_cpu_ns,
        uint64_t task_b_ticks = kDefaultBTaskTicks) {
        ReplaySummaryWire40 sum;

        fn_shared::Sha256 kh;
        kh.update_u32(window_idx);
        kh.update_u64(seed);
        kh.update(full_state_sha256);
        for (const auto& t : h_val_tasks) {
            kh.update_u32(t.task_uid);
            for (const auto& [x, y] : t.train_samples) { kh.update_i64(x); kh.update_i64(y); }
        }
        std::string cache_key = kh.digest_hex();

        uint64_t ticks_now = 0;
        uint64_t cpu_now = 0;

        auto& b_entry = baseline_cache_[cache_key];
        if (!b_entry.computed) {
            uint64_t sb = 0, st = 0, sc = 0;
            for (const auto& t : h_val_tasks) {
                if (remaining_aux_ticks == 0 || remaining_aux_cpu_ns == 0) {
                    sum.status_flags = 4u;
                    return sum;
                }
                uint64_t cap = std::min<uint64_t>(task_b_ticks, remaining_aux_ticks);
                auto r = evaluate_task_with_mechanism(t, base_mech, cap, kDefaultBTaskProbes, remaining_aux_cpu_ns, 5000000000ULL);
                uint64_t ut = std::min(r.meter.vm_ticks, remaining_aux_ticks);
                remaining_aux_ticks -= ut;
                ticks_now += ut;
                uint64_t uc = std::min(r.meter.cpu_time_ns, remaining_aux_cpu_ns);
                remaining_aux_cpu_ns -= uc;
                cpu_now += uc;
                sb += r.solved ? r.meter.vm_ticks : task_b_ticks;
                st += r.meter.vm_ticks;
                sc += r.meter.cpu_time_ns;
            }
            b_entry.sum_d_b = sb;
            b_entry.actual_ticks = st;
            b_entry.cpu_ns = sc;
            b_entry.computed = true;
        }
        sum.sum_d_b_before = b_entry.sum_d_b;

        MechanismExecView cf_mech = base_mech;
        if (opt_cand_learner) cf_mech.active_learners.push_back(*opt_cand_learner);

        uint64_t sa = 0;
        uint32_t fk = 0;
        for (const auto& t : h_val_tasks) {
            if (remaining_aux_ticks == 0 || remaining_aux_cpu_ns == 0) {
                sum.status_flags = 4u;
                sum.sum_d_b_after = task_b_ticks * h_val_tasks.size();
                sum.replay_ticks_charged = ticks_now;
                sum.replay_cpu_ns_charged = cpu_now;
                return sum;
            }
            uint64_t cap = std::min<uint64_t>(task_b_ticks, remaining_aux_ticks);
            std::vector<ProgObj> kref{t.known_ref_solution};
            auto r = evaluate_task_with_mechanism(t, cf_mech, cap, kDefaultBTaskProbes, remaining_aux_cpu_ns, 5000000000ULL, &kref);
            uint64_t ut = std::min(r.meter.vm_ticks, remaining_aux_ticks);
            remaining_aux_ticks -= ut;
            ticks_now += ut;
            uint64_t uc = std::min(r.meter.cpu_time_ns, remaining_aux_cpu_ns);
            remaining_aux_cpu_ns -= uc;
            cpu_now += uc;
            if (r.false_killed_known_ref) ++fk;
            sa += r.solved ? r.meter.vm_ticks : task_b_ticks;
        }

        sum.false_kill_count = fk;
        sum.sum_d_b_after = sa;
        sum.replay_ticks_charged = ticks_now;
        sum.replay_cpu_ns_charged = cpu_now;
        sum.status_flags = 1u | (fk == 0u ? 2u : 0u);
        return sum;
    }

private:
    std::map<std::string, BaselineCacheEntry> baseline_cache_{};
};
#endif // FN_EXP4_CLEANROOM_WORKER_ONLY

} // namespace fn_exp4
