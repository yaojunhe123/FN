#pragma once

#include "window_replay_referee.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp4 {

enum class StructTier : uint8_t {
    L0_Knowledge   = 0,
    L1_Params      = 1,
    L2_Topology    = 2,
    L3_NewMech     = 3,
    L4_Lineage     = 4,
    L4_Causal      = 5,
};

enum class UtilityClass : uint8_t {
    U_Unverified_PreCommit = 0,
    U_Positive             = 1,
    U_Equivalent_Neutral   = 2,
    U_Inconclusive         = 3,
    U_Negative             = 4,
};

inline const char* struct_tier_name(StructTier s) noexcept {
    switch (s) {
        case StructTier::L0_Knowledge: return "L0";
        case StructTier::L1_Params: return "L1";
        case StructTier::L2_Topology: return "L2";
        case StructTier::L3_NewMech: return "L3";
        case StructTier::L4_Lineage: return "L4_Lineage";
        case StructTier::L4_Causal: return "L4_Causal";
    }
    return "L3";
}

inline const char* utility_class_name(UtilityClass u) noexcept {
    switch (u) {
        case UtilityClass::U_Unverified_PreCommit: return "U_Unverified_PreCommit";
        case UtilityClass::U_Positive: return "U_Positive";
        case UtilityClass::U_Equivalent_Neutral: return "U_Equivalent_Neutral";
        case UtilityClass::U_Inconclusive: return "U_Inconclusive";
        case UtilityClass::U_Negative: return "U_Negative";
    }
    return "U_Inconclusive";
}

struct Exp4LearnerRecord {
    uint32_t organ_id{0};
    ProgObj ast{};
    std::string ast_sha256{};
    std::string behavioral_fp_sha256{};
    uint64_t kraft_bits{0};
    uint32_t birth_window{0};
    uint32_t birth_epoch{0};
    StructTier struct_tier{StructTier::L3_NewMech};
    UtilityClass utility_class{UtilityClass::U_Inconclusive};
    std::vector<uint32_t> parent_learner_ids{};
    bool active{true};
    int64_t accum_net_saved_ticks{0};
    int64_t last_win_marginal_ticks{0};
    int64_t cur_win_marginal_ticks{0};
    uint32_t consecutive_negative_windows{0};
};

struct MetaGraveyardEntry {
    uint32_t window_idx{0};
    std::string cand_ast_sha256{};
    std::string rejection_reason{};
    uint32_t false_kills{0};
    int64_t delta_j_ticks{0};
    uint64_t kraft_bits{0};
    StructTier struct_tier{StructTier::L3_NewMech};
    UtilityClass utility_class{UtilityClass::U_Unverified_PreCommit};
};

inline uint64_t compute_prog_kraft_bits(const ProgObj& p) {
    // Prefix-free canonical estimate aligned with MetaNodeWire (81 bits/node + 48 header bits)
    return 48ULL + static_cast<uint64_t>(p.nodes.size()) * 81ULL;
}

// 32-trace finite behavioral novelty fingerprint (P1-01 & P1-02: finite admission filter)
inline std::string compute_32trace_behavioral_fp(const ProgObj& p) {
    fn_shared::Sha256 h;
    MetaHandleArena arena;
    for (uint32_t t = 0; t < 32u; ++t) {
        int64_t x0 = static_cast<int64_t>(t % 5u);
        int64_t a = static_cast<int64_t>((t * 3u + 1u) % 7u) + 1;
        int64_t b = static_cast<int64_t>((t * 5u + 2u) % 9u) - 3;
        int64_t y0 = a * x0 + b;
        int64_t x1 = x0 + 1;
        int64_t y1 = a * x1 + b;
        FuelStack fs(50000ULL);
        DualLedgerMeter m;
        auto env_cb = [a, b](const fn_shared::RuntimeVal& rx, fn_shared::RuntimeVal& ry) -> bool {
            int64_t x = static_cast<int64_t>(rx.lanes[0]);
            ry = fn_shared::RuntimeVal::make_i128(a * x + b);
            return true;
        };
        ProgObj base_task;
        base_task.header.prog_kind = ProgKind::TaskProg;
        base_task.header.param_argc = 1;
        base_task.header.root_idx = base_task.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        int32_t hb = arena.alloc_prog(base_task);
        auto r = eval_prog_obj(
            p,
            {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
             MetaValue::make_handle(hb), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
             MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(0)},
            {}, {}, arena, fs, m, env_cb, 16u, false);
        h.update_u8(static_cast<uint8_t>(r.status));
        h.update_u8(static_cast<uint8_t>(r.val.kind));
        if (r.val.kind == MetaValKind::Scalar) {
            h.update_i64(static_cast<int64_t>(r.val.scalar.lanes[0]));
        } else if (r.val.kind == MetaValKind::AstHandle) {
            if (const ProgObj* gp = arena.get(r.val.ast_handle)) {
                // Evaluate generated candidate on x=3 to capture behavioral effect rather than raw syntax!
                FuelStack fs2(10000ULL);
                DualLedgerMeter m2;
                auto gr = eval_prog_obj(*gp, {MetaValue::make_scalar(3)}, {}, {}, arena, fs2, m2);
                h.update_u8(static_cast<uint8_t>(gr.status));
                h.update_i64(static_cast<int64_t>(gr.val.scalar.lanes[0]));
            }
        }
    }
    return h.digest_hex();
}

