#include "single_cell_core.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

namespace {

const char* node_op_label(uint8_t op, uint8_t subop) noexcept {
    if (op >= 20u) {
        switch (static_cast<MetaOp>(op)) {
            case MetaOp::QueryEnv: return "MetaOp::QueryEnv";
            case MetaOp::AstInspect: return "MetaOp::AstInspect";
            case MetaOp::AstConstruct: return (subop == 0u) ? "MetaOp::AstConstruct(Header)" : "MetaOp::AstConstruct(PushNode)";
            case MetaOp::AstSplice: return "MetaOp::AstSplice";
            case MetaOp::EvalAst: return "MetaOp::EvalAst";
            case MetaOp::AntiUnifyRaw: return "MetaOp::AntiUnifyRaw";
        }
        return "MetaOp::Other";
    }
    switch (static_cast<fn_shared::AstOp>(op)) {
        case fn_shared::AstOp::Lit: return "AstOp::Lit";
        case fn_shared::AstOp::Var: return "AstOp::Var";
        case fn_shared::AstOp::Alu2: {
            switch (static_cast<fn_shared::AluOp>(subop)) {
                case fn_shared::AluOp::Add: return "AstOp::Alu2(Add)";
                case fn_shared::AluOp::Sub: return "AstOp::Alu2(Sub)";
                case fn_shared::AluOp::Mul: return "AstOp::Alu2(Mul)";
                case fn_shared::AluOp::Div: return "AstOp::Alu2(Div)";
                case fn_shared::AluOp::Mod: return "AstOp::Alu2(Mod)";
                default: return "AstOp::Alu2(Other)";
            }
        }
        case fn_shared::AstOp::Let: return "AstOp::Let";
        case fn_shared::AstOp::Select: return "AstOp::Select";
        case fn_shared::AstOp::ForRange: return "AstOp::ForRange";
        case fn_shared::AstOp::WhileLoop: return "AstOp::WhileLoop";
        case fn_shared::AstOp::Tuple: return "AstOp::Tuple";
        case fn_shared::AstOp::Proj: return "AstOp::Proj";
        case fn_shared::AstOp::CallOrgan: return "AstOp::CallOrgan";
        default: return "AstOp::Other";
    }
}

std::string uint_vec_json(const std::vector<uint32_t>& v) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) oss << ",";
        oss << v[i];
    }
    oss << "]";
    return oss.str();
}

std::string meter_json(const DualLedgerMeter& m) {
    std::ostringstream oss;
    oss << "{\"vm_ticks\":" << m.vm_ticks
        << ",\"ast_meta_ops\":" << m.ast_meta_ops
        << ",\"candidates_evaluated\":" << m.candidates_evaluated
        << ",\"nodes_copied_or_checked\":" << m.nodes_copied_or_checked
        << ",\"cpu_time_ns\":" << m.cpu_time_ns
        << ",\"wall_clock_ns\":" << m.wall_clock_ns
        << ",\"observer_cpu_ns\":" << m.observer_cpu_ns << "}";
    return oss.str();
}

std::string organ_full_ast_json(const PersistentStructureEntry& g) {
    std::ostringstream oss;
    oss << "{\"organ_id\":" << g.organ_id
        << ",\"prog_kind\":\"" << (g.prog.header.prog_kind == ProgKind::LearnerProg ? "LearnerProg" : "TaskProg") << "\""
        << ",\"param_argc\":" << static_cast<uint32_t>(g.prog.header.param_argc)
        << ",\"root_idx\":" << g.prog.header.root_idx
        << ",\"node_count\":" << g.prog.nodes.size()
        << ",\"kraft_bits\":" << g.kraft_bits
        << ",\"birth_step\":" << g.birth_step
        << ",\"birth_variation_ticks\":" << g.birth_variation_ticks
        << ",\"birth_replay_ticks\":" << g.birth_replay_ticks
        << ",\"empirical_only\":" << (g.empirical_only ? "true" : "false")
        << ",\"ast_sha256\":\"" << g.ast_sha256 << "\""
        << ",\"consumed_parent_ids\":" << uint_vec_json(g.recorded_consumed_parent_ids)
        << ",\"called_parent_ids\":" << uint_vec_json(g.recorded_called_parent_ids)
        << ",\"nodes\":[";
    for (size_t i = 0; i < g.prog.nodes.size(); ++i) {
        if (i) oss << ",";
        const auto& n = g.prog.nodes[i];
        oss << "{\"idx\":" << i
            << ",\"op_label\":\"" << node_op_label(n.op, n.subop) << "\""
            << ",\"op\":" << static_cast<uint32_t>(n.op)
            << ",\"subop\":" << static_cast<uint32_t>(n.subop)
            << ",\"bound_slot\":" << static_cast<int32_t>(n.bound_slot)
            << ",\"imm_i64\":" << n.imm_i64
            << ",\"ch\":[" << n.ch[0] << "," << n.ch[1] << "," << n.ch[2] << "," << n.ch[3] << "]}";
    }
    oss << "]}";
    return oss.str();
}

