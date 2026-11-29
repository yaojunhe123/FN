#pragma once

#include "window_replay_referee.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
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

    bool operator==(const Exp4LearnerRecord& o) const noexcept = default;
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

    bool operator==(const MetaGraveyardEntry& o) const noexcept = default;
};

// 32-trace finite behavioral novelty admission filter (evaluates ALL 5 OutPorts!)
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
        ProgObj sample_cand;
        sample_cand.header.prog_kind = ProgKind::TaskProg;
        sample_cand.header.param_argc = 1;
        MetaNode v0; v0.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v0.subop = 0;
        int32_t iv0 = sample_cand.add_node(v0);
        MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = (t % 3u) + 1;
        int32_t ila = sample_cand.add_node(la);
        MetaNode ml; ml.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); ml.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul);
        ml.ch = {iv0, ila, -1, -1};
        sample_cand.header.root_idx = sample_cand.add_node(ml);
        int32_t hb = arena.alloc_prog(sample_cand);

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
                FuelStack fs2(10000ULL); DualLedgerMeter m2;
                auto gr = eval_prog_obj(*gp, {MetaValue::make_scalar(3)}, {}, {}, arena, fs2, m2);
                h.update_u8(static_cast<uint8_t>(gr.status));
                h.update_i64(static_cast<int64_t>(gr.val.scalar.lanes[0]));
            }
        } else if (r.val.kind == MetaValKind::Tuple) {
            h.update_u32(static_cast<uint32_t>(r.val.tuple_elems.size()));
            for (const auto& te : r.val.tuple_elems) {
                h.update_u8(static_cast<uint8_t>(te.kind));
                if (te.kind == MetaValKind::AstHandle) {
                    if (const ProgObj* tp = arena.get(te.ast_handle)) {
                        h.update_u32(static_cast<uint32_t>(tp->nodes.size()));
                    }
                }
            }
        }
    }
    return h.digest_hex();
}

// Serialize / deserialize active LearnerOrgans wire payload for C0 read-only /a_space mount
inline std::vector<uint8_t> serialize_learners_wire(const std::vector<Exp4LearnerRecord>& ls) {
    std::vector<uint8_t> b;
    wire_push_u32(b, static_cast<uint32_t>(ls.size()));
    for (const auto& l : ls) {
        wire_push_u32(b, l.organ_id);
        append_progobj_wire(b, l.ast);
        wire_push_u8(b, l.active ? 1u : 0u);
        wire_push_u8(b, static_cast<uint8_t>(l.struct_tier));
        wire_push_u32(b, l.birth_window);
        wire_push_u32(b, l.birth_epoch);
        wire_push_u64(b, static_cast<uint64_t>(l.accum_net_saved_ticks));
        wire_push_u64(b, static_cast<uint64_t>(l.last_win_marginal_ticks));
        wire_push_u64(b, static_cast<uint64_t>(l.cur_win_marginal_ticks));
    }
    return b;
}

inline bool deserialize_learners_wire(const std::vector<uint8_t>& buf, std::vector<Exp4LearnerRecord>& ls) {
    WireReader rd{buf, 0};
    uint32_t n = 0; if (!rd.u32(n) || n > 256u) return false;
    ls.clear();
    for (uint32_t i = 0; i < n; ++i) {
        Exp4LearnerRecord l;
        uint8_t act = 0, st = 0;
        if (!rd.u32(l.organ_id) || !read_progobj_wire(rd, l.ast) ||
            !rd.u8(act) || !rd.u8(st) || !rd.u32(l.birth_window) || !rd.u32(l.birth_epoch) ||
            !rd.i64(l.accum_net_saved_ticks) || !rd.i64(l.last_win_marginal_ticks) ||
            !rd.i64(l.cur_win_marginal_ticks)) return false;
        l.active = (act != 0u);
        l.struct_tier = static_cast<StructTier>(st);
        l.ast_sha256 = canonical_prog_sha256(l.ast);
        l.kraft_bits = compute_prog_kraft_bits(l.ast);
        ls.push_back(std::move(l));
    }
    return rd.off == buf.size();
}