// Pure Unbiased Grammar-Driven Bottom-Up DSL-Meta Enumerator (ZERO mathematical/domain templates in C++!):
// Systematically combines atomic primitives {Var(0..7), Lit(-1,0,1,2,64)} via generic AST grammar productions:
//   - EvalAst(cap_eval, h_cand, arg_x, fuel_lit)
//   - QueryEnv(cap_env, arg_x)
//   - AstInspect(h_cand, idx_lit, field_lit)
//   - Alu2({Eq, Ne, Sub, Add, Lt}, expr_a, expr_b)
// Generates PruneDecision predicates & PriorityScore diagnostics purely from grammar compositions!
inline std::vector<ProgObj> enumerate_dsl_meta_candidates(
    const std::vector<RefereeTaskInstance>& h_syn,
    const std::vector<Exp4LearnerRecord>& existing_learners,
    FuelStack& phi_fuel,
    DualLedgerMeter& phi_meter,
    uint32_t max_cands = 48u) {
    struct ExprSeed {
        std::string label;
        ProgObj partial;
        int32_t root;
        uint8_t val_kind; // 0=Scalar, 1=Handle, 2=CapEnv, 3=CapEval
    };

    // Level 1 atomic AST seeds over ports: slot0=cap_env, slot1=cap_eval, slot2=h_cand, slot3=x0, slot4=y0, slot5=x1, slot6=y1
    auto mk_atom = [](uint8_t op, uint8_t subop, int64_t imm, uint8_t kind) {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
        p.header.in_port_mask = kInEnvQueryCap | kInCandidateAst | kInFrontierStats | kInUpstreamBus;
        MetaNode n; n.op = op; n.subop = subop; n.imm_i64 = imm;
        int32_t r = p.add_node(n);
        p.header.root_idx = r;
        return ExprSeed{"atom", p, r, kind};
    };

    std::vector<ExprSeed> caps_env{mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 0, 0, 2)};
    std::vector<ExprSeed> caps_eval{mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 1, 0, 3)};
    std::vector<ExprSeed> handles{mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 2, 0, 1)};
    std::vector<ExprSeed> scalars{
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 3, 0, 0), // x0
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 4, 0, 0), // y0
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 5, 0, 0), // x1
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 6, 0, 0), // y1
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Lit), 0, 0, 0),
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Lit), 0, 1, 0),
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Lit), 0, 2, 0),
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Lit), 0, 64, 0),
    };

    // Helper: merge sub-AST expressions cleanly into a single DAG LearnerProg
    auto append_sub = [](ProgObj& dst, const ProgObj& src) -> int32_t {
        std::vector<int32_t> remap(src.nodes.size(), -1);
        for (size_t i = 0; i < src.nodes.size(); ++i) {
            MetaNode n = src.nodes[i];
            for (int c = 0; c < 4; ++c) {
                if (n.ch[static_cast<size_t>(c)] >= 0) {
                    n.ch[static_cast<size_t>(c)] = remap[static_cast<size_t>(n.ch[static_cast<size_t>(c)])];
                }
            }
            remap[i] = dst.add_node(n);
        }
        return remap[static_cast<size_t>(src.header.root_idx)];
    };

    // Level 2 expressions produced strictly from unbiased grammar rules:
    //   EvalAst(cap_eval, h, x, fuel), QueryEnv(cap_env, x), AstInspect(h, idx, field)
    std::vector<ExprSeed> lvl2_scalars;
    for (const auto& s_arg : {scalars[0], scalars[2], scalars[4], scalars[5]}) {
        if (!phi_fuel.spend(2, &phi_meter)) break;
        // Grammar Rule A: EvalAst(cap_eval, h_cand, x_arg, fuel_64)
        {
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            p.header.in_port_mask = kInEnvQueryCap | kInCandidateAst | kInFrontierStats;
            int32_t c0 = append_sub(p, caps_eval[0].partial);
            int32_t c1 = append_sub(p, handles[0].partial);
            int32_t c2 = append_sub(p, s_arg.partial);
            int32_t c3 = append_sub(p, scalars[7].partial); // Lit(64)
            MetaNode ev; ev.op = static_cast<uint8_t>(MetaOp::EvalAst); ev.ch = {c0, c1, c2, c3};
            p.header.root_idx = p.add_node(ev);
            lvl2_scalars.push_back({"eval", p, p.header.root_idx, 0});
        }
        // Grammar Rule B: QueryEnv(cap_env, x_arg)
        {
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            p.header.in_port_mask = kInEnvQueryCap | kInFrontierStats;
            int32_t c0 = append_sub(p, caps_env[0].partial);
            int32_t c1 = append_sub(p, s_arg.partial);
            MetaNode qv; qv.op = static_cast<uint8_t>(MetaOp::QueryEnv); qv.ch = {c0, c1, -1, -1};
            p.header.root_idx = p.add_node(qv);
            lvl2_scalars.push_back({"qenv", p, p.header.root_idx, 0});
        }
    }
    // Grammar Rule C: AstInspect(h_cand, Lit(-1), Lit(8)) -> node_count
    {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
        p.header.in_port_mask = kInCandidateAst | kInFrontierStats;
        int32_t c0 = append_sub(p, handles[0].partial);
        MetaNode li; li.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); li.imm_i64 = -1;
        MetaNode lf; lf.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lf.imm_i64 = 8;
        int32_t c1 = p.add_node(li);
        int32_t c2 = p.add_node(lf);
        MetaNode insp; insp.op = static_cast<uint8_t>(MetaOp::AstInspect); insp.ch = {c0, c1, c2, -1};
        p.header.root_idx = p.add_node(insp);
        lvl2_scalars.push_back({"insp", p, p.header.root_idx, 0});
    }

    // Level 3 binary grammar combinations: Alu2(op, lhs in lvl2_scalars, rhs in scalars ∪ lvl2_scalars)
    std::vector<ProgObj> pool;
    const fn_shared::AluOp bin_ops[4] = {
        fn_shared::AluOp::Eq, fn_shared::AluOp::Ne, fn_shared::AluOp::Sub, fn_shared::AluOp::Lt
    };
    for (const auto& l2 : lvl2_scalars) {
        if (pool.size() >= max_cands) break;
        for (size_t si = 0; si < 4u; ++si) { // compare against x0, y0, x1, y1
            for (fn_shared::AluOp bop : bin_ops) {
                if (pool.size() >= max_cands || !phi_fuel.spend(2, &phi_meter)) break;
                ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
                p.header.in_port_mask = kInEnvQueryCap | kInCandidateAst | kInFrontierStats | kInUpstreamBus;
                p.header.out_port_kind = (bop == fn_shared::AluOp::Sub)
                                             ? OutPortKind::PriorityScore
                                             : OutPortKind::PruneDecision;
                int32_t cl = append_sub(p, l2.partial);
                int32_t cr = append_sub(p, scalars[si].partial);
                MetaNode bn; bn.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                bn.subop = static_cast<uint8_t>(bop); bn.ch = {cl, cr, -1, -1};
                p.header.root_idx = p.add_node(bn);
                if (p.nodes.size() <= kNMetaMax) pool.push_back(p);
            }
        }
    }

    // Quick H_syn triage (NO false-kill tolerance on known H_syn references, NO access to H_val!)
    std::vector<ProgObj> out;
    for (auto& cand : pool) {
        std::string err;
        if (!validate_prog_obj(cand, &phi_fuel, &phi_meter, &err)) continue;
        bool keep = true;
        if (cand.header.out_port_kind == OutPortKind::PruneDecision) {
            for (const auto& t : h_syn) {
                if (t.train_samples.empty() || phi_fuel.min_remaining() < 64u) continue;
                MetaHandleArena ar;
                int32_t href = ar.alloc_prog(t.known_ref_solution);
                auto env_cb = [&](const fn_shared::RuntimeVal& rx, fn_shared::RuntimeVal& ry) -> bool {
                    if (!t.blackbox_oracle) return false;
                    ry = fn_shared::RuntimeVal::make_i128(t.blackbox_oracle(static_cast<int64_t>(rx.lanes[0])));
                    return true;
                };
                int64_t x0 = t.train_samples[0].first, y0 = t.train_samples[0].second;
                int64_t x1 = (t.train_samples.size() > 1) ? t.train_samples[1].first : x0 + 1;
                int64_t y1 = (t.train_samples.size() > 1) ? t.train_samples[1].second : 0;
                auto r = eval_prog_obj(
                    cand,
                    {MetaValue::make_cap(ar.mint_env_cap()), MetaValue::make_cap(ar.mint_eval_cap()),
                     MetaValue::make_handle(href), MetaValue::make_scalar(x0), MetaValue::make_scalar(y0),
                     MetaValue::make_scalar(x1), MetaValue::make_scalar(y1), MetaValue::make_scalar(
                         existing_learners.empty() ? 0 : 1)},
                    {}, {}, ar, phi_fuel, phi_meter, env_cb, 8u, false);
                if (r.status == fn_shared::ExecStatus::Ok &&
                    r.val.kind == MetaValKind::Scalar &&
                    r.val.scalar.lanes[0] == 0) {
                    keep = false; // Falsified a true H_syn reference -> rejected before expensive H_val call!
                    break;
                }
            }
        }
        if (keep) {
            out.push_back(cand);
            if (out.size() >= max_cands) break;
        }
    }
    return out;
}