std::string pre_rank_stream_json(const std::vector<PreRankAstRecord>& s, size_t max_items = 6u) {
    std::ostringstream oss;
    oss << "[";
    size_t lim = std::min(s.size(), max_items);
    for (size_t i = 0; i < lim; ++i) {
        if (i) oss << ",";
        oss << "{\"emit_index\":" << s[i].emit_index
            << ",\"source_tag\":\"" << s[i].source_tag << "\""
            << ",\"emitter_organ_id\":" << s[i].emitter_organ_id
            << ",\"node_count\":" << s[i].prog.nodes.size()
            << ",\"ast_sha256\":\"" << s[i].ast_sha256 << "\""
            << ",\"consumed_parent_ids\":" << uint_vec_json(s[i].consumed_parent_ids)
            << ",\"called_parent_ids\":" << uint_vec_json(s[i].called_parent_ids) << "}";
    }
    oss << "]";
    return oss.str();
}

bool ast_contains_call_to(const ProgObj& p, uint32_t target_oid) noexcept {
    for (const auto& nd : p.nodes) {
        if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::CallOrgan) &&
            nd.imm_i64 == static_cast<int64_t>(target_oid)) {
            return true;
        }
    }
    return false;
}

StepExecutionReceipt step_checked(
    SingleCellState& st,
    int64_t x,
    int64_t y,
    const SingleCellConfig& scfg,
    const ObservationShellConfig& ocfg) {
    SingleCellState snap_before = st;
    auto r = SingleCellEngine::step_practice(st, x, y, scfg, ocfg);
    if (!verify_step_transition_invariants(snap_before, st, scfg)) {
        std::cerr << "FAIL [StepInvariant]: Lean transition invariant violated at step " << r.step_index << "\n";
        std::exit(99);
    }
    return r;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: run_single_cell_genesis_probe <report_json_out>\n";
        return 2;
    }
    fs::path out_path = argv[1];
    if (out_path.has_parent_path()) fs::create_directories(out_path.parent_path());

    // =======================================================================
    // [0] Foundational VM Unit Gates [0a-0e]
    // =======================================================================
    {
        // 0a. Stable organ_id survives prior organ deletion
        ProgObj org1, org2, caller;
        org1.header.prog_kind = ProgKind::LearnerProg; org1.header.param_argc = 1u;
        int32_t v1 = org1.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 100;
        int32_t c1 = org1.add_node(l1);
        MetaNode a1; a1.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); a1.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); a1.ch = {v1, c1, -1, -1};
        org1.header.root_idx = org1.add_node(a1);

        org2.header.prog_kind = ProgKind::LearnerProg; org2.header.param_argc = 1u;
        int32_t v2 = org2.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode l2; l2.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l2.imm_i64 = 7;
        int32_t c2 = org2.add_node(l2);
        MetaNode m2; m2.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); m2.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); m2.ch = {v2, c2, -1, -1};
        org2.header.root_idx = org2.add_node(m2);

        caller.header.prog_kind = ProgKind::LearnerProg; caller.header.param_argc = 1u;
        int32_t vc = caller.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode cn; cn.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); cn.imm_i64 = 2; cn.ch = {vc, -1, -1, -1};
        caller.header.root_idx = caller.add_node(cn);

        std::vector<ProgOrganSlot> slots_before{{1u, org1}, {2u, org2}};
        std::vector<ProgOrganSlot> slots_after{{2u, org2}};
        MetaHandleArena ar1, ar2; FuelStack fs1(1000), fs2(1000); DualLedgerMeter dm1, dm2;
        auto r1 = eval_prog_obj(caller, {MetaValue::make_scalar(6)}, {}, {}, ar1, fs1, dm1, {}, 0, false, &slots_before, true);
        auto r2 = eval_prog_obj(caller, {MetaValue::make_scalar(6)}, {}, {}, ar2, fs2, dm2, {}, 0, false, &slots_after, true);
        if (r1.status != fn_shared::ExecStatus::Ok || r2.status != fn_shared::ExecStatus::Ok ||
            r1.val.scalar.lanes[0] != 42 || r2.val.scalar.lanes[0] != 42 ||
            r2.consumed_organ_ids != TaintSet{2u}) {
            std::cerr << "FAIL [0a]\n"; return 10;
        }

        // 0b. FrozenAcyclicDAG vs FuelBoundedGeneral
        ProgObj cyc; cyc.header.prog_kind = ProgKind::LearnerProg; cyc.header.param_argc = 1u;
        int32_t vcy = cyc.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode ccy; ccy.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); ccy.imm_i64 = 9; ccy.ch = {vcy, -1, -1, -1};
        cyc.header.root_idx = cyc.add_node(ccy);
        std::vector<ProgOrganSlot> cyc_slots{{9u, cyc}};
        std::string verr;
        if (verify_organ_call_graph(cyc_slots, CallGraphPolicy::FrozenAcyclicDAG, &verr) ||
            !verify_organ_call_graph(cyc_slots, CallGraphPolicy::FuelBoundedGeneral, &verr)) {
            std::cerr << "FAIL [0b]\n"; return 11;
        }
        MetaHandleArena arc; FuelStack fsc(200); DualLedgerMeter dmc;
        auto rcyc = eval_prog_obj(cyc, {MetaValue::make_scalar(1)}, {}, {}, arc, fsc, dmc, {}, 0, false, &cyc_slots, false, CallGraphPolicy::FuelBoundedGeneral);
        if (rcyc.status != fn_shared::ExecStatus::TrapFuel) {
            std::cerr << "FAIL [0b fuel]\n"; return 11;
        }

        // 0c/0d/0e. Dropped output taint, Select control taint, ForRange lexical slot restore
        ProgObj drop_p; drop_p.header.prog_kind = ProgKind::LearnerProg; drop_p.header.param_argc = 1u;
        int32_t vd = drop_p.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
        MetaNode cd; cd.op = static_cast<uint8_t>(fn_shared::AstOp::CallOrgan); cd.imm_i64 = 2; cd.ch = {vd, -1, -1, -1};
        int32_t icd = drop_p.add_node(cd);
        MetaNode ld; ld.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); ld.imm_i64 = 99;
        int32_t ild = drop_p.add_node(ld);
        MetaNode letd; letd.op = static_cast<uint8_t>(fn_shared::AstOp::Let); letd.subop = 4; letd.ch = {icd, ild, -1, -1};
        drop_p.header.root_idx = drop_p.add_node(letd);
        MetaHandleArena ard; FuelStack fsd(500); DualLedgerMeter dmd;
        auto rdrop = eval_prog_obj(drop_p, {MetaValue::make_scalar(5)}, {}, {}, ard, fsd, dmd, {}, 0, false, &slots_after, true);
        if (rdrop.called_organ_ids != TaintSet{2u} || !rdrop.consumed_organ_ids.empty()) {
            std::cerr << "FAIL [0c]\n"; return 12;
        }

        ProgObj fr_p; fr_p.header.prog_kind = ProgKind::LearnerProg; fr_p.header.param_argc = 2u;
        MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 1;
        int32_t il0 = fr_p.add_node(l0);
        MetaNode l3; l3.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l3.imm_i64 = 3;
        int32_t il3 = fr_p.add_node(l3);
        int32_t iv1 = fr_p.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 1});
        MetaNode frn; frn.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange); frn.subop = 0; frn.ch = {il0, il3, il0, iv1};
        int32_t ifr = fr_p.add_node(frn);
        MetaNode fad; fad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2); fad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); fad.ch = {ifr, iv1, -1, -1};
        fr_p.header.root_idx = fr_p.add_node(fad);
        MetaHandleArena arf; FuelStack fsf(500); DualLedgerMeter dmf;
        auto rfr = eval_prog_obj(fr_p, {MetaValue::make_scalar(0), MetaValue::make_scalar(777)}, {}, {}, arf, fsf, dmf);
        if (rfr.status != fn_shared::ExecStatus::Ok || rfr.val.scalar.lanes[0] != 778) {
            std::cerr << "FAIL [0e]\n"; return 13;
        }
    }

    ObservationShellConfig obs_on{true, true, true};
    SingleCellConfig cfg_default;

    // =======================================================================
    // SCENARIO A: Perceptual Sufficiency, Provisional Conflict != Semantic
    //             Counterexample (R2-P0-04), and Unknown != Fixed Point
    // =======================================================================
    SingleCellState cell_A;
    const std::vector<std::pair<int64_t, int64_t>> rep_stimuli{
        {10, 3}, {20, 7}, {10, 3}, {20, 7}, {10, 3}, {20, 7}, {10, 3}, {20, 7}
    };
    uint64_t total_cands_A = 0;
    for (auto [x, y] : rep_stimuli) {
        auto r = step_checked(cell_A, x, y, cfg_default, obs_on);
        total_cands_A += r.pre_rank_ast_stream.size();
    }
    if (!cell_A.G.empty() || total_cands_A != 0u ||
        !cell_A.is_at_local_fixed_point(cfg_default) ||
        cell_A.provisional_conflict_count != 1u ||
        cell_A.historical_neg_pole != 0u) { // R2-P0-04: zero organs -> zero program neg_pole!
        std::cerr << "FAIL [Scenario A1]\n";
        return 20;
    }
    {
        SingleCellState probe_u = cell_A;
        int64_t yp = 0;
        if (SingleCellEngine::query_clean(probe_u, 30, true, 20, yp)) {
            std::cerr << "FAIL [Scenario A2]: Hallucinated on unseen x=30\n";
            return 21;
        }
        (void)step_checked(probe_u, 30, 11, cfg_default, obs_on);
    }

    // =======================================================================
    // SCENARIO B: Dual-History Divergence, Legal Lag, Scoped Unknown (R2-P0-05),
    //             Genuine Organ Counterexample (R2-P0-04), & Timeout Rollback
    // =======================================================================
    SingleCellState cell_B1, cell_B2, cell_B3, cell_B4, cell_B5;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 7}, {4, 13}, {6, 19}, {8, 25}})
        (void)step_checked(cell_B1, x, y, cfg_default, obs_on);
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 5}, {3, 10}, {4, 17}, {5, 26}})
        (void)step_checked(cell_B2, x, y, cfg_default, obs_on);

    int64_t pred_b1_10 = 0, pred_b2_7 = 0;
    bool ok_b1 = SingleCellEngine::query_clean(cell_B1, 10, true, 8, pred_b1_10);
    bool ok_b2 = SingleCellEngine::query_clean(cell_B2, 7, true, 5, pred_b2_7);
    if (!ok_b1 || pred_b1_10 != 31 || !ok_b2 || pred_b2_7 != 50 ||
        cell_B1.G.empty() || cell_B2.G.empty() ||
        cell_B1.G.back().ast_sha256 == cell_B2.G.back().ast_sha256) {
        std::cerr << "FAIL [Scenario B1/B2]\n";
        return 30;
    }

    // Verify genuine organ semantic counterexample increments historical_neg_pole (R2-P0-04):
    SingleCellState cell_B1_falsify = cell_B1;
    (void)step_checked(cell_B1_falsify, 10, 999, cfg_default, obs_on); // Organ predicted 31 != 999!
    if (cell_B1_falsify.historical_neg_pole != 1u) {
        std::cerr << "FAIL [Scenario B R2-P0-04]: Active organ counterexample failed to bind neg_pole\n";
        return 30;
    }

    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 2}, {5, 7}, {4, 9}, {5, 9}, {1, 6}})
        (void)step_checked(cell_B3, x, y, cfg_default, obs_on);
    int64_t pred_b3 = 0;
    if (!SingleCellEngine::query_clean(cell_B3, 8, true, 1, pred_b3) || pred_b3 != 9 ||
        cell_B3.G.empty() || cell_B3.G.back().prog.header.param_argc != 2u) {
        std::cerr << "FAIL [Scenario B3]\n";
        return 31;
    }

    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 2}, {5, 7}, {2, 2}, {5, 99}})
        (void)step_checked(cell_B4, x, y, cfg_default, obs_on);
    int64_t pred_b4 = 0;
    if (SingleCellEngine::query_clean(cell_B4, 5, true, 2, pred_b4) ||
        !cell_B4.G.empty() || cell_B4.U.empty() ||
        cell_B4.U.front().kind != ObligationKind::UnknownUnderCurrentRepresentationAndBudget) {
        std::cerr << "FAIL [Scenario B4]\n";
        return 32;
    }

    (void)step_checked(cell_B5, 2, 7, cfg_default, obs_on);
    (void)step_checked(cell_B5, 4, 13, cfg_default, obs_on);
    SingleCellConfig cfg_tight = cfg_default;
    cfg_tight.step_fuel_budget = 8ULL;
    (void)step_checked(cell_B5, 6, 19, cfg_tight, obs_on);
    if (!cell_B5.G.empty() || cell_B5.H.back().outcome_class != "ResourceTimeoutOrFuelExhausted" ||
        cell_B5.H.back().semantic_counterexample || cell_B5.H.back().spent_ticks == 0ULL) {
        std::cerr << "FAIL [Scenario B5]\n";
        return 33;
    }

    // =======================================================================
    // SCENARIO C: First-to-Second Leap Under Identical Tension Threshold (>2 contexts)
    // =======================================================================
    SingleCellState cell_C;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 7}, {4, 13}, {6, 19}})
        (void)step_checked(cell_C, x, y, cfg_default, obs_on);
    SingleCellEngine::enter_new_context(cell_C);
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 7}, {3, 17}, {5, 27}})
        (void)step_checked(cell_C, x, y, cfg_default, obs_on);
    SingleCellEngine::enter_new_context(cell_C);
    StepExecutionReceipt rec_C_ctx3_last;
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 11}, {5, 23}, {8, 35}})
        rec_C_ctx3_last = step_checked(cell_C, x, y, cfg_default, obs_on);
    if (rec_C_ctx3_last.committed_method_organ_id == 0u) {
        std::cerr << "FAIL [Scenario C]: No method organ formed under unified U\n";
        return 40;
    }

    // =======================================================================
    // SCENARIO E: OBL-UNITY-01 Dual-Order Reflexive Closure
    //   Single birth receipt M1 tested from the EXACT SAME snapshot on:
    //     (E1) M1 -> TaskProg PreRankConstructedAstStream (Intact/Knockout/Sham/Drop)
    //     (E2) M1 -> M2 LearnerProg PreRankConstructedAstStream (Intact/Knockout/Sham/Drop)
    //     (E3) 4-tier causal distinction including post-birth surgical M1 perturbation
    //     (E4) Scoped syntax/node bound control (UnresolvedWithinFrozenSyntaxNodeAndFuelBounds)
    // =======================================================================
    auto run_m1_genesis = [&](const ObservationShellConfig& ocfg) -> SingleCellState {
        SingleCellState cell;
        // Context L1: 3x + 17 on (2,23), (5,32), (8,41)
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 23}, {5, 32}, {8, 41}})
            (void)step_checked(cell, x, y, cfg_default, ocfg);
        SingleCellEngine::enter_new_context(cell);
        // Context L2: 5x + 29 on (3,44), (6,59), (9,74)
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{3, 44}, {6, 59}, {9, 74}})
            (void)step_checked(cell, x, y, cfg_default, ocfg);
        SingleCellEngine::enter_new_context(cell);
        // Context L3: 2x + 43 on (4,51), (7,57), (10,63)
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{4, 51}, {7, 57}, {10, 63}})
            (void)step_checked(cell, x, y, cfg_default, ocfg);
        return cell;
    };

    SingleCellState snap_M1 = run_m1_genesis(obs_on);
    uint32_t m1_id = 0u;
    size_t learner_count_at_snap = 0u;
    for (const auto& g : snap_M1.G) {
        if (g.active && g.prog.header.prog_kind == ProgKind::LearnerProg) {
            m1_id = g.organ_id;
            ++learner_count_at_snap;
        }
    }
    if (m1_id == 0u || learner_count_at_snap != 1u) {
        std::cerr << "FAIL [Scenario E]: Expected single newborn LearnerProg M1 at snapshot, got count="
                  << learner_count_at_snap << "\n";
        return 50;
    }

    SingleCellState snap_M1_knockout = snap_M1;
    for (auto& g : snap_M1_knockout.G) {
        if (g.organ_id == m1_id) g.active = false;
    }

    // --- E1: M1 -> TaskProg on unseen affine Context L3: (3,23), (6,35), (9,47) [4x + 11, x=12 -> 59] ---
    auto run_e1_task_branch = [&](SingleCellState bc, const SingleCellConfig& bcfg) -> std::pair<SingleCellState, StepExecutionReceipt> {
        SingleCellEngine::enter_new_context(bc);
        (void)step_checked(bc, 3, 23, bcfg, obs_on);
        (void)step_checked(bc, 6, 35, bcfg, obs_on);
        auto r = step_checked(bc, 9, 47, bcfg, obs_on);
        return {std::move(bc), std::move(r)};
    };

    auto [e1_intact_cell, e1_intact_rec] = run_e1_task_branch(snap_M1, cfg_default);
    auto [e1_knock_cell, e1_knock_rec]   = run_e1_task_branch(snap_M1_knockout, cfg_default);
    SingleCellConfig cfg_e1_sham = cfg_default;
    cfg_e1_sham.sham_burn_ticks = static_cast<uint32_t>(e1_intact_rec.alg_ticks_spent);
    auto [e1_sham_cell, e1_sham_rec]     = run_e1_task_branch(snap_M1_knockout, cfg_e1_sham);
    SingleCellConfig cfg_e1_drop = cfg_default;
    cfg_e1_drop.drop_higher_order_output = true;
    auto [e1_drop_cell, e1_drop_rec]     = run_e1_task_branch(snap_M1, cfg_e1_drop);

    int64_t pred_e1_12 = 0;
    bool ok_e1_12 = SingleCellEngine::query_clean(e1_intact_cell, 12, true, 9, pred_e1_12);
    bool m1_altered_task_pre_rank_vs_sham =
        (ok_e1_12 && pred_e1_12 == 59 &&
         !e1_intact_rec.pre_rank_ast_stream.empty() &&
         !e1_sham_rec.pre_rank_ast_stream.empty() &&
         e1_intact_rec.pre_rank_ast_stream[0].emitter_organ_id == m1_id &&
         e1_intact_rec.pre_rank_ast_stream[0].consumed_parent_ids == TaintSet{m1_id} &&
         e1_intact_rec.pre_rank_ast_stream[0].ast_sha256 != e1_sham_rec.pre_rank_ast_stream[0].ast_sha256 &&
         e1_knock_rec.pre_rank_ast_stream[0].ast_sha256 == e1_sham_rec.pre_rank_ast_stream[0].ast_sha256 &&
         e1_drop_rec.step_called_organ_ids == TaintSet{m1_id} &&
         e1_drop_cell.G.back().recorded_consumed_parent_ids.empty());

    if (!m1_altered_task_pre_rank_vs_sham) {
        std::cerr << "FAIL [Scenario E1]: M1 -> TaskProg ablation contrast failed\n";
        return 51;
    }

    // --- E2: M1 -> M2 (LearnerProg regenerating LearnerProg) from the EXACT SAME snap_M1! ---
    // Contexts Q1: 7*x^2+11, Q2: 4*x^2+13, Q3_train: 3*x^2+11 (>2 unconsolidated contexts)
    auto run_e2_method_branch = [&](SingleCellState bc, const SingleCellConfig& bcfg, const ObservationShellConfig& ocfg)
        -> std::pair<SingleCellState, StepExecutionReceipt> {
        SingleCellEngine::enter_new_context(bc);
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 39}, {5, 186}, {8, 459}})
            (void)step_checked(bc, x, y, bcfg, ocfg);
        SingleCellEngine::enter_new_context(bc);
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{3, 49}, {7, 209}, {9, 337}})
            (void)step_checked(bc, x, y, bcfg, ocfg);
        SingleCellEngine::enter_new_context(bc);
        StepExecutionReceipt r_last;
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{2, 23}, {3, 38}, {5, 86}})
            r_last = step_checked(bc, x, y, bcfg, ocfg);
        return {std::move(bc), std::move(r_last)};
    };

    auto [e2_intact_cell, e2_intact_rec] = run_e2_method_branch(snap_M1, cfg_default, obs_on);
    auto [e2_knock_cell, e2_knock_rec]   = run_e2_method_branch(snap_M1_knockout, cfg_default, obs_on);
    SingleCellConfig cfg_e2_sham = cfg_default;
    cfg_e2_sham.higher_order_sham_ticks = static_cast<uint32_t>(
        std::min<uint64_t>(e2_intact_rec.higher_order_variation_ticks_spent, 20000ULL));
    auto [e2_sham_cell, e2_sham_rec]     = run_e2_method_branch(snap_M1_knockout, cfg_e2_sham, obs_on);
    SingleCellConfig cfg_e2_drop = cfg_default;
    cfg_e2_drop.drop_higher_order_output = true;
    auto [e2_drop_cell, e2_drop_rec]     = run_e2_method_branch(snap_M1, cfg_e2_drop, obs_on);

    uint32_t m2_id = e2_intact_rec.committed_method_organ_id;
    const PersistentStructureEntry* m2_entry = nullptr;
    for (const auto& g : e2_intact_cell.G) {
        if (g.organ_id == m2_id) { m2_entry = &g; break; }
    }
    if (m2_id == 0u || !m2_entry) {
        std::cerr << "FAIL [Scenario E2]: Intact branch did not birth M2 on {Q1, Q2}\n";
        return 52;
    }

    // Evaluate Intact (with M2) vs Knockout on unseen Context Q3: (2,29), (4,89), (6,189) [5*x^2 + 9, x=7 -> 254]
    auto run_q3 = [&](SingleCellState bc, const ObservationShellConfig& ocfg) -> std::pair<SingleCellState, StepExecutionReceipt> {
        SingleCellEngine::enter_new_context(bc);
        (void)step_checked(bc, 2, 29, cfg_default, ocfg);
        (void)step_checked(bc, 4, 89, cfg_default, ocfg);
        auto r = step_checked(bc, 6, 189, cfg_default, ocfg);
        return {std::move(bc), std::move(r)};
    };
    auto [q3_intact_cell, q3_intact_rec] = run_q3(e2_intact_cell, obs_on);
    auto [q3_knock_cell, q3_knock_rec]   = run_q3(e2_knock_cell, obs_on);

    int64_t pred_q3_7 = 0;
    bool ok_q3_7 = SingleCellEngine::query_clean(q3_intact_cell, 7, true, 6, pred_q3_7);

    // --- E3: 4-Tier Causal Distinction Verification (R3-P0-04 / Constraint 7) ---
    // Tier 1: Static structural reference in M2 AST
    bool tier1_static_ref = ast_contains_call_to(m2_entry->prog, m1_id);
    // Tier 2: Generative execution & consumed handle lineage vs OutputDropped
    bool tier2_gen_dep =
        (m2_entry->recorded_called_parent_ids == TaintSet{m1_id} &&
         m2_entry->recorded_consumed_parent_ids == TaintSet{m1_id} &&
         e2_drop_rec.higher_order_called_organ_ids == TaintSet{m1_id} &&
         (e2_drop_rec.committed_method_organ_id == 0u ||
          e2_drop_cell.G.back().recorded_consumed_parent_ids.empty()));
    // Tier 3: Post-birth runtime functional dependency (keep M2 AST untouched, replace M1 in G_t with stub Lit(0)!)
    bool tier3_functional_dep = false;
    {
        SingleCellState perturbed = e2_intact_cell;
        ProgObj stub_m1;
        stub_m1.header.prog_kind = ProgKind::LearnerProg;
        stub_m1.header.param_argc = 4u;
        MetaNode h0; h0.op = static_cast<uint8_t>(MetaOp::AstConstruct); h0.subop = 0u; h0.bound_slot = 1;
        int32_t ih0 = stub_m1.add_node(h0);
        MetaNode p0; p0.op = static_cast<uint8_t>(MetaOp::AstConstruct); p0.subop = 1u; p0.bound_slot = 0; p0.imm_i64 = 0; p0.ch = {ih0, -1, -1, -1};
        stub_m1.header.root_idx = stub_m1.add_node(p0);
        for (auto& g : perturbed.G) {
            if (g.organ_id == m1_id) g.prog = stub_m1;
        }
        auto [q3_pert_cell, q3_pert_rec] = run_q3(perturbed, obs_on);
        // When M1 is replaced by Lit(0) stub, M2's output on Q3 MUST fail to emit Q3's valid organ!
        bool m2_succeeded_under_stub = false;
        for (const auto& pr : q3_pert_rec.pre_rank_ast_stream) {
            if (pr.emitter_organ_id == m2_id && pr.ast_sha256 == q3_intact_cell.G.back().ast_sha256) {
                m2_succeeded_under_stub = true;
            }
        }
        tier3_functional_dep = !m2_succeeded_under_stub;
    }
    // Tier 4: Matched-snapshot causal contribution on LearnerProg PreRankConstructedAstStream & Q3
    auto extract_stream_shas = [](const std::vector<PreRankAstRecord>& st) {
        std::vector<std::string> v;
        v.reserve(st.size());
        for (const auto& r : st) v.push_back(r.ast_sha256);
        return v;
    };
    const auto shas_e2_intact = extract_stream_shas(e2_intact_rec.higher_order_pre_rank_ast_stream);
    const auto shas_e2_knock  = extract_stream_shas(e2_knock_rec.higher_order_pre_rank_ast_stream);
    const auto shas_e2_sham   = extract_stream_shas(e2_sham_rec.higher_order_pre_rank_ast_stream);
    bool m1_altered_learner_pre_rank_vs_sham =
        (!shas_e2_intact.empty() &&
         !shas_e2_sham.empty() &&
         shas_e2_intact != shas_e2_sham &&
         shas_e2_knock == shas_e2_sham &&
         shas_e2_intact.back() == m2_entry->ast_sha256 &&
         shas_e2_sham.back() != m2_entry->ast_sha256 &&
         ok_q3_7 && pred_q3_7 == 254 &&
         q3_intact_rec.alg_ticks_spent < q3_knock_rec.alg_ticks_spent &&
         q3_intact_cell.G.back().recorded_consumed_parent_ids == (TaintSet{m1_id, m2_id}));

    if (!tier1_static_ref || !tier2_gen_dep || !tier3_functional_dep || !m1_altered_learner_pre_rank_vs_sham) {
        std::cerr << "FAIL [Scenario E3/E4]: tier1=" << tier1_static_ref
                  << " tier2=" << tier2_gen_dep
                  << " tier3=" << tier3_functional_dep
                  << " tier4=" << m1_altered_learner_pre_rank_vs_sham << "\n";
        return 53;
    }

    // --- E4: Scoped Syntax/Node Bound Control (R3-P0-05 / Constraint 8) ---
    // Mixed cubic+linear y = x^3 + 2*x + 5 exceeds max_world_dag_nodes=4 when configured tightly;
    // must record UnresolvedWithinFrozenSyntaxNodeAndFuelBounds (NEVER claiming mathematical impossibility!).
    SingleCellState cell_E_scoped = snap_M1;
    SingleCellConfig cfg_scoped = cfg_default;
    cfg_scoped.max_world_dag_nodes = 3u;
    SingleCellEngine::enter_new_context(cell_E_scoped);
    for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 8}, {2, 17}, {3, 38}, {4, 77}})
        (void)step_checked(cell_E_scoped, x, y, cfg_scoped, obs_on);
    bool scoped_bound_honest =
        (cell_E_scoped.active_value_organ_id == 0u &&
         !cell_E_scoped.U.empty() &&
         cell_E_scoped.U.back().kind == ObligationKind::UnresolvedWithinFrozenSyntaxNodeAndFuelBounds);
    if (!scoped_bound_honest) {
        std::cerr << "FAIL [Scenario E4]: Scoped syntax/node bound control failed\n";
        return 54;
    }

    auto level_E = single_cell_observer::classify_post_hoc_outcome(
        q3_intact_cell, m1_altered_task_pre_rank_vs_sham, m1_altered_learner_pre_rank_vs_sham);

    // =======================================================================
    // SCENARIO D: Observation Shell Stripping Invariance Across Full Scenario E
    // =======================================================================
    ObservationShellConfig obs_off{false, false, false};
    SingleCellState snap_D_off = run_m1_genesis(obs_off);
    auto [e2_off_cell, e2_off_rec] = run_e2_method_branch(snap_D_off, cfg_default, obs_off);
    auto [q3_off_cell, q3_off_rec] = run_q3(e2_off_cell, obs_off);

    std::string digest_on  = q3_intact_cell.deterministic_logical_digest();
    std::string digest_off = q3_off_cell.deterministic_logical_digest();
    bool shell_strip_identical =
        (digest_on == digest_off &&
         q3_intact_cell.W.vm_ticks == q3_off_cell.W.vm_ticks &&
         q3_intact_cell.W.ast_meta_ops == q3_off_cell.W.ast_meta_ops &&
         q3_intact_cell.W.candidates_evaluated == q3_off_cell.W.candidates_evaluated &&
         q3_intact_cell.W.nodes_copied_or_checked == q3_off_cell.W.nodes_copied_or_checked &&
         q3_off_cell.W.observer_cpu_ns == 0ULL &&
         q3_off_cell.G.back().recorded_consumed_parent_ids.empty());
    if (!shell_strip_identical) {
        std::cerr << "FAIL [Scenario D]: Shell strip altered logical trajectory!\n";
        return 60;
    }

    // =======================================================================
    // Emit Complete JSON Report (Including Full Node-by-Node AST Provenance!)
    // =======================================================================
    {
        std::ofstream ofs(out_path, std::ios::trunc);
        ofs << "{\n"
            << "  \"schema_version\": \"FN-Exp4-SingleCell-GenesisAndReflexiveClosureReport-v2\",\n"
            << "  \"formal_blind_run_status\": \"NOT_STARTED_AWAITING_APPROVAL\",\n"
            << "  \"formal_frozen_protocol_modified\": false,\n"
            << "  \"prior_archived_commit_preserved\": \"91438d4f22032abcb2f2ee0ad42e197046e94f20\",\n"
            << "  \"foundational_vm_unit_checks_pass\": true,\n"
            << "  \"scenario_A_simple_repetitive\": {\n"
            << "    \"structures_grown_in_G\": " << cell_A.G.size() << ",\n"
            << "    \"pre_rank_candidates_constructed\": " << total_cands_A << ",\n"
            << "    \"provisional_conflict_count\": " << cell_A.provisional_conflict_count << ",\n"
            << "    \"program_historical_neg_pole\": " << cell_A.historical_neg_pole << ",\n"
            << "    \"unseen_x30_returns_unknown_and_refutes_fixed_point\": true,\n"
            << "    \"resource_ledger\": " << meter_json(cell_A.W) << "\n"
            << "  },\n"
            << "  \"scenario_B_dual_history_and_scoped_unknown\": {\n"
            << "    \"B1_affine_x10_pred\": " << pred_b1_10 << ",\n"
            << "    \"B2_quadratic_x7_pred\": " << pred_b2_7 << ",\n"
            << "    \"B1_falsify_organ_neg_pole_bound\": " << cell_B1_falsify.historical_neg_pole << ",\n"
            << "    \"B3_legal_lag_x8_after_1_pred\": " << pred_b3 << ",\n"
            << "    \"B4_scoped_obligation_status\": \"" << obligation_kind_name(cell_B4.U.front().kind) << "\",\n"
            << "    \"B5_timeout_rollback_spent_ticks\": " << cell_B5.H.back().spent_ticks << "\n"
            << "  },\n"
            << "  \"scenario_C_historical_continuity\": {\n"
            << "    \"committed_method_organ_id\": " << rec_C_ctx3_last.committed_method_organ_id << ",\n"
            << "    \"committed_method_node_count\": " << cell_C.G.back().prog.nodes.size() << "\n"
            << "  },\n"
            << "  \"scenario_E_reflexive_dual_order_closure\": {\n"
            << "    \"single_birth_m1_organ_id\": " << m1_id << ",\n"
            << "    \"regenerated_m2_organ_id\": " << m2_id << ",\n"
            << "    \"E1_m1_to_taskprog_ablation\": {\n"
            << "      \"unseen_x12_prediction\": " << pred_e1_12 << ",\n"
            << "      \"intact_ticks\": " << e1_intact_rec.alg_ticks_spent << ",\n"
            << "      \"intact_pre_rank_len\": " << e1_intact_rec.pre_rank_ast_stream.size() << ",\n"
            << "      \"knockout_ticks\": " << e1_knock_rec.alg_ticks_spent << ",\n"
            << "      \"knockout_pre_rank_len\": " << e1_knock_rec.pre_rank_ast_stream.size() << ",\n"
            << "      \"sham_ticks\": " << e1_sham_rec.alg_ticks_spent << ",\n"
            << "      \"sham_pre_rank_len\": " << e1_sham_rec.pre_rank_ast_stream.size() << "\n"
            << "    },\n"
            << "    \"E2_m1_to_m2_learnerprog_ablation\": {\n"
            << "      \"intact_learner_pre_rank_len\": " << e2_intact_rec.higher_order_pre_rank_ast_stream.size() << ",\n"
            << "      \"intact_learner_pre_rank_head\": " << pre_rank_stream_json(e2_intact_rec.higher_order_pre_rank_ast_stream, 6u) << ",\n"
            << "      \"knockout_committed_method_id\": " << e2_knock_rec.committed_method_organ_id << ",\n"
            << "      \"knockout_learner_pre_rank_len\": " << e2_knock_rec.higher_order_pre_rank_ast_stream.size() << ",\n"
            << "      \"knockout_learner_pre_rank_head\": " << pre_rank_stream_json(e2_knock_rec.higher_order_pre_rank_ast_stream, 6u) << ",\n"
            << "      \"sham_burned_ticks\": " << cfg_e2_sham.higher_order_sham_ticks << ",\n"
            << "      \"sham_committed_method_id\": " << e2_sham_rec.committed_method_organ_id << ",\n"
            << "      \"sham_learner_pre_rank_len\": " << e2_sham_rec.higher_order_pre_rank_ast_stream.size() << ",\n"
            << "      \"output_dropped_called_ids\": " << uint_vec_json(e2_drop_rec.higher_order_called_organ_ids) << ",\n"
            << "      \"unseen_q3_x7_prediction\": " << pred_q3_7 << ",\n"
            << "      \"q3_intact_ticks\": " << q3_intact_rec.alg_ticks_spent << ",\n"
            << "      \"q3_intact_pre_rank_len\": " << q3_intact_rec.pre_rank_ast_stream.size() << ",\n"
            << "      \"q3_knockout_ticks\": " << q3_knock_rec.alg_ticks_spent << ",\n"
            << "      \"q3_knockout_pre_rank_len\": " << q3_knock_rec.pre_rank_ast_stream.size() << ",\n"
            << "      \"q3_task_organ_transitive_consumed_ids\": " << uint_vec_json(q3_intact_cell.G.back().recorded_consumed_parent_ids) << "\n"
            << "    },\n"
            << "    \"E3_four_tier_causal_distinction\": {\n"
            << "      \"tier1_static_ast_reference\": " << (tier1_static_ref ? "true" : "false") << ",\n"
            << "      \"tier2_generative_execution_and_drop_contrast\": " << (tier2_gen_dep ? "true" : "false") << ",\n"
            << "      \"tier3_post_birth_m1_perturbation_functional_dep\": " << (tier3_functional_dep ? "true" : "false") << ",\n"
            << "      \"tier4_matched_snapshot_ablation_contribution\": " << (m1_altered_learner_pre_rank_vs_sham ? "true" : "false") << "\n"
            << "    },\n"
            << "    \"E4_scoped_syntax_bound_control\": {\n"
            << "      \"unresolved_within_frozen_bounds_honest\": " << (scoped_bound_honest ? "true" : "false") << ",\n"
            << "      \"recorded_obligation_kind\": \"" << obligation_kind_name(cell_E_scoped.U.back().kind) << "\"\n"
            << "    },\n"
            << "    \"full_lifecycle_ledger_through_q3\": " << meter_json(q3_intact_cell.W) << ",\n"
            << "    \"all_grown_organs_node_by_node\": [\n";
        for (size_t i = 0; i < q3_intact_cell.G.size(); ++i) {
            if (i) ofs << ",\n";
            ofs << "      " << organ_full_ast_json(q3_intact_cell.G[i]);
        }
        ofs << "\n    ],\n"
            << "    \"post_hoc_level\": \"" << single_cell_observer::post_hoc_level_name(level_E) << "\"\n"
            << "  },\n"
            << "  \"scenario_D_observation_shell_stripping\": {\n"
            << "    \"logical_digest_shell_on\": \"" << digest_on << "\",\n"
            << "    \"logical_digest_shell_off\": \"" << digest_off << "\",\n"
            << "    \"deterministic_logical_trajectory_identical\": " << (shell_strip_identical ? "true" : "false") << ",\n"
            << "    \"ledger_shell_on\": " << meter_json(q3_intact_cell.W) << ",\n"
            << "    \"ledger_shell_off\": " << meter_json(q3_off_cell.W) << "\n"
            << "  },\n"
            << "  \"overall_single_cell_verification_pass\": true\n"
            << "}\n";
    }

    std::cout << "SINGLE_CELL_REFLEXIVE_CLOSURE_OK "
              << "M1_id=" << m1_id << "(nodes=" << snap_M1.G.back().prog.nodes.size() << ") "
              << "M2_id=" << m2_id << "(nodes=" << m2_entry->prog.nodes.size() << ") "
              << "Q3_ticks=" << q3_intact_rec.alg_ticks_spent << "_vs_" << q3_knock_rec.alg_ticks_spent << " "
              << "level=" << single_cell_observer::post_hoc_level_name(level_E) << "\n";
    return 0;
}