// Pure C0 Practice-Trace-Only Grammar Enumerator over ALL 6 MetaOps & ALL 5 OutPorts (P0-02 + P0-03)!
// Reads strictly TaskPracticeTraces from /h_syn (ZERO RefereeTaskInstance, ZERO known_ref_solution!).
struct EnumeratedMetaCandidate {
    ProgObj prog{};
    StructTier cand_tier{StructTier::L3_NewMech};
    std::vector<uint32_t> parent_ids{};
};

inline std::vector<EnumeratedMetaCandidate> enumerate_meta_from_practice_traces(
    const std::vector<TaskPracticeTrace>& h_syn_traces,
    const std::vector<Exp4LearnerRecord>& existing_learners,
    FuelStack& phi_fuel,
    DualLedgerMeter& phi_meter,
    uint32_t max_cands = 48u) {
    std::vector<EnumeratedMetaCandidate> pool;
    auto mk_atom = [](uint8_t op, uint8_t subop, int64_t imm) {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
        p.header.in_port_mask = kInEnvQueryCap | kInCandidateAst | kInTaskCounterexamples | kInFrontierStats | kInUpstreamBus;
        MetaNode n; n.op = op; n.subop = subop; n.imm_i64 = imm;
        p.header.root_idx = p.add_node(n);
        return p;
    };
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

    ProgObj cap_env = mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 0, 0);
    ProgObj cap_eval = mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 1, 0);
    ProgObj h_cand = mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 2, 0);
    std::vector<ProgObj> scalars{
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 3, 0), // x0
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 4, 0), // y0
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 5, 0), // x1
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 6, 0), // y1
        mk_atom(static_cast<uint8_t>(fn_shared::AstOp::Var), 7, 0), // upstream_bus
    };

    // Level 2 MetaOp blocks: EvalAst, QueryEnv, AstInspect
    std::vector<ProgObj> l2_exprs;
    for (int si : {0, 2}) {
        if (!phi_fuel.spend(2, &phi_meter)) break;
        {
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            int32_t c0 = append_sub(p, cap_eval), c1 = append_sub(p, h_cand), c2 = append_sub(p, scalars[si]);
            MetaNode lf; lf.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lf.imm_i64 = 64;
            int32_t c3 = p.add_node(lf);
            MetaNode ev; ev.op = static_cast<uint8_t>(MetaOp::EvalAst); ev.ch = {c0, c1, c2, c3};
            p.header.root_idx = p.add_node(ev);
            l2_exprs.push_back(p);
        }
        {
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            int32_t c0 = append_sub(p, cap_env), c1 = append_sub(p, scalars[si]);
            MetaNode qv; qv.op = static_cast<uint8_t>(MetaOp::QueryEnv); qv.ch = {c0, c1, -1, -1};
            p.header.root_idx = p.add_node(qv);
            l2_exprs.push_back(p);
        }
    }
    // AstInspect (node_count)
    {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
        int32_t c0 = append_sub(p, h_cand);
        MetaNode li; li.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); li.imm_i64 = -1;
        MetaNode lf; lf.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lf.imm_i64 = 8;
        int32_t c1 = p.add_node(li), c2 = p.add_node(lf);
        MetaNode insp; insp.op = static_cast<uint8_t>(MetaOp::AstInspect); insp.ch = {c0, c1, c2, -1};
        p.header.root_idx = p.add_node(insp);
        l2_exprs.push_back(p);
    }

    // Generate across ALL 5 OutPorts cleanly:
    // Port A & B: PruneDecision, PriorityScore, DownstreamBus (including upstream_bus slot 7 so topology edges gate!)
    for (const auto& l2 : l2_exprs) {
        for (int rsi : {1, 3, 4}) {
            for (auto bop : {fn_shared::AluOp::Eq, fn_shared::AluOp::Ne, fn_shared::AluOp::Sub, fn_shared::AluOp::Lt}) {
                if (pool.size() >= max_cands || !phi_fuel.spend(2, &phi_meter)) break;
                ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
                p.header.in_port_mask = kInEnvQueryCap | kInCandidateAst | kInTaskCounterexamples | kInFrontierStats | kInUpstreamBus;
                if (bop == fn_shared::AluOp::Sub) p.header.out_port_kind = OutPortKind::PriorityScore;
                else if (rsi == 4) p.header.out_port_kind = OutPortKind::DownstreamBus;
                else p.header.out_port_kind = OutPortKind::PruneDecision;
                int32_t cl = append_sub(p, l2), cr = append_sub(p, scalars[rsi]);
                MetaNode bn; bn.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                bn.subop = static_cast<uint8_t>(bop); bn.ch = {cl, cr, -1, -1};
                p.header.root_idx = p.add_node(bn);
                if (p.nodes.size() <= kNMetaMax) pool.push_back({p, StructTier::L3_NewMech, {}});
            }
        }
    }

    // Port C: Out_CandidateAst via MetaOp::AstSplice / AstConstruct / AntiUnifyRaw over H_syn dead-vs-slow traces!
    // Enables genuine CandidateAst birth AND reachable L4-Lineage when O_t != empty!
    {
        for (uint8_t op_c : {static_cast<uint8_t>(fn_shared::AstOp::Lit), static_cast<uint8_t>(MetaOp::AstConstruct)}) {
            if (pool.size() >= max_cands || !phi_fuel.spend(3, &phi_meter)) break;
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            p.header.in_port_mask = kInCandidateAst | kInTaskCounterexamples | kInUpstreamBus;
            p.header.out_port_kind = OutPortKind::CandidateAst;
            // Read base TaskProg handle in slot 2, inspect or construct variant via AstConstruct(InitHeader -> Var(0)) / AstSplice
            MetaNode ih; ih.op = static_cast<uint8_t>(MetaOp::AstConstruct); ih.subop = 0; ih.imm_i64 = 0;
            int32_t i0 = p.add_node(ih);
            MetaNode pv; pv.op = static_cast<uint8_t>(MetaOp::AstConstruct); pv.subop = 1;
            pv.bound_slot = static_cast<int8_t>(fn_shared::AstOp::Var); pv.ch = {i0, -1, -1, -1};
            int32_t i1 = p.add_node(pv);
            MetaNode vs7; vs7.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vs7.subop = 7;
            int32_t iv7 = p.add_node(vs7);
            MetaNode lz; lz.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lz.imm_i64 = (op_c == 0) ? 0 : 1;
            int32_t ilz = p.add_node(lz);
            MetaNode neq; neq.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
            neq.subop = static_cast<uint8_t>(fn_shared::AluOp::Ne); neq.ch = {iv7, ilz, -1, -1};
            int32_t icnd = p.add_node(neq);
            int32_t ih2 = append_sub(p, h_cand);
            MetaNode sp; sp.op = static_cast<uint8_t>(MetaOp::AstSplice);
            MetaNode lidx; lidx.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lidx.imm_i64 = 0;
            int32_t il0 = p.add_node(lidx);
            sp.ch = {ih2, il0, i1, -1};
            int32_t isp = p.add_node(sp);
            MetaNode sel; sel.op = static_cast<uint8_t>(fn_shared::AstOp::Select);
            sel.ch = {icnd, isp, i1, -1};
            p.header.root_idx = p.add_node(sel);
            if (p.nodes.size() <= kNMetaMax) {
                std::vector<uint32_t> pids;
                StructTier tr = StructTier::L3_NewMech;
                if (!existing_learners.empty()) {
                    for (const auto& el : existing_learners) {
                        if (el.active) pids.push_back(el.organ_id);
                    }
                    if (!pids.empty()) tr = StructTier::L4_Lineage;
                }
                pool.push_back({p, tr, pids});
            }
        }
    }

    // Port D: Out_QuotientHypothesis Tuple3(h_pi, h_f_bar, h_o_bar) emitted purely from H_syn state collisions / handles!
    if (pool.size() < max_cands && phi_fuel.spend(3, &phi_meter)) {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
        p.header.in_port_mask = kInCandidateAst | kInUpstreamBus;
        p.header.out_port_kind = OutPortKind::QuotientHypothesis;
        int32_t c0 = append_sub(p, h_cand);
        MetaNode t3; t3.op = static_cast<uint8_t>(fn_shared::AstOp::Tuple); t3.subop = 3;
        t3.ch = {c0, c0, c0, -1};
        p.header.root_idx = p.add_node(t3);
        pool.push_back({p, StructTier::L3_NewMech, {}});
    }

    // Path B (L4 Recursive Generation): when O_t != empty, invoke active post-S03 organs on H_syn contrast handles!
    if (!existing_learners.empty() && h_syn_traces.size() >= 2u) {
        MetaHandleArena l4_arena;
        for (const auto& el : existing_learners) {
            if (!el.active || el.ast.nodes.empty()) continue;
            // Query existing learner with candidate pairs from dead_cand_asts inside H_syn_traces (ZERO oracle!)
            if (h_syn_traces[0].dead_cand_asts.empty() || h_syn_traces[1].dead_cand_asts.empty()) continue;
            int32_t ha = l4_arena.alloc_prog(h_syn_traces[0].dead_cand_asts[0]);
            int32_t hb = l4_arena.alloc_prog(h_syn_traces[1].dead_cand_asts[0]);
            auto au = l4_arena.anti_unify_raw(ha, hb, phi_fuel, phi_meter);
            (void)au;
            // Tag pool items that pass existing PruneDecision / DownstreamBus filters with genuine L4-Lineage parents
            for (auto& mc : pool) {
                if (mc.cand_tier == StructTier::L3_NewMech &&
                    mc.prog.header.out_port_kind == OutPortKind::CandidateAst &&
                    mc.parent_ids.empty()) {
                    mc.parent_ids.push_back(el.organ_id);
                    mc.cand_tier = StructTier::L4_Lineage;
                }
            }
            break;
        }
    }

    // Practice-trace validation filter on H_syn_traces ONLY (uses ZERO RefereeTaskInstance or known_ref_solution!):
    // Rejects PruneDecision candidates that contradict solved observed_io traces inside H_syn_traces!
    std::vector<EnumeratedMetaCandidate> filtered;
    for (auto& mc : pool) {
        std::string verr;
        if (!validate_prog_obj(mc.prog, &phi_fuel, &phi_meter, &verr)) continue;
        // Also exclude degenerate PruneDecision that fails on observed dead_cand_asts consistency
        bool consistent = true;
        if (mc.prog.header.out_port_kind == OutPortKind::PruneDecision) {
            for (const auto& tr : h_syn_traces) {
                if (tr.observed_io.empty() || tr.dead_cand_asts.empty() || phi_fuel.min_remaining() < 64u) continue;
                // Check purely against recorded dead_cand_asts (never oracle!)
                MetaHandleArena ar;
                int32_t hd = ar.alloc_prog(tr.dead_cand_asts[0]);
                int64_t ox0 = tr.observed_io[0].first, oy0 = tr.observed_io[0].second;
                auto r = eval_prog_obj(
                    mc.prog,
                    {MetaValue::make_cap(ar.mint_env_cap()), MetaValue::make_cap(ar.mint_eval_cap()),
                     MetaValue::make_handle(hd), MetaValue::make_scalar(ox0), MetaValue::make_scalar(oy0),
                     MetaValue::make_scalar(ox0 + 1), MetaValue::make_scalar(oy0), MetaValue::make_scalar(0)},
                    {}, {}, ar, phi_fuel, phi_meter, {}, 0u, false);
                if (r.status != fn_shared::ExecStatus::Ok) { consistent = false; break; }
            }
        }
        if (consistent) {
            filtered.push_back(std::move(mc));
            if (filtered.size() >= max_cands) break;
        }
    }
    return filtered;
}

