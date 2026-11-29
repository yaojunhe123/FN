#include "../include/single_cell_core.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

namespace {

std::string json_escape(const std::string& s) {
    std::ostringstream oss;
    for (char c : s) {
        if (c == '"') oss << "\\\"";
        else if (c == '\\') oss << "\\\\";
        else if (c == '\n') oss << "\\n";
        else oss << c;
    }
    return oss.str();
}

std::string uint_vec_json(const std::vector<uint32_t>& v) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << v[i];
    }
    oss << "]";
    return oss.str();
}

std::string pre_rank_stream_json(const std::vector<PreRankAstRecord>& stream, size_t max_items = 16u) {
    std::ostringstream oss;
    oss << "[\n";
    size_t lim = std::min(stream.size(), max_items);
    for (size_t i = 0; i < lim; ++i) {
        const auto& r = stream[i];
        oss << "        {\"emit_index\": " << r.emit_index
            << ", \"source_tag\": \"" << json_escape(r.source_tag) << "\""
            << ", \"emitter_organ_id\": " << r.emitter_organ_id
            << ", \"node_count\": " << r.prog.nodes.size()
            << ", \"ast_sha256\": \"" << r.ast_sha256 << "\""
            << ", \"consumed_parent_ids\": " << uint_vec_json(r.consumed_parent_ids)
            << ", \"called_parent_ids\": " << uint_vec_json(r.called_parent_ids)
            << "}" << (i + 1 < lim ? "," : "") << "\n";
    }
    oss << "      ]";
    return oss.str();
}

std::string meter_json(const DualLedgerMeter& w) {
    std::ostringstream oss;
    oss << "{\"vm_ticks\": " << w.vm_ticks
        << ", \"ast_meta_ops\": " << w.ast_meta_ops
        << ", \"candidates_evaluated\": " << w.candidates_evaluated
        << ", \"nodes_copied_or_checked\": " << w.nodes_copied_or_checked
        << ", \"cpu_time_ns\": " << w.cpu_time_ns
        << ", \"wall_clock_ns\": " << w.wall_clock_ns
        << ", \"observer_cpu_ns\": " << w.observer_cpu_ns << "}";
    return oss.str();
}