class Phi0MetaEvolver {
public:
    struct WindowEvoReport {
        uint32_t window_idx{0};
        uint32_t cands_considered{0};
        uint32_t commits_accepted{0};
        uint32_t graveyard_rejected{0};
        uint32_t organs_demoted{0};
        uint64_t aux_ticks_spent{0};
        uint64_t aux_cpu_ns_spent{0};
        std::vector<uint32_t> newly_committed_ids{};
    };

    WindowEvoReport run_window(
        uint32_t window_idx,
        uint64_t seed,
        const std::vector<RefereeTaskInstance>& window_tasks_20,
        std::vector<Exp4LearnerRecord>& learner_organs,
        std::vector<fn_shared::LearnerTopologyEdge>& topology_edges,
        const std::vector<fn_shared::OrganPayload>& k_organs,
        std::vector<MetaGraveyardEntry>& graveyard,
        WindowReplayReferee& referee,
        uint64_t b_aux_ticks = kDefaultBAuxTicks,
        double b_aux_cpu_sec = kDefaultBAuxCpuSec,
        uint32_t epoch_now = 1u,
        int64_t theta_min_ticks = 100LL,
        int64_t lambda_meta = 1LL) {
        WindowEvoReport rep;
        rep.window_idx = window_idx;
        if (window_tasks_20.size() < 20u) return rep;

        auto [syn_idx, val_idx] = deterministic_split_14_6(seed, window_idx);
        std::vector<RefereeTaskInstance> h_syn, h_val;
        for (uint32_t i : syn_idx) h_syn.push_back(window_tasks_20[i]);
        for (uint32_t i : val_idx) h_val.push_back(window_tasks_20[i]);

        uint64_t rem_ticks = b_aux_ticks;
        uint64_t rem_cpu_ns = static_cast<uint64_t>(b_aux_cpu_sec * 1e9);
        FuelStack phi_fuel(rem_ticks);
        DualLedgerMeter phi_meter;

        std::vector<ProgObj> active_progs;
        std::set<std::string> known_fps;
        std::vector<uint32_t> active_ids;
        for (const auto& lr : learner_organs) {
            known_fps.insert(lr.behavioral_fp_sha256);
            if (lr.active) {
                active_progs.push_back(lr.ast);
                active_ids.push_back(lr.organ_id);
            }
        }
        std::string base_sha = fn_shared::sha256_text_hex("A_SIZE=" + std::to_string(active_progs.size()));

        auto cands = enumerate_dsl_meta_candidates(h_syn, learner_organs, phi_fuel, phi_meter, 24u);
        uint64_t syn_ticks_used = std::min(phi_meter.vm_ticks, rem_ticks);
        rem_ticks -= syn_ticks_used;

        int64_t best_delta_j = theta_min_ticks;
        bool has_best = false;
        ProgObj best_cand;
        std::string best_fp;
        int64_t best_raw_saved = 0;

        for (auto& cand : cands) {
            if (rem_ticks < 256u || rem_cpu_ns == 0) break;
            ++rep.cands_considered;
            std::string cand_sha = canonical_prog_sha256(cand);
            std::string fp = compute_32trace_behavioral_fp(cand);
            uint64_t kbits = compute_prog_kraft_bits(cand);
            StructTier tier = active_ids.empty() ? StructTier::L3_NewMech : StructTier::L4_Lineage;

            // Behavioral novelty check (P1-01)
            if (known_fps.count(fp)) {
                graveyard.push_back(MetaGraveyardEntry{
                    window_idx, cand_sha, "duplicate_32trace_behavioral_fp", 0, 0, kbits,
                    tier, UtilityClass::U_Unverified_PreCommit});
                ++rep.graveyard_rejected;
                continue;
            }

            // Counterfactual validation ONLY through isolated WindowReplayReferee over H_val
            ReplaySummaryWire40 wsum = referee.evaluate_counterfactual_on_hval(
                window_idx, base_sha, h_val, active_progs, cand, k_organs, rem_ticks, rem_cpu_ns);

            int64_t raw_saved = static_cast<int64_t>(wsum.sum_d_b_before) - static_cast<int64_t>(wsum.sum_d_b_after);
            int64_t delta_j = raw_saved - lambda_meta * static_cast<int64_t>(kbits);

            if ((wsum.status_flags & 1u) == 0u || wsum.false_kill_count > 0u || delta_j <= best_delta_j) {
                graveyard.push_back(MetaGraveyardEntry{
                    window_idx, cand_sha,
                    (wsum.false_kill_count > 0u ? "false_kill_violation"
                     : ((wsum.status_flags & 1u) == 0u ? "replay_budget_exhausted" : "insufficient_delta_j")),
                    wsum.false_kill_count, delta_j, kbits,
                    tier, UtilityClass::U_Unverified_PreCommit});
                ++rep.graveyard_rejected;
                continue;
            }

            has_best = true;
            best_delta_j = delta_j;
            best_raw_saved = raw_saved;
            best_cand = cand;
            best_fp = fp;
        }

        if (has_best) {
            Exp4LearnerRecord rec;
            rec.organ_id = static_cast<uint32_t>(learner_organs.size() + 1u);
            rec.ast = best_cand;
            rec.ast_sha256 = canonical_prog_sha256(best_cand);
            rec.behavioral_fp_sha256 = best_fp;
            rec.kraft_bits = compute_prog_kraft_bits(best_cand);
            rec.birth_window = window_idx;
            rec.birth_epoch = epoch_now;
            if (!active_ids.empty() && best_cand.header.out_port_kind == OutPortKind::CandidateAst) {
                rec.struct_tier = StructTier::L4_Lineage;
                rec.parent_learner_ids = active_ids;
                // Wire L2 topology edge from existing diagnostic organ -> new downstream organ
                fn_shared::LearnerTopologyEdge e;
                e.from_organ_id = active_ids.front();
                e.to_organ_id = rec.organ_id;
                e.channel = "diagnostic_to_candidate";
                topology_edges.push_back(e);
            } else {
                rec.struct_tier = StructTier::L3_NewMech;
            }
            rec.utility_class = UtilityClass::U_Inconclusive; // Confirmed only post-unseal!
            rec.accum_net_saved_ticks = best_raw_saved;
            rec.last_win_marginal_ticks = best_raw_saved;
            learner_organs.push_back(rec);
            rep.newly_committed_ids.push_back(rec.organ_id);
            ++rep.commits_accepted;
        }

        // Two-window negative-transfer demotion check (L2 topological supersedence)
        for (auto& lr : learner_organs) {
            if (!lr.active) continue;
            if (lr.cur_win_marginal_ticks < -500LL && lr.last_win_marginal_ticks < -500LL) {
                lr.active = false;
                lr.utility_class = UtilityClass::U_Negative;
                ++rep.organs_demoted;
            }
        }
        rep.aux_ticks_spent = b_aux_ticks - rem_ticks;
        rep.aux_cpu_ns_spent = static_cast<uint64_t>(b_aux_cpu_sec * 1e9) - rem_cpu_ns;
        return rep;
    }
};

} // namespace fn_exp4