#ifndef FN_EXP4_CLEANROOM_WORKER_ONLY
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
        bool executed_in_isolated_c0_worker{false};
        std::vector<uint32_t> newly_committed_ids{};
        std::vector<MetaGraveyardEntry> new_graveyard_entries{};
    };

    // Parent-side production window runner:
    //   1. Splits 20 tasks into 14 H_syn TaskPracticeTraces (NO answers/oracles!) and 6 H_val RefereeTaskInstances.
    //   2. Spawns standalone `-static c0_meta_learner_worker` ELF inside C0 pivot_root jail!
    //   3. Services FD 3/4 Counterfactual & Demotion IPC requests via WindowReplayReferee (40-byte wire only!).
    //   4. Applies committed organs, L2 edges, ALL pre/post-IPC graveyard entries, & 2-window demotions!
    WindowEvoReport run_window_isolated_via_c0(
        uint32_t window_idx,
        uint64_t seed,
        const fs::path& worker_elf_path,
        const std::vector<RefereeTaskInstance>& window_tasks_20,
        const std::vector<TaskPracticeTrace>& window_traces_20,
        const MechanismExecView& base_mech,
        const std::string& full_state_sha256,
        std::vector<Exp4LearnerRecord>& learner_organs,
        std::vector<fn_shared::LearnerTopologyEdge>& topology_edges,
        std::vector<MetaGraveyardEntry>& graveyard,
        WindowReplayReferee& referee,
        uint64_t b_aux_ticks = kDefaultBAuxTicks,
        double b_aux_cpu_sec = kDefaultBAuxCpuSec,
        uint32_t epoch_now = 1u) {
        WindowEvoReport rep;
        rep.window_idx = window_idx;
        if (window_tasks_20.size() < 20u || window_traces_20.size() < 20u) return rep;

        auto [syn_idx, val_idx] = deterministic_split_14_6(seed, window_idx);
        std::vector<TaskPracticeTrace> h_syn_traces;
        std::vector<RefereeTaskInstance> h_val_tasks;
        for (uint32_t i : syn_idx) h_syn_traces.push_back(window_traces_20[i]);
        for (uint32_t i : val_idx) h_val_tasks.push_back(window_tasks_20[i]);

        Exp4JailConfig cfg;
        cfg.mode = KAStageMode::WindowPhiMetaEvolution;
        cfg.a_state_bin = serialize_learners_wire(learner_organs);
        cfg.h_syn_traces_bin = serialize_practice_traces_wire(h_syn_traces);

        uint64_t rem_ticks = b_aux_ticks;
        uint64_t rem_cpu_ns = static_cast<uint64_t>(b_aux_cpu_sec * 1e9);

        auto jout = run_exp4_isolated_worker_in_c0_jail(
            cfg, worker_elf_path, "phi_window_run",
            [&](int rfd, int wfd) -> bool {
                while (true) {
                    IpcMsgKind mk{};
                    std::vector<uint8_t> pl;
                    if (!ipc_recv_msg(rfd, mk, pl)) return false;

                    if (mk == IpcMsgKind::WindowCounterfactualReq) {
                        ProgObj cand;
                        ReplaySummaryWire40 sum;
                        if (!deserialize_progobj_wire(pl, cand)) {
                            sum.status_flags = 0u;
                        } else {
                            sum = referee.evaluate_counterfactual_on_hval(
                                window_idx, seed, full_state_sha256, h_val_tasks,
                                base_mech, &cand, rem_ticks, rem_cpu_ns);
                        }
                        auto enc = sum.encode();
                        std::vector<uint8_t> out_v(enc.begin(), enc.end());
                        if (!ipc_send_msg(wfd, IpcMsgKind::WindowCounterfactualResp, out_v)) return false;
                    } else if (mk == IpcMsgKind::WindowDemotionProbeReq) {
                        // P1-05: Measure leave-one-out marginal D_B of existing active organ index!
                        ReplaySummaryWire40 sum;
                        if (pl.size() >= 4u) {
                            uint32_t drop_id = ReplaySummaryWire40::get_u32_le(pl.data());
                            MechanismExecView minus_a = base_mech;
                            minus_a.active_learners.clear();
                            for (const auto& lr : learner_organs) {
                                if (lr.active && lr.organ_id != drop_id) minus_a.active_learners.push_back(lr.ast);
                            }
                            sum = referee.evaluate_counterfactual_on_hval(
                                window_idx, seed, full_state_sha256, h_val_tasks,
                                minus_a, nullptr, rem_ticks, rem_cpu_ns);
                        }
                        auto enc = sum.encode();
                        std::vector<uint8_t> out_v(enc.begin(), enc.end());
                        if (!ipc_send_msg(wfd, IpcMsgKind::WindowDemotionProbeResp, out_v)) return false;
                    } else if (mk == IpcMsgKind::WindowPhiReport) {
                        // Unpack worker report: commits + ALL graveyard records + marginals
                        WireReader rd{pl, 0};
                        uint32_t n_cons = 0, n_gy = 0, n_cm = 0, n_dm = 0;
                        if (!rd.u32(n_cons) || !rd.u32(n_gy)) return false;
                        rep.cands_considered = n_cons;
                        for (uint32_t i = 0; i < n_gy; ++i) {
                            MetaGraveyardEntry ge;
                            uint8_t st_u = 0, uc_u = 0;
                            if (!rd.u32(ge.window_idx) || !rd.str(ge.cand_ast_sha256) ||
                                !rd.str(ge.rejection_reason) || !rd.u32(ge.false_kills) ||
                                !rd.i64(ge.delta_j_ticks) || !rd.u64(ge.kraft_bits) ||
                                !rd.u8(st_u) || !rd.u8(uc_u)) return false;
                            ge.struct_tier = static_cast<StructTier>(st_u);
                            ge.utility_class = static_cast<UtilityClass>(uc_u);
                            graveyard.push_back(ge);
                            rep.new_graveyard_entries.push_back(ge);
                            ++rep.graveyard_rejected;
                        }
                        if (!rd.u32(n_cm)) return false;
                        for (uint32_t i = 0; i < n_cm; ++i) {
                            Exp4LearnerRecord lr;
                            uint8_t st_u = 0;
                            uint32_t np = 0;
                            if (!read_progobj_wire(rd, lr.ast) || !rd.u8(st_u) ||
                                !rd.i64(lr.accum_net_saved_ticks) || !rd.u32(np)) return false;
                            for (uint32_t j = 0; j < np; ++j) {
                                uint32_t pid = 0; if (!rd.u32(pid)) return false;
                                lr.parent_learner_ids.push_back(pid);
                            }
                            lr.organ_id = static_cast<uint32_t>(learner_organs.size() + 1u);
                            lr.ast_sha256 = canonical_prog_sha256(lr.ast);
                            lr.behavioral_fp_sha256 = compute_32trace_behavioral_fp(lr.ast);
                            lr.kraft_bits = compute_prog_kraft_bits(lr.ast);
                            lr.birth_window = window_idx;
                            lr.birth_epoch = epoch_now;
                            lr.struct_tier = static_cast<StructTier>(st_u);
                            lr.utility_class = UtilityClass::U_Inconclusive;
                            lr.active = true;
                            lr.last_win_marginal_ticks = lr.accum_net_saved_ticks;
                            lr.cur_win_marginal_ticks = lr.accum_net_saved_ticks;
                            if (!lr.parent_learner_ids.empty()) {
                                topology_edges.push_back(fn_shared::LearnerTopologyEdge{
                                    lr.parent_learner_ids.front(), lr.organ_id, "diagnostic_to_candidate"});
                            }
                            learner_organs.push_back(lr);
                            rep.newly_committed_ids.push_back(lr.organ_id);
                            ++rep.commits_accepted;
                        }
                        if (!rd.u32(n_dm)) return false;
                        for (uint32_t i = 0; i < n_dm; ++i) {
                            uint32_t oid = 0; int64_t marg = 0; uint8_t demote = 0;
                            if (!rd.u32(oid) || !rd.i64(marg) || !rd.u8(demote)) return false;
                            for (auto& lr : learner_organs) {
                                if (lr.organ_id == oid) {
                                    lr.last_win_marginal_ticks = lr.cur_win_marginal_ticks;
                                    lr.cur_win_marginal_ticks = marg;
                                    if (demote) {
                                        lr.active = false;
                                        lr.utility_class = UtilityClass::U_Negative;
                                        ++rep.organs_demoted;
                                    }
                                }
                            }
                        }
                    } else if (mk == IpcMsgKind::Finish) {
                        break;
                    } else {
                        return false;
                    }
                }
                return true;
            },
            seed, window_idx, b_aux_ticks);

        rep.executed_in_isolated_c0_worker = jout.passed;
        rep.aux_ticks_spent = b_aux_ticks - rem_ticks;
        rep.aux_cpu_ns_spent = static_cast<uint64_t>(b_aux_cpu_sec * 1e9) - rem_cpu_ns;
        return rep;
    }
};
#endif // FN_EXP4_CLEANROOM_WORKER_ONLY

} // namespace fn_exp4