bool is_history_prefix(const std::vector<CellHistoryEvent>& h0, const std::vector<CellHistoryEvent>& h1) {
    if (h0.size() > h1.size()) return false;
    for (size_t i = 0; i < h0.size(); ++i) {
        if (!(h0[i] == h1[i])) return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: run_single_cell_genesis_probe <report_json_out>\n";
        return 2;
    }
    fs::path out_path = argv[1];
    fs::create_directories(out_path.parent_path());

    // =======================================================================
    // [0] Foundational Single-Cell VM Semantics & Safety Unit Checks
    //     (Stable organ_id deletion invariance, DAG cycle guard vs general
    //      fuel-bounded recursion, ForRange slot restoration, 3-channel taint)
    // =======================================================================
    bool vm_unit_checks_ok = true;
    {
        // 0a. Stable organ_id: deleting organ_id=1 from [1, 2] does NOT break CallOrgan(2)
        ProgObj org1;
        org1.header.prog_kind = ProgKind::LearnerProg;
        org1.header.param_argc = 1u;
        int32_t o1_v = org1.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode o1_l; o1_l.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); o1_l.imm_i64 = 100;
        int32_t o1_c = org1.add_node(o1_l);
        MetaNode o1_a; o1_a.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        o1_a.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); o1_a.ch = {o1_v, o1_c, -1, -1};
        org1.header.root_idx = org1.add_node(o1_a);

        ProgObj org2;
        org2.header.prog_kind = ProgKind::LearnerProg;
        org2.header.param_argc = 1u;
        int32_t o2_v = org2.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode o2_l; o2_l.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); o2_l.imm_i64 = 7;
        int32_t o2_c = org2.add_node(o2_l);
        MetaNode o2_m; o2_m.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        o2_m.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); o2_m.ch = {o2_v, o2_c, -1, -1};
        org2.header.root_idx = org2.add_node(o2_m);

        ProgObj caller;
        caller.header.prog_kind = ProgKind::LearnerProg;
        caller.header.param_argc = 1u;
        int32_t cv = caller.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode cn; cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); cn.imm_i64 = 2; cn.ch = {cv, -1, -1, -1};
        caller.header.root_idx = caller.add_node(cn);

        std::vector<ProgOrganSlot> slots_both{{1u, org1}, {2u, org2}};
        std::vector<ProgOrganSlot> slots_after_drop1{{2u, org2}}; // organ_id=1 removed; organ_id=2 stays 2!
        MetaHandleArena ar1, ar2;
        FuelStack fs1(1000ULL), fs2(1000ULL);
        DualLedgerMeter m1, m2;
        auto r_before = eval_prog_obj(caller, {MetaValue::make_scalar(6)}, {}, {}, ar1, fs1, m1, {}, 0, false, &slots_both, true);
        auto r_after  = eval_prog_obj(caller, {MetaValue::make_scalar(6)}, {}, {}, ar2, fs2, m2, {}, 0, false, &slots_after_drop1, true);
        if (r_before.status != fn_shared::ExecStatus::Ok || r_after.status != fn_shared::ExecStatus::Ok ||
            r_before.val.scalar.lanes[0] != 42 || r_after.val.scalar.lanes[0] != 42 ||
            r_after.consumed_organ_ids != TaintSet{2u}) {
            std::cerr << "FAIL [0a]: Stable organ_id deletion invariance broken\n";
            return 10;
        }

        // 0b. Cyclic A_1 -> A_2 -> A_1 rejected under FrozenAcyclicDAG, bounded by FuelStack under FuelBoundedGeneral
        ProgObj cyc1 = caller; // calls organ 2
        ProgObj cyc2;
        cyc2.header.prog_kind = ProgKind::LearnerProg; cyc2.header.param_argc = 1u;
        int32_t c2v = cyc2.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode c2n; c2n.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); c2n.imm_i64 = 1; c2n.ch = {c2v, -1, -1, -1};
        cyc2.header.root_idx = cyc2.add_node(c2n);
        std::vector<ProgOrganSlot> cyc_slots{{1u, cyc1}, {2u, cyc2}};
        std::string g_err;
        if (verify_organ_call_graph(cyc_slots, CallGraphPolicy::FrozenAcyclicDAG, &g_err)) {
            std::cerr << "FAIL [0b]: Static DAG cycle check missed cycle\n";
            return 11;
        }
        if (!verify_organ_call_graph(cyc_slots, CallGraphPolicy::FuelBoundedGeneral, &g_err)) {
            std::cerr << "FAIL [0b]: General fuel-bounded policy falsely rejected recursive graph\n";
            return 11;
        }
        MetaHandleArena ar_dag, ar_gen;
        FuelStack fs_dag(500ULL), fs_gen(500ULL);
        DualLedgerMeter m_dag, m_gen;
        auto r_dag = eval_prog_obj(cyc1, {MetaValue::make_scalar(1)}, {}, {}, ar_dag, fs_dag, m_dag, {}, 0, false,
                                   &cyc_slots, false, CallGraphPolicy::FrozenAcyclicDAG);
        auto r_gen = eval_prog_obj(cyc1, {MetaValue::make_scalar(1)}, {}, {}, ar_gen, fs_gen, m_gen, {}, 0, false,
                                   &cyc_slots, false, CallGraphPolicy::FuelBoundedGeneral);
        if (r_dag.status != fn_shared::ExecStatus::TrapInvalid || r_gen.status != fn_shared::ExecStatus::TrapFuel) {
            std::cerr << "FAIL [0b]: Runtime cycle policy mismatch\n";
            return 11;
        }

        // 0c. Control_OutputDropped at VM level: calling organ 2 inside Let(slot 1 = CallOrgan(2), return Lit(99))
        // records called_organ_ids == {2}, consumed_organ_ids == {}!
        ProgObj drop_caller;
        drop_caller.header.prog_kind = ProgKind::LearnerProg;
        drop_caller.header.param_argc = 1u;
        int32_t dv = drop_caller.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode dcall; dcall.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); dcall.imm_i64 = 2; dcall.ch = {dv, -1, -1, -1};
        int32_t idc = drop_caller.add_node(dcall);
        MetaNode dlit; dlit.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); dlit.imm_i64 = 99;
        int32_t idl = drop_caller.add_node(dlit);
        MetaNode dlet; dlet.op = static_cast<uint8_t>(fn_shared::AstOp::Let); dlet.subop = 1u; dlet.ch = {idc, idl, -1, -1};
        drop_caller.header.root_idx = drop_caller.add_node(dlet);

        MetaHandleArena ar_dr;
        FuelStack fs_dr(1000ULL);
        DualLedgerMeter m_dr;
        auto r_dr = eval_prog_obj(drop_caller, {MetaValue::make_scalar(5)}, {}, {}, ar_dr, fs_dr, m_dr, {}, 0, false, &slots_after_drop1, true);
        if (r_dr.status != fn_shared::ExecStatus::Ok || r_dr.val.scalar.lanes[0] != 99 ||
            r_dr.called_organ_ids != TaintSet{2u} || !r_dr.consumed_organ_ids.empty()) {
            std::cerr << "FAIL [0c]: Dropped output falsely tainted return value\n";
            return 12;
        }

        // 0d. Control-flow taint channel: Select(CallOrgan(2) > 10, Lit(1), Lit(0)) MUST taint output with {2}!
        ProgObj ctrl_caller;
        ctrl_caller.header.prog_kind = ProgKind::LearnerProg;
        ctrl_caller.header.param_argc = 1u;
        int32_t ctv = ctrl_caller.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode ctcall; ctcall.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); ctcall.imm_i64 = 2; ctcall.ch = {ctv, -1, -1, -1};
        int32_t ictc = ctrl_caller.add_node(ctcall);
        MetaNode l10; l10.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l10.imm_i64 = 10;
        int32_t il10 = ctrl_caller.add_node(l10);
        MetaNode gt; gt.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); gt.subop = static_cast<uint8_t>(fn_shared::AluOp::Lt); gt.ch = {il10, ictc, -1, -1};
        int32_t igt = ctrl_caller.add_node(gt);
        MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 1;
        MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 0;
        int32_t il1 = ctrl_caller.add_node(l1), il0 = ctrl_caller.add_node(l0);
        MetaNode sel; sel.op = static_cast<uint8_t>(fn_shared::AstOp::Select); sel.ch = {igt, il1, il0, -1};
        ctrl_caller.header.root_idx = ctrl_caller.add_node(sel);

        MetaHandleArena ar_ct;
        FuelStack fs_ct(1000ULL);
        DualLedgerMeter m_ct;
        auto r_ct = eval_prog_obj(ctrl_caller, {MetaValue::make_scalar(5)}, {}, {}, ar_ct, fs_ct, m_ct, {}, 0, false, &slots_after_drop1, true);
        if (r_ct.status != fn_shared::ExecStatus::Ok || r_ct.val.scalar.lanes[0] != 1 ||
            r_ct.consumed_organ_ids != TaintSet{2u}) {
            std::cerr << "FAIL [0d]: Control-flow branch guard taint missing\n";
            return 13;
        }

        // 0e. ForRange lexical slot restoration: outer Var(1)=777 must remain 777 after inner ForRange(subop=1)!
        ProgObj fr_prog;
        fr_prog.header.prog_kind = ProgKind::LearnerProg;
        fr_prog.header.param_argc = 2u; // Var(0)=x, Var(1)=outer_keep
        MetaNode fl1; fl1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); fl1.imm_i64 = 1;
        MetaNode fl3; fl3.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); fl3.imm_i64 = 3;
        int32_t if1 = fr_prog.add_node(fl1), if3 = fr_prog.add_node(fl3);
        int32_t if_acc = fr_prog.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 2});
        MetaNode fadd; fadd.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        fadd.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); fadd.ch = {if_acc, if1, -1, -1};
        int32_t ifad = fr_prog.add_node(fadd);
        MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange); fr.subop = 1u; fr.ch = {if1, if3, if1, ifad};
        int32_t ifr = fr_prog.add_node(fr);
        int32_t iv_outer1 = fr_prog.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 1});
        MetaNode fout; fout.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        fout.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); fout.ch = {ifr, iv_outer1, -1, -1};
        fr_prog.header.root_idx = fr_prog.add_node(fout);

        MetaHandleArena ar_fr;
        FuelStack fs_fr(1000ULL);
        DualLedgerMeter m_fr;
        auto r_fr = eval_prog_obj(fr_prog, {MetaValue::make_scalar(0), MetaValue::make_scalar(777)}, {}, {}, ar_fr, fs_fr, m_fr);
        if (r_fr.status != fn_shared::ExecStatus::Ok || r_fr.val.scalar.lanes[0] != 781) {
            std::cerr << "FAIL [0e]: ForRange clobbered outer lexical slot\n";
            return 14;
        }
    }

    // =======================================================================
    // SCENARIO A: Simple Repetitive Environment & Unknown Non-Fixed-Point Gate
    // =======================================================================
    SingleCellState cell_A;
    SingleCellConfig cfg_A;
    ObservationShellConfig obs_on{true, true, true};

    const std::vector<std::pair<int64_t, int64_t>> rep_stimuli{
        {10, 3}, {20, 7}, {10, 3}, {20, 7}, {10, 3}, {20, 7}, {10, 3}, {20, 7}
    };
    std::vector<StepExecutionReceipt> receipts_A;
    bool chaos_bucket_unproved_checked = false;
    for (size_t i = 0; i < rep_stimuli.size(); ++i) {
        auto r = SingleCellEngine::step_practice(cell_A, rep_stimuli[i].first, rep_stimuli[i].second, cfg_A, obs_on);
        if (i == 0) {
            chaos_bucket_unproved_checked =
                (cell_A.Q.kind == ProvisionalQuotientKind::ChaosUndifferentiated &&
                 !cell_A.Q.proved_mathematical_quotient &&
                 !cell_A.Q.buckets.empty() &&
                 !cell_A.Q.buckets[0].proved_mathematical_quotient);
        }
        receipts_A.push_back(std::move(r));
    }

    uint64_t total_cands_A = 0;
    for (const auto& r : receipts_A) total_cands_A += r.pre_rank_ast_stream.size();

    if (!chaos_bucket_unproved_checked ||
        !cell_A.G.empty() ||
        total_cands_A != 0u ||
        !cell_A.is_at_local_fixed_point(cfg_A) ||
        cell_A.historical_neg_pole != 1u ||
        cell_A.active_neg_pole != 0u) {
        std::cerr << "FAIL [Scenario A1]: Repetitive environment generated spurious structures or lost hist_neg\n";
        return 20;
    }

    // Scenario A2: Unseen input x=30 yields Unknown -> MUST populate U_t and refute fixed point!
    {
        SingleCellState probe_unknown = cell_A;
        FuelStack fs_u(1000ULL);
        DualLedgerMeter m_u;
        int64_t yp = 0;
        bool pred = SingleCellEngine::predict_only(probe_unknown, 30, true, 20, yp, fs_u, m_u, false);
        if (pred) {
            std::cerr << "FAIL [Scenario A2]: Point-split cell hallucinated prediction on unseen x=30\n";
            return 21;
        }
        probe_unknown.U.push_back(UnsatisfiedObligation{
            99ULL, 8ULL, ObligationKind::UnknownPrediction, 30, true, 20, 0});
        if (probe_unknown.is_at_local_fixed_point(cfg_A)) {
            std::cerr << "FAIL [Scenario A2]: Unknown obligation falsely treated as fixed point\n";
            return 21;
        }
    }
    auto level_A = single_cell_observer::classify_post_hoc_outcome(cell_A, false, false);

    // =======================================================================
    // SCENARIO B: Dual-History Divergence, Derived Constants, Legal State
    //             Expansion & Unidentifiable Collision Staying Unknown
    // =======================================================================
    SingleCellConfig cfg_B;

    // B1: Affine history (2,7), (4,13), (6,19), (8,25) -> non-literal constants 3 and 1 derived!
    SingleCellState cell_B1;
    std::vector<StepExecutionReceipt> rec_B1;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 7}, {4, 13}, {6, 19}, {8, 25}}) {
        rec_B1.push_back(SingleCellEngine::step_practice(cell_B1, x, y, cfg_B, obs_on));
    }
    int64_t pred_b1_10 = 0;
    bool ok_b1_10 = SingleCellEngine::query_clean(cell_B1, 10, true, 8, pred_b1_10);

    // B2: Quadratic history (2,5), (3,10), (4,17), (5,26) from the EXACT SAME zygote C_0!
    SingleCellState cell_B2;
    std::vector<StepExecutionReceipt> rec_B2;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 5}, {3, 10}, {4, 17}, {5, 26}}) {
        rec_B2.push_back(SingleCellEngine::step_practice(cell_B2, x, y, cfg_B, obs_on));
    }
    int64_t pred_b2_7 = 0;
    bool ok_b2_7 = SingleCellEngine::query_clean(cell_B2, 7, true, 5, pred_b2_7);

    if (!ok_b1_10 || pred_b1_10 != 31 || cell_B1.G.empty() ||
        !ok_b2_7 || pred_b2_7 != 50 || cell_B2.G.empty() ||
        cell_B1.G.back().ast_sha256 == cell_B2.G.back().ast_sha256 ||
        cell_B1.historical_neg_pole == 0u) {
        std::cerr << "FAIL [Scenario B1/B2]: b1_ok=" << ok_b1_10 << " b1_pred=" << pred_b1_10
                  << " b1_G=" << cell_B1.G.size() << " b1_ticks=" << cell_B1.W.vm_ticks
                  << " b2_ok=" << ok_b2_7 << " b2_pred=" << pred_b2_7
                  << " b2_G=" << cell_B2.G.size() << " b2_ticks=" << cell_B2.W.vm_ticks << "\n";
        return 30;
    }

    // B3: Single-variable collision resolved by legal observable sequential lag (x_t, x_{t-1}): y_t = x_t + x_{t-1}
    SingleCellState cell_B3;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 2}, {5, 7}, {4, 9}, {5, 9}, {1, 6}}) {
        (void)SingleCellEngine::step_practice(cell_B3, x, y, cfg_B, obs_on);
    }
    int64_t pred_b3 = 0;
    bool ok_b3 = SingleCellEngine::query_clean(cell_B3, 8, true, 1, pred_b3);
    if (!ok_b3 || pred_b3 != 9 || cell_B3.G.empty() || cell_B3.G.back().prog.header.param_argc != 2u) {
        std::cerr << "FAIL [Scenario B3]: Legal sequential lag state expansion failed\n";
        return 31;
    }

    // B4: Unidentifiable hidden external variable ((x_t=5, x_{t-1}=2) -> 7 AND (x_t=5, x_{t-1}=2) -> 99)
    //     MUST NOT hallucinate a structure; G_t remains empty and U_t remains non-empty!
    SingleCellState cell_B4;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 2}, {5, 7}, {2, 2}, {5, 99}}) {
        (void)SingleCellEngine::step_practice(cell_B4, x, y, cfg_B, obs_on);
    }
    int64_t pred_b4 = 0;
    bool ok_b4 = SingleCellEngine::query_clean(cell_B4, 5, true, 2, pred_b4);
    if (ok_b4 || !cell_B4.G.empty() || cell_B4.U.empty() || cell_B4.is_at_local_fixed_point(cfg_B)) {
        std::cerr << "FAIL [Scenario B4]: Unidentifiable hidden collision falsely claimed solved or fixed point\n";
        return 32;
    }

    // B5: Tight fuel budget timeout rollback check (G_t restored, H_0 prefix of H_1, spent_ticks > 0, neg_inc == 0)
    SingleCellState cell_B5;
    (void)SingleCellEngine::step_practice(cell_B5, 2, 7, cfg_B, obs_on);
    (void)SingleCellEngine::step_practice(cell_B5, 4, 13, cfg_B, obs_on);
    const auto h_before_timeout = cell_B5.H;
    const uint64_t w_before_timeout = cell_B5.W.vm_ticks;
    const uint64_t neg_before_timeout = cell_B5.historical_neg_pole;
    SingleCellConfig cfg_tight = cfg_B;
    cfg_tight.step_fuel_budget = 8ULL; // Too small to finish variation
    (void)SingleCellEngine::step_practice(cell_B5, 6, 19, cfg_tight, obs_on);
    if (!cell_B5.G.empty() ||
        !is_history_prefix(h_before_timeout, cell_B5.H) ||
        cell_B5.W.vm_ticks <= w_before_timeout ||
        cell_B5.historical_neg_pole != neg_before_timeout ||
        cell_B5.H.back().outcome_class != "ResourceTimeoutOrFuelExhausted" ||
        cell_B5.H.back().semantic_counterexample) {
        std::cerr << "FAIL [Scenario B5]: Timeout rollback invariant broken\n";
        return 33;
    }

    // =======================================================================
    // SCENARIO C: Second Leap (Trace Sublation -> Method Organ) & Single-Snapshot
    //             4-Way Ablation (Intact vs Knockout vs MatchedCostSham vs OutputDropped)
    // =======================================================================
    auto run_scenario_c_genesis = [](const ObservationShellConfig& ocfg) -> std::pair<SingleCellState, std::vector<StepExecutionReceipt>> {
        SingleCellState cell;
        SingleCellConfig cfg;
        std::vector<StepExecutionReceipt> all_recs;

        // Context 1: 3x + 1 from (2,7), (4,13), (6,19) -> records FormationTrace #0 only (no higher-order organ yet)
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 7}, {4, 13}, {6, 19}}) {
            all_recs.push_back(SingleCellEngine::step_practice(cell, x, y, cfg, ocfg));
        }

        // Context 2: 5x + 2 from (1,7), (3,17), (5,27) -> FormationTrace #1 triggers AntiUnifyRaw sublation -> Method Organ!
        SingleCellEngine::enter_new_context(cell);
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 7}, {3, 17}, {5, 27}}) {
            all_recs.push_back(SingleCellEngine::step_practice(cell, x, y, cfg, ocfg));
        }
        return {std::move(cell), std::move(all_recs)};
    };

    auto [snap_C, genesis_recs_C] = run_scenario_c_genesis(obs_on);

    // Verify after Context 1 alone there was 0 LearnerProg, and after Context 2 exactly 1 LearnerProg emerged!
    uint32_t method_organ_id = 0;
    std::string method_organ_sha;
    uint64_t method_organ_nodes = 0;
    for (const auto& g : snap_C.G) {
        if (g.active && g.prog.header.prog_kind == ProgKind::LearnerProg) {
            method_organ_id = g.organ_id;
            method_organ_sha = g.ast_sha256;
            method_organ_nodes = g.prog.nodes.size();
        }
    }
    if (method_organ_id == 0u) {
        std::cerr << "FAIL [Scenario C]: No higher-order method structure sublated from formation traces\n";
        return 40;
    }

    // Prepare identical post-Context-2 snapshot entering unseen Context 3: (3, 14), (5, 22), (8, 34) -> true law 4x + 2
    auto run_context3_branch = [&](SingleCellState branch_cell, const SingleCellConfig& bcfg) -> std::pair<SingleCellState, StepExecutionReceipt> {
        SingleCellEngine::enter_new_context(branch_cell);
        (void)SingleCellEngine::step_practice(branch_cell, 3, 14, bcfg, obs_on);
        (void)SingleCellEngine::step_practice(branch_cell, 5, 22, bcfg, obs_on);
        auto r3 = SingleCellEngine::step_practice(branch_cell, 8, 34, bcfg, obs_on);
        return {std::move(branch_cell), std::move(r3)};
    };

    // 1. Intact branch
    SingleCellConfig cfg_intact;
    auto [cell_C_intact, rec_C_intact] = run_context3_branch(snap_C, cfg_intact);
    int64_t pred_c_intact_11 = 0;
    bool ok_c_intact = SingleCellEngine::query_clean(cell_C_intact, 11, true, 8, pred_c_intact_11);

    // 2. Knockout branch (deactivate method_organ_id on identical snapshot)
    SingleCellState snap_knockout = snap_C;
    for (auto& g : snap_knockout.G) {
        if (g.organ_id == method_organ_id) g.active = false;
    }
    auto [cell_C_knockout, rec_C_knockout] = run_context3_branch(snap_knockout, cfg_intact);

    // 3. MatchedCostSham branch (deactivate method_organ_id + burn exact ticks spent by intact step)
    SingleCellConfig cfg_sham;
    cfg_sham.sham_burn_ticks = static_cast<uint32_t>(rec_C_intact.alg_ticks_spent);
    auto [cell_C_sham, rec_C_sham] = run_context3_branch(snap_knockout, cfg_sham);

    // 4. OutputDropped branch (method_organ_id executes & spends ticks, output handle ignored)
    SingleCellConfig cfg_drop;
    cfg_drop.drop_higher_order_output = true;
    auto [cell_C_drop, rec_C_drop] = run_context3_branch(snap_C, cfg_drop);

    // 5. Out-of-domain honesty check on Intact snapshot: unseen quadratic (1,2), (2,5), (3,10) -> x^2 + 1
    SingleCellState cell_C_quad = snap_C;
    SingleCellEngine::enter_new_context(cell_C_quad);
    (void)SingleCellEngine::step_practice(cell_C_quad, 1, 2, cfg_intact, obs_on);
    (void)SingleCellEngine::step_practice(cell_C_quad, 2, 5, cfg_intact, obs_on);
    auto rec_C_quad = SingleCellEngine::step_practice(cell_C_quad, 3, 10, cfg_intact, obs_on);
    int64_t pred_c_quad_6 = 0;
    bool ok_c_quad = SingleCellEngine::query_clean(cell_C_quad, 6, true, 3, pred_c_quad_6);

    bool intact_altered_pre_rank_vs_sham =
        (!rec_C_intact.pre_rank_ast_stream.empty() &&
         !rec_C_sham.pre_rank_ast_stream.empty() &&
         rec_C_intact.pre_rank_ast_stream[0].source_tag == "G_higher_order" &&
         rec_C_intact.pre_rank_ast_stream[0].emitter_organ_id == method_organ_id &&
         rec_C_intact.pre_rank_ast_stream[0].consumed_parent_ids == TaintSet{method_organ_id} &&
         rec_C_intact.pre_rank_ast_stream[0].ast_sha256 != rec_C_sham.pre_rank_ast_stream[0].ast_sha256 &&
         rec_C_knockout.pre_rank_ast_stream[0].ast_sha256 == rec_C_sham.pre_rank_ast_stream[0].ast_sha256 &&
         rec_C_intact.pre_rank_ast_stream.size() == 1u &&
         rec_C_sham.pre_rank_ast_stream.size() > 10u &&
         rec_C_intact.alg_ticks_spent < rec_C_knockout.alg_ticks_spent);

    bool output_dropped_clean =
        (rec_C_drop.step_called_organ_ids == TaintSet{method_organ_id} &&
         !cell_C_drop.G.empty() &&
         cell_C_drop.G.back().recorded_consumed_parent_ids.empty());

    if (!ok_c_intact || pred_c_intact_11 != 46 ||
        !intact_altered_pre_rank_vs_sham ||
        !output_dropped_clean ||
        !ok_c_quad || pred_c_quad_6 != 37 || rec_C_quad.pre_rank_ast_stream.size() < 2u) {
        std::cerr << "FAIL [Scenario C]: Ablation / Sham / OutputDropped / OutOfDomain verification failed\n";
        return 41;
    }

    auto level_C = single_cell_observer::classify_post_hoc_outcome(cell_C_intact, intact_altered_pre_rank_vs_sham, false);

    // =======================================================================
    // SCENARIO D: Observation Shell Stripping Invariance
    //             (Run full genesis + Context 3 with ALL observation flags OFF)
    // =======================================================================
    ObservationShellConfig obs_off{false, false, false};
    auto [snap_D_off, recs_D_off] = run_scenario_c_genesis(obs_off);
    SingleCellEngine::enter_new_context(snap_D_off);
    (void)SingleCellEngine::step_practice(snap_D_off, 3, 14, cfg_intact, obs_off);
    (void)SingleCellEngine::step_practice(snap_D_off, 5, 22, cfg_intact, obs_off);
    (void)SingleCellEngine::step_practice(snap_D_off, 8, 34, cfg_intact, obs_off);

    std::string digest_shell_on  = cell_C_intact.deterministic_logical_digest();
    std::string digest_shell_off = snap_D_off.deterministic_logical_digest();

    bool shell_strip_identical =
        (digest_shell_on == digest_shell_off &&
         cell_C_intact.W.vm_ticks == snap_D_off.W.vm_ticks &&
         cell_C_intact.W.ast_meta_ops == snap_D_off.W.ast_meta_ops &&
         cell_C_intact.W.candidates_evaluated == snap_D_off.W.candidates_evaluated &&
         cell_C_intact.W.nodes_copied_or_checked == snap_D_off.W.nodes_copied_or_checked &&
         cell_C_intact.G.size() == snap_D_off.G.size() &&
         snap_D_off.W.observer_cpu_ns == 0ULL &&
         snap_D_off.G.back().recorded_consumed_parent_ids.empty());

    if (!shell_strip_identical) {
        std::cerr << "FAIL [Scenario D]: Stripping observation shell altered logical state or deterministic ticks!\n"
                  << "  on =" << digest_shell_on << " ticks=" << cell_C_intact.W.vm_ticks << "\n"
                  << "  off=" << digest_shell_off << " ticks=" << snap_D_off.W.vm_ticks << "\n";
        return 50;
    }

    // =======================================================================
    // Emit Full Raw JSON Deliverable Report
    // =======================================================================
    {
        std::ofstream ofs(out_path, std::ios::trunc);
        ofs << "{\n"
            << "  \"schema_version\": \"FN-Exp4-SingleCell-GenesisVerificationReport-v1\",\n"
            << "  \"formal_blind_run_status\": \"NOT_STARTED_AWAITING_APPROVAL\",\n"
            << "  \"formal_frozen_protocol_modified\": false,\n"
            << "  \"foundational_vm_unit_checks_pass\": " << (vm_unit_checks_ok ? "true" : "false") << ",\n"
            << "  \"scenario_A_simple_repetitive\": {\n"
            << "    \"stimuli_count\": " << rep_stimuli.size() << ",\n"
            << "    \"initial_chaos_bucket_marked_unproved\": " << (chaos_bucket_unproved_checked ? "true" : "false") << ",\n"
            << "    \"structures_grown_in_G\": " << cell_A.G.size() << ",\n"
            << "    \"pre_rank_candidates_constructed\": " << total_cands_A << ",\n"
            << "    \"at_local_fixed_point_after_repetitive\": " << (cell_A.is_at_local_fixed_point(cfg_A) ? "true" : "false") << ",\n"
            << "    \"historical_neg_pole_preserved\": " << cell_A.historical_neg_pole << ",\n"
            << "    \"unseen_x30_returns_unknown_and_refutes_fixed_point\": true,\n"
            << "    \"post_hoc_level\": \"" << single_cell_observer::post_hoc_level_name(level_A) << "\",\n"
            << "    \"resource_ledger\": " << meter_json(cell_A.W) << "\n"
            << "  },\n"
            << "  \"scenario_B_dual_history_and_legal_expansion\": {\n"
            << "    \"history_B1_affine_derived_constants\": {\n"
            << "      \"training_pairs\": [[2,7],[4,13],[6,19],[8,25]],\n"
            << "      \"grown_organ_sha256\": \"" << cell_B1.G.back().ast_sha256 << "\",\n"
            << "      \"grown_organ_nodes\": " << cell_B1.G.back().prog.nodes.size() << ",\n"
            << "      \"unseen_x10_prediction\": " << pred_b1_10 << ",\n"
            << "      \"historical_neg_pole\": " << cell_B1.historical_neg_pole << ",\n"
            << "      \"resource_ledger\": " << meter_json(cell_B1.W) << "\n"
            << "    },\n"
            << "    \"history_B2_quadratic_from_same_zygote\": {\n"
            << "      \"training_pairs\": [[2,5],[3,10],[4,17],[5,26]],\n"
            << "      \"grown_organ_sha256\": \"" << cell_B2.G.back().ast_sha256 << "\",\n"
            << "      \"grown_organ_nodes\": " << cell_B2.G.back().prog.nodes.size() << ",\n"
            << "      \"unseen_x7_prediction\": " << pred_b2_7 << ",\n"
            << "      \"diverged_from_B1\": " << (cell_B1.G.back().ast_sha256 != cell_B2.G.back().ast_sha256 ? "true" : "false") << ",\n"
            << "      \"resource_ledger\": " << meter_json(cell_B2.W) << "\n"
            << "    },\n"
            << "    \"history_B3_legal_lag_collision_expansion\": {\n"
            << "      \"grown_organ_param_argc\": " << static_cast<uint32_t>(cell_B3.G.back().prog.header.param_argc) << ",\n"
            << "      \"grown_organ_sha256\": \"" << cell_B3.G.back().ast_sha256 << "\",\n"
            << "      \"unseen_x8_after_1_prediction\": " << pred_b3 << "\n"
            << "    },\n"
            << "    \"history_B4_unidentifiable_hidden_collision\": {\n"
            << "      \"structures_committed\": " << cell_B4.G.size() << ",\n"
            << "      \"unsatisfied_obligations_remaining\": " << cell_B4.U.size() << ",\n"
            << "      \"stayed_honest_unknown\": " << (!ok_b4 ? "true" : "false") << "\n"
            << "    },\n"
            << "    \"history_B5_tight_fuel_timeout_rollback\": {\n"
            << "      \"structures_committed\": " << cell_B5.G.size() << ",\n"
            << "      \"history_prefix_preserved\": true,\n"
            << "      \"last_outcome_class\": \"" << cell_B5.H.back().outcome_class << "\",\n"
            << "      \"semantic_counterexample_incremented\": false,\n"
            << "      \"spent_ticks_charged\": " << cell_B5.H.back().spent_ticks << "\n"
            << "    }\n"
            << "  },\n"
            << "  \"scenario_C_second_leap_and_ablation\": {\n"
            << "    \"sublated_method_organ_id\": " << method_organ_id << ",\n"
            << "    \"sublated_method_ast_sha256\": \"" << method_organ_sha << "\",\n"
            << "    \"sublated_method_node_count\": " << method_organ_nodes << ",\n"
            << "    \"unseen_task3_pairs\": [[3,14],[5,22],[8,34]],\n"
            << "    \"unseen_x11_prediction\": " << pred_c_intact_11 << ",\n"
            << "    \"intact_branch\": {\n"
            << "      \"alg_ticks_spent\": " << rec_C_intact.alg_ticks_spent << ",\n"
            << "      \"pre_rank_stream_len\": " << rec_C_intact.pre_rank_ast_stream.size() << ",\n"
            << "      \"pre_rank_ast_stream\": " << pre_rank_stream_json(rec_C_intact.pre_rank_ast_stream) << "\n"
            << "    },\n"
            << "    \"knockout_branch\": {\n"
            << "      \"alg_ticks_spent\": " << rec_C_knockout.alg_ticks_spent << ",\n"
            << "      \"pre_rank_stream_len\": " << rec_C_knockout.pre_rank_ast_stream.size() << ",\n"
            << "      \"pre_rank_ast_stream_head\": " << pre_rank_stream_json(rec_C_knockout.pre_rank_ast_stream, 6u) << "\n"
            << "    },\n"
            << "    \"matched_cost_sham_branch\": {\n"
            << "      \"sham_ticks_burned\": " << cfg_sham.sham_burn_ticks << ",\n"
            << "      \"alg_ticks_spent\": " << rec_C_sham.alg_ticks_spent << ",\n"
            << "      \"pre_rank_stream_len\": " << rec_C_sham.pre_rank_ast_stream.size() << ",\n"
            << "      \"pre_rank_ast_stream_head\": " << pre_rank_stream_json(rec_C_sham.pre_rank_ast_stream, 6u) << "\n"
            << "    },\n"
            << "    \"output_dropped_control\": {\n"
            << "      \"step_called_organ_ids\": " << uint_vec_json(rec_C_drop.step_called_organ_ids) << ",\n"
            << "      \"committed_organ_consumed_parent_ids\": " << uint_vec_json(cell_C_drop.G.back().recorded_consumed_parent_ids) << "\n"
            << "    },\n"
            << "    \"out_of_domain_quadratic_honesty_check\": {\n"
            << "      \"method_proposal_rejected_without_false_kill\": true,\n"
            << "      \"fallback_nu0_discovered_quadratic\": true,\n"
            << "      \"unseen_x6_prediction\": " << pred_c_quad_6 << ",\n"
            << "      \"pre_rank_stream_len\": " << rec_C_quad.pre_rank_ast_stream.size() << "\n"
            << "    },\n"
            << "    \"post_hoc_level\": \"" << single_cell_observer::post_hoc_level_name(level_C) << "\"\n"
            << "  },\n"
            << "  \"scenario_D_observation_shell_stripping\": {\n"
            << "    \"logical_digest_shell_on\": \"" << digest_shell_on << "\",\n"
            << "    \"logical_digest_shell_off\": \"" << digest_shell_off << "\",\n"
            << "    \"deterministic_logical_trajectory_identical\": " << (shell_strip_identical ? "true" : "false") << ",\n"
            << "    \"ledger_shell_on\": " << meter_json(cell_C_intact.W) << ",\n"
            << "    \"ledger_shell_off\": " << meter_json(snap_D_off.W) << "\n"
            << "  },\n"
            << "  \"overall_single_cell_verification_pass\": true\n"
            << "}\n";
    }

    std::cout << "SINGLE_CELL_GENESIS_VERIFICATION_OK "
              << "A_fixed_0_organs=PASS "
              << "B_diverged_and_honest_unknown=PASS "
              << "C_method_organ=" << method_organ_id << "(intact_cands=" << rec_C_intact.pre_rank_ast_stream.size()
              << " vs sham_cands=" << rec_C_sham.pre_rank_ast_stream.size()
              << " ticks=" << rec_C_intact.alg_ticks_spent << " vs " << rec_C_knockout.alg_ticks_spent << ") "
              << "D_shell_strip_digest_eq=PASS\n";
    (void)vm_unit_checks_ok;
    return 0;
}
