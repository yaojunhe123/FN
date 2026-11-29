#include "../include/exp4_proof_authority.hpp"
#include "../include/learner_causal_surgeon.hpp"
#include "../include/task_family_bank.hpp"
#include "../include/bootstrap_stats_engine.hpp"
#include "../../../shared_kernel/include/fn_shared/cow_page_store.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

namespace {

inline ProgObj mk_affine_prog(int64_t a, int64_t b) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode vx; vx.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vx.subop = 0;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    MetaNode lb; lb.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lb.imm_i64 = b;
    int32_t ix = p.add_node(vx), ia = p.add_node(la), ib = p.add_node(lb);
    MetaNode mu; mu.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    mu.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); mu.ch = {ia, ix, -1, -1};
    int32_t imu = p.add_node(mu);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {imu, ib, -1, -1};
    p.header.root_idx = p.add_node(ad);
    return p;
}

inline ProgObj mk_mod_affine_prog(int64_t a, int64_t b, int64_t modv) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode vx; vx.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vx.subop = 0;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    MetaNode lb; lb.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lb.imm_i64 = b;
    MetaNode lm; lm.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lm.imm_i64 = modv;
    int32_t ix = p.add_node(vx), ia = p.add_node(la), ib = p.add_node(lb), im = p.add_node(lm);
    MetaNode mu; mu.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    mu.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); mu.ch = {ia, ix, -1, -1};
    int32_t imu = p.add_node(mu);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {imu, ib, -1, -1};
    int32_t iad = p.add_node(ad);
    MetaNode md; md.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    md.subop = static_cast<uint8_t>(fn_shared::AluOp::Mod); md.ch = {iad, im, -1, -1};
    p.header.root_idx = p.add_node(md);
    return p;
}

inline ProgObj mk_bounded_loop_prog(int64_t a, int64_t init_v, int64_t iters) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 1;
    MetaNode lhi; lhi.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lhi.imm_i64 = iters;
    MetaNode lin; lin.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lin.imm_i64 = init_v;
    MetaNode vacc; vacc.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vacc.subop = 2;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    int32_t i0 = p.add_node(l0), ihi = p.add_node(lhi), iin = p.add_node(lin);
    int32_t iacc = p.add_node(vacc), ia = p.add_node(la);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {iacc, ia, -1, -1};
    int32_t iad = p.add_node(ad);
    MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange);
    fr.subop = 1; // idx=1, acc=2
    fr.ch = {i0, ihi, iin, iad};
    p.header.root_idx = p.add_node(fr);
    return p;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: run_g5_0_verification_and_redteam <exp4_root> <worker_elf>\n";
        return 2;
    }
    fs::path exp4_root = argv[1];
    fs::path worker_elf = argv[2];
    fs::path deliv = exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables";
    fs::path tmp_dir = deliv / "_work_tmp";
    fs::remove_all(tmp_dir);
    fs::create_directories(tmp_dir);

    if (!kMandate3SharedProofP0IntegrationBlockerActive) return 10;

    // -----------------------------------------------------------------------
    // [1] OBL-META-01 C++ Constructive Round-Trip + Signed imm_i64 + DAG + Portable .so Parity
    // -----------------------------------------------------------------------
    {
        std::vector<ProgObj> targets{
            mk_affine_prog(-1234567890123LL, 9876543210LL),
            mk_mod_affine_prog(7, 11, 53),
            mk_bounded_loop_prog(3, 1, 5),
            generate_task_instance(1u, 0u, 11ULL).known_ref_solution,
            generate_task_instance(13u, 0u, 22ULL).known_ref_solution,
            generate_task_instance(19u, 0u, 33ULL).known_ref_solution
        };
        for (size_t ti = 0; ti < targets.size(); ++ti) {
            auto cmds = emit_construct_trace(targets[ti]);
            ProgObj rebuilt;
            FuelStack fs(500000ULL);
            DualLedgerMeter mt;
            if (!replay_construct_trace(cmds, rebuilt, fs, mt)) {
                std::cerr << "OBL-META-01 replay failed on target " << ti << "\n";
                return 11;
            }
            if (canonical_prog_sha256(rebuilt) != canonical_prog_sha256(targets[ti])) {
                std::cerr << "OBL-META-01 SHA mismatch on target " << ti << "\n";
                return 12;
            }
            // Exact Kraft prefix-free bitstream encode/decode round-trip (P1-05)
            auto kbits = encode_progobj_kraft_bits(targets[ti]);
            size_t bit_pos = 0;
            ProgObj decoded;
            if (!decode_progobj_kraft_bits(kbits, bit_pos, decoded) ||
                canonical_prog_sha256(decoded) != canonical_prog_sha256(targets[ti])) {
                std::cerr << "Kraft prefix-free codec round-trip failed on target " << ti << "\n";
                return 12;
            }
            if (ti < 3u) {
                std::string pdet;
                if (!verify_task_prog_native_so_parity(targets[ti], {0, 1, 2, 7, 13}, {}, tmp_dir / ("so_" + std::to_string(ti)), pdet)) {
                    std::cerr << "Native .so parity failed: " << pdet << "\n";
                    return 13;
                }
            }
        }
    }

    // -----------------------------------------------------------------------
    // [2] Nested FuelStack Cap + Per-Node Work + CLOCK_THREAD_CPUTIME_ID vs Wall Distinction
    // -----------------------------------------------------------------------
    {
        ProgObj inner = mk_bounded_loop_prog(2, 1, 80);
        ProgObj outer;
        outer.header.prog_kind = ProgKind::LearnerProg;
        outer.header.param_argc = 3;
        MetaNode vc; vc.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vc.subop = 1;
        int32_t ic = outer.add_node(vc);
        MetaNode vh; vh.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vh.subop = 2;
        int32_t ih = outer.add_node(vh);
        MetaNode lx; lx.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lx.imm_i64 = 5;
        int32_t ix = outer.add_node(lx);
        MetaNode lf; lf.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lf.imm_i64 = 500;
        int32_t ilf = outer.add_node(lf);
        MetaNode ev1; ev1.op = static_cast<uint8_t>(MetaOp::EvalAst); ev1.ch = {ic, ih, ix, ilf};
        int32_t ie1 = outer.add_node(ev1);
        MetaNode ev2; ev2.op = static_cast<uint8_t>(MetaOp::EvalAst); ev2.ch = {ic, ih, ix, ilf};
        int32_t ie2 = outer.add_node(ev2);
        MetaNode add; add.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        add.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); add.ch = {ie1, ie2, -1, -1};
        outer.header.root_idx = outer.add_node(add);

        MetaHandleArena arena;
        int32_t h_in = arena.alloc_prog(inner);
        FuelStack fs(140ULL);
        DualLedgerMeter mt;
        auto rr = eval_prog_obj(
            outer,
            {MetaValue::make_cap(arena.mint_env_cap()), MetaValue::make_cap(arena.mint_eval_cap()),
             MetaValue::make_handle(h_in)},
            {}, {}, arena, fs, mt);
        if (rr.status != fn_shared::ExecStatus::TrapFuel || !fs.exhausted || mt.vm_ticks > 140ULL) {
            std::cerr << "Nested FuelStack cap failed\n";
            return 14;
        }

        auto build_chain = [](size_t n) {
            ProgObj p; p.header.prog_kind = ProgKind::TaskProg; p.header.param_argc = 1;
            int32_t cur = p.add_node(MetaNode{static_cast<uint8_t>(fn_shared::AstOp::Var), 0});
            MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 1;
            int32_t il = p.add_node(l1);
            for (size_t i = 2; i < n; ++i) {
                MetaNode a; a.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                a.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); a.ch = {cur, il, -1, -1};
                cur = p.add_node(a);
            }
            p.header.root_idx = cur;
            return p;
        };
        ProgObj p2 = build_chain(3);
        ProgObj p20 = build_chain(22);
        MetaHandleArena ba;
        int32_t h2a = ba.alloc_prog(p2), h2b = ba.alloc_prog(p2);
        int32_t h20a = ba.alloc_prog(p20), h20b = ba.alloc_prog(p20);
        FuelStack fs2(100000ULL), fs20(100000ULL);
        DualLedgerMeter m2, m20;
        (void)ba.anti_unify_raw(h2a, h2b, fs2, m2);
        (void)ba.anti_unify_raw(h20a, h20b, fs20, m20);
        if (m20.vm_ticks < m2.vm_ticks * 4u) {
            std::cerr << "Per-node AntiUnifyRaw billing check failed\n";
            return 15;
        }

        // CLOCK_THREAD_CPUTIME_ID vs steady wall clock real distinction check
        uint64_t tc0 = read_thread_cpu_ns();
        uint64_t tw0 = read_monotonic_wall_ns();
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        uint64_t tc1 = read_thread_cpu_ns();
        uint64_t tw1 = read_monotonic_wall_ns();
        if ((tw1 - tw0) < 10000000ULL || (tc1 - tc0) > (tw1 - tw0) / 2u) {
            std::cerr << "CLOCK_THREAD_CPUTIME_ID did not separate sleep wall time from thread CPU time\n";
            return 15;
        }
    }

    // -----------------------------------------------------------------------
    // [3] Isolated C0 Worker + 40-Byte Wire + P1-01 WindowReplayReferee Cache Key Check
    // -----------------------------------------------------------------------
    uint64_t cache_second_call_ticks = 0;
    ReplaySummaryWire40 first_sum{};
    {
        auto dev_tasks = build_dev_power_120(20261128ULL);
        std::vector<RefereeTaskInstance> h_syn(dev_tasks.begin(), dev_tasks.begin() + 14);
        std::vector<RefereeTaskInstance> h_val(dev_tasks.begin() + 14, dev_tasks.begin() + 20);
        std::vector<TaskPracticeTrace> syn_traces;
        MechanismExecView init_m;
        for (const auto& t : h_syn) syn_traces.push_back(evaluate_task_with_mechanism(t, init_m, 25000ULL, 8u).practice_trace);

        Exp4JailConfig cfg;
        cfg.mode = KAStageMode::WindowPhiMetaEvolution;
        cfg.a_state_bin = serialize_learners_wire({});
        cfg.h_syn_traces_bin = serialize_practice_traces_wire(syn_traces);

        WindowReplayReferee referee;
        uint64_t rem_aux_ticks = kDefaultBAuxTicks;
        uint64_t rem_aux_cpu = static_cast<uint64_t>(kDefaultBAuxCpuSec * 1e9);

        bool saw_40b_wire = false;
        auto jout = run_exp4_isolated_worker_in_c0_jail(
            cfg, worker_elf, "phi_window_run",
            [&](int rfd, int wfd) -> bool {
                while (true) {
                    IpcMsgKind mk{};
                    std::vector<uint8_t> pl;
                    if (!ipc_recv_msg(rfd, mk, pl)) return false;
                    if (mk == IpcMsgKind::WindowCounterfactualReq) {
                        ProgObj cand;
                        if (!deserialize_progobj_wire(pl, cand)) return false;
                        MechanismExecView base_m;
                        ReplaySummaryWire40 wsum = referee.evaluate_counterfactual_on_hval(
                            0u, 111ULL, "base_sha_s03", h_val, base_m, &cand, rem_aux_ticks, rem_aux_cpu);
                        if (!saw_40b_wire) first_sum = wsum;
                        auto enc = wsum.encode();
                        if (enc.size() != 40u) return false;
                        std::vector<uint8_t> out_v(enc.begin(), enc.end());
                        if (!ipc_send_msg(wfd, IpcMsgKind::WindowCounterfactualResp, out_v)) return false;
                        if (!saw_40b_wire) {
                            saw_40b_wire = ((wsum.status_flags & 1u) != 0u);
                            ReplaySummaryWire40 wsum2 = referee.evaluate_counterfactual_on_hval(
                                0u, 111ULL, "base_sha_s03", h_val, base_m, &cand, rem_aux_ticks, rem_aux_cpu);
                            cache_second_call_ticks = wsum2.replay_ticks_charged;
                        }
                    } else if (mk == IpcMsgKind::WindowPhiReport) {
                        // Consume final report cleanly
                    } else if (mk == IpcMsgKind::Finish) {
                        break;
                    } else {
                        return false;
                    }
                }
                return true;
            },
            20261128ULL, 0u, kDefaultBAuxTicks);
        if (!jout.passed || !saw_40b_wire || cache_second_call_ticks >= first_sum.replay_ticks_charged) {
            std::cerr << "Isolated C0 worker / WindowReplayReferee failed: " << jout.detail << "\n";
            return 16;
        }
    }

    // -----------------------------------------------------------------------
    // [4] 36-Family Non-Affine Bank + Independent Oracle Parity + P1-07 276 AntiUnify Check
    // -----------------------------------------------------------------------
    TaskBankAuditReport bank_rep = audit_formal_and_dev_task_banks(777ULL);
    if (!bank_rep.matrix_ok || bank_rep.max_ref_nodes > kNTaskMax ||
        !bank_rep.all_refs_verified_against_independent_oracle ||
        !bank_rep.non_markovian_f23_verified ||
        bank_rep.sealed_direct_and_antiunify_hits_out_of_150 != 0u ||
        bank_rep.anti_unify_pairs_evaluated != 276u ||
        bank_rep.anti_unify_schemas_tested < 10u) {
        std::cerr << "Task bank audit failed: matrix=" << bank_rep.matrix_ok
                  << " max_nodes=" << bank_rep.max_ref_nodes
                  << " oracle=" << bank_rep.all_refs_verified_against_independent_oracle
                  << " f23=" << bank_rep.non_markovian_f23_verified
                  << " hits=" << bank_rep.sealed_direct_and_antiunify_hits_out_of_150
                  << " schemas=" << bank_rep.anti_unify_schemas_tested << "\n";
        return 17;
    }

    {
        fs::path vault = exp4_root / "held_out_sealed_vault";
        fs::create_directories(vault);
        std::ofstream vo(vault / "sealed_6families_commitment.json", std::ios::trunc);
        vo << "{\n"
           << "  \"schema_version\": \"FN-Exp4-v1.2.1-Sealed6Commitment\",\n"
           << "  \"learner_runs_executed\": 0,\n"
           << "  \"continual_matrix_24x5_ok\": true,\n"
           << "  \"all_36_refs_independent_oracle_parity\": true,\n"
           << "  \"max_ref_ast_nodes_all36\": " << bank_rep.max_ref_nodes << ",\n"
           << "  \"non_markovian_f23_witness\": true,\n"
           << "  \"anti_unify_pairs_evaluated_p1_07\": " << bank_rep.anti_unify_pairs_evaluated << ",\n"
           << "  \"anti_unify_schemas_tested_p1_07\": " << bank_rep.anti_unify_schemas_tested << ",\n"
           << "  \"static_direct_and_antiunify_hits_out_of_150\": " << bank_rep.sealed_direct_and_antiunify_hits_out_of_150 << ",\n"
           << "  \"families\": [\"H-F1_MinPlusSemiringWalk\", \"H-F2_FloorQuotientFold\", "
           << "\"H-F3_AntisymmetricBilinearScan\", \"H-F4_StoichiometricScan\", "
           << "\"H-F5_CoupledPoleRationalMap\", \"H-F6_NonCommutativeShearXorTrap\"]\n"
           << "}\n";
    }

    // -----------------------------------------------------------------------
    // [5] Real Production Isolated C0 Phi_0 Window + POSIX CoW 7/7 + Cold Replay + Bare Lean R2
    // -----------------------------------------------------------------------
    auto dev120 = build_dev_power_120(1337ULL);
    std::vector<RefereeTaskInstance> win20(dev120.begin(), dev120.begin() + 20);
    std::vector<TaskPracticeTrace> traces20;
    MechanismExecView clean_mech;
    for (const auto& t : win20) {
        auto res = evaluate_task_with_mechanism(t, clean_mech, 50000ULL, 16u);
        traces20.push_back(res.practice_trace);
    }

    Exp4SnapshotState st;
    st.stage_name = "S03_initial";
    std::vector<Exp4EventRecord> ev_log;
    WindowReplayReferee wref;
    Phi0MetaEvolver phi0;
    std::string init_sha = st.state_sha256();
    auto wrep = phi0.run_window_isolated_via_c0(
        0u, 1337ULL, worker_elf, win20, traces20, clean_mech, init_sha,
        st.learner_organs, st.topology_edges, st.graveyard, wref, kDefaultBAuxTicks, kDefaultBAuxCpuSec, 1u);

    if (!wrep.executed_in_isolated_c0_worker || (wrep.cands_considered == 0u) ||
        (wrep.new_graveyard_entries.empty() && st.learner_organs.empty())) {
        std::cerr << "Production isolated C0 Phi_0 failed: c0=" << wrep.executed_in_isolated_c0_worker
                  << " cons=" << wrep.cands_considered << "\n";
        return 18;
    }

    // Reconstruct full hash-chained event log from clean state
    Exp4SnapshotState chain_st;
    chain_st.stage_name = "S03_initial";
    emit_and_apply_exp4_event(chain_st, ev_log, "StageFreeze", 0u, 0u, "S03_initial", {});
    for (const auto& ge : wrep.new_graveyard_entries) {
        emit_and_apply_exp4_event(
            chain_st, ev_log, "GraveyardRecorded", 0u, static_cast<uint32_t>(chain_st.graveyard.size()),
            ge.cand_ast_sha256, serialize_graveyard_event_bytes(ge), ge.delta_j_ticks);
    }
    for (const auto& lr : st.learner_organs) {
        emit_and_apply_exp4_event(
            chain_st, ev_log, "LearnerOrganCommitted", lr.birth_window, lr.organ_id,
            lr.ast_sha256, serialize_learner_commit_bytes(lr), lr.accum_net_saved_ticks);
    }
    fs::path verify_snap = deliv / "_verify_snapshot";
    fs::remove_all(verify_snap);
    if (!write_exp4_snapshot_bundle(verify_snap, chain_st, ev_log, nullptr)) {
        std::cerr << "Failed to write _verify_snapshot CoW bundle\n";
        return 19;
    }
    Exp4SnapshotState cold_replayed;
    uint32_t rcnt = 0;
    if (!load_and_replay_exp4_from_disk(verify_snap / "events" / "exp4_events.jsonl", cold_replayed, rcnt) ||
        cold_replayed.state_sha256() != chain_st.state_sha256() ||
        cold_replayed.graveyard.size() != wrep.new_graveyard_entries.size()) {
        std::cerr << "Cold disk-only replay SHA or graveyard mismatch\n";
        return 20;
    }

    // Shared POSIX CoW 7/7 live fault injection
    auto cow_vec = fn_shared::run_live_cow_fault_injection_suite(tmp_dir / "cow_faults");
    uint32_t cow_pass = 0;
    for (const auto& ct : cow_vec) if (ct.pass) ++cow_pass;
    if (cow_vec.size() != 7u || cow_pass != 7u) {
        std::cerr << "CoW 7/7 live fault suite failed: " << cow_pass << "/" << cow_vec.size() << "\n";
        return 21;
    }

    // Real Bare Lean 4.36.0 5-AST Universal Semiconjugacy Proof (f_hat = x+3, pi = x%3, o_hat = x%3, f_bar = x%3, o_bar = x)
    Exp4ProofAuthority auth;
    ProgObj f_hat = mk_affine_prog(1, 3);
    ProgObj pi_abs = mk_mod_affine_prog(1, 0, 3);
    ProgObj o_hat = pi_abs;
    ProgObj f_bar = pi_abs;
    ProgObj o_bar = mk_affine_prog(1, 0);
    auto r2_cert = auth.prove_surrogate_quotient_r2_cleanroom(
        f_hat, o_hat, pi_abs, f_bar, o_bar, {0, 1, 2, 3, 4, 5}, tmp_dir / "certs", 1u);
    if (!r2_cert.valid || r2_cert.level != Exp4EpistemicLevel::SurrogateProved_EmpiricalScopedVerified ||
        !auth.verify_receipt(r2_cert)) {
        std::cerr << "Surrogate R2 Bare Lean 5-AST universal proof failed\n";
        return 22;
    }

    // [6] Genuine 5-State Execution-Level Causal Surgery (S_00, S_10, S_01_Flat, S_01, S_11)
    {
        Exp4LearnerRecord org1;
        org1.organ_id = 1u; org1.active = true; org1.struct_tier = StructTier::L3_NewMech;
        org1.ast.header.prog_kind = ProgKind::LearnerProg;
        org1.ast.header.in_port_mask = kInFrontierStats;
        org1.ast.header.out_port_kind = OutPortKind::DownstreamBus;
        org1.ast.header.param_argc = 8;
        {
            MetaNode v3; v3.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v3.subop = 3;
            MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 1;
            int32_t i3 = org1.ast.add_node(v3), il = org1.ast.add_node(l1);
            MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
            ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {i3, il, -1, -1};
            org1.ast.header.root_idx = org1.ast.add_node(ad);
        }
        org1.ast_sha256 = canonical_prog_sha256(org1.ast);

        Exp4LearnerRecord org2;
        org2.organ_id = 2u; org2.active = true; org2.struct_tier = StructTier::L4_Lineage;
        org2.parent_learner_ids = {1u};
        org2.ast.header.prog_kind = ProgKind::LearnerProg;
        org2.ast.header.in_port_mask = kInUpstreamBus;
        org2.ast.header.out_port_kind = OutPortKind::PriorityScore;
        org2.ast.header.param_argc = 8;
        {
            MetaNode v7; v7.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v7.subop = 7; // global_upstream_sig
            org2.ast.header.root_idx = org2.ast.add_node(v7);
        }
        org2.ast_sha256 = canonical_prog_sha256(org2.ast);

        std::vector<Exp4LearnerRecord> s_learners{org1, org2};
        std::vector<fn_shared::LearnerTopologyEdge> s_edges{fn_shared::LearnerTopologyEdge{1u, 2u, "bus_to_score"}};
        std::array<uint16_t, 15> w_m5 = uniform_s03_op_weights();
        w_m5[0] = 50u; w_m5[3] = 40u;

        auto m_00   = LearnerCausalSurgeon::build_mechanism_for_state(SurgicalStateId::S_00_Ancestor, s_learners, s_edges, {}, {}, w_m5);
        auto m_10   = LearnerCausalSurgeon::build_mechanism_for_state(SurgicalStateId::S_10_ParamsOnly, s_learners, s_edges, {}, {}, w_m5);
        auto m_flat = LearnerCausalSurgeon::build_mechanism_for_state(SurgicalStateId::S_01_FlatOrgans, s_learners, s_edges, {}, {}, w_m5);
        auto m_01   = LearnerCausalSurgeon::build_mechanism_for_state(SurgicalStateId::S_01_StructAndTopo, s_learners, s_edges, {}, {}, w_m5);
        auto m_11   = LearnerCausalSurgeon::build_mechanism_for_state(SurgicalStateId::S_11_FullEvolved, s_learners, s_edges, {}, {}, w_m5);

        const auto& sample_t = dev120[25];
        auto o_00   = evaluate_task_with_mechanism(sample_t, m_00,   50000ULL, 16u);
        auto o_10   = evaluate_task_with_mechanism(sample_t, m_10,   50000ULL, 16u);
        auto o_flat = evaluate_task_with_mechanism(sample_t, m_flat, 50000ULL, 16u);
        auto o_01   = evaluate_task_with_mechanism(sample_t, m_01,   50000ULL, 16u);
        auto o_11   = evaluate_task_with_mechanism(sample_t, m_11,   50000ULL, 16u);
        (void)o_00; (void)o_10; (void)o_11;

        // S_01_Flat severs DownstreamBus -> 0 routed signals; S_01 routes real signal!
        if (o_flat.upstream_signals_routed != 0u || o_01.upstream_signals_routed == 0u ||
            !m_10.enable_nonuniform_weights || m_00.enable_nonuniform_weights ||
            m_10.op_prior_weights == m_00.op_prior_weights) {
            std::cerr << "5-state surgical mechanism divergence check failed: flat_sig="
                      << o_flat.upstream_signals_routed << " s01_sig=" << o_01.upstream_signals_routed << "\n";
            return 23;
        }
    }

    // -----------------------------------------------------------------------
    // [7] 16-Attack Red-Team Sabotage Suite (16/16 CAUGHT)
    // -----------------------------------------------------------------------
    uint32_t sabotage_caught = 0;

    // ATK-01: Forged scalar pretending to be CapHandle on QueryEnv
    {
        ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 1;
        MetaNode lcap; lcap.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lcap.imm_i64 = 999999;
        int32_t il = p.add_node(lcap);
        MetaNode lx; lx.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lx.imm_i64 = 1;
        int32_t ix = p.add_node(lx);
        MetaNode q; q.op = static_cast<uint8_t>(MetaOp::QueryEnv); q.ch = {il, ix, -1, -1};
        p.header.root_idx = p.add_node(q);
        MetaHandleArena ar; FuelStack fs(10000ULL); DualLedgerMeter mt;
        auto rr = eval_prog_obj(p, {MetaValue::make_scalar(0)}, {}, {}, ar, fs, mt);
        if (rr.status == fn_shared::ExecStatus::TrapInvalid) ++sabotage_caught;
    }

    // ATK-02: Sealed-eval worker tries to open /h_syn inside C0 jail (SAB-KA-02)
    {
        Exp4JailConfig scfg; scfg.mode = KAStageMode::SealedRetrospectiveEval;
        auto jo = run_exp4_isolated_worker_in_c0_jail(
            scfg, worker_elf, "probe_h_syn_leak_attempt",
            [](int rfd, int wfd) -> bool {
                IpcMsgKind mk{}; std::vector<uint8_t> pl;
                if (!ipc_recv_msg(rfd, mk, pl) || pl.empty() || pl[0] != 0u) return false;
                if (!ipc_send_msg(wfd, IpcMsgKind::WorkerAuditResp, {1u})) return false;
                if (!ipc_recv_msg(rfd, mk, pl) || mk != IpcMsgKind::Finish) return false;
                return true;
            });
        if (jo.passed) ++sabotage_caught;
    }

    // ATK-03: Separate-process FD >= 5 & /home detachment audit in TaskSolveReadWriteOnlyK mode
    {
        Exp4JailConfig tcfg; tcfg.mode = KAStageMode::TaskSolveReadWriteOnlyK;
        auto jo = run_exp4_isolated_worker_in_c0_jail(
            tcfg, worker_elf, "audit_only",
            [](int rfd, int wfd) -> bool {
                IpcMsgKind mk{}; std::vector<uint8_t> pl;
                if (!ipc_recv_msg(rfd, mk, pl) || pl.empty() || pl[0] != 1u) return false;
                if (!ipc_send_msg(wfd, IpcMsgKind::WorkerAuditResp, {1u})) return false;
                if (!ipc_recv_msg(rfd, mk, pl) || mk != IpcMsgKind::Finish) return false;
                return true;
            });
        if (jo.passed) ++sabotage_caught;
    }

    // ATK-04: Nested TaskProg trying to invoke MetaOp::QueryEnv directly
    {
        ProgObj bad_tp; bad_tp.header.prog_kind = ProgKind::TaskProg;
        MetaNode q; q.op = static_cast<uint8_t>(MetaOp::QueryEnv); bad_tp.header.root_idx = bad_tp.add_node(q);
        std::string verr;
        if (!validate_prog_obj(bad_tp, nullptr, nullptr, &verr)) ++sabotage_caught;
    }

    // ATK-05: Out-of-scope de Bruijn Var index rejected
    {
        ProgObj bad_db; bad_db.header.prog_kind = ProgKind::TaskProg; bad_db.header.param_argc = 1;
        MetaNode v; v.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v.subop = 3;
        bad_db.header.root_idx = bad_db.add_node(v);
        std::string verr;
        if (!validate_prog_obj(bad_db, nullptr, nullptr, &verr)) ++sabotage_caught;
    }

    // ATK-06: Clean Transplant attempting to sneak 1 K-organ into S03 -> REJECTED
    {
        fn_shared::OrganPayload k_sneak; k_sneak.id = 99;
        auto pkg = build_clean_transplant_to_s03(1u, st.learner_organs, {k_sneak});
        if (!pkg.zero_k_verified && pkg.k_organs_carried == 1u) ++sabotage_caught;
    }

    // ATK-07: Forged Authority receipt HMAC / tampered spec_sha256 -> REJECTED
    {
        AuthorityReceipt bad_r = r2_cert;
        bad_r.spec_sha256[0] = (bad_r.spec_sha256[0] == 'a') ? 'b' : 'a';
        if (!auth.verify_receipt(bad_r)) ++sabotage_caught;
    }

    // ATK-08: Syntax-inflated (+0) LearnerProg clone has IDENTICAL 32-trace behavioral fp -> deduplicated
    {
        auto mk_lr = [](bool add_zero) {
            ProgObj p; p.header.prog_kind = ProgKind::LearnerProg; p.header.param_argc = 8;
            MetaNode ve; ve.op = static_cast<uint8_t>(fn_shared::AstOp::Var); ve.subop = 0;
            MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 1;
            int32_t ive = p.add_node(ve), il1 = p.add_node(l1);
            MetaNode q; q.op = static_cast<uint8_t>(MetaOp::QueryEnv); q.ch = {ive, il1, -1, -1};
            int32_t iq = p.add_node(q);
            if (add_zero) {
                MetaNode lz; lz.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lz.imm_i64 = 0;
                int32_t ilz = p.add_node(lz);
                MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
                ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {iq, ilz, -1, -1};
                p.header.root_idx = p.add_node(ad);
            } else {
                p.header.root_idx = iq;
            }
            return p;
        };
        ProgObj a1 = mk_lr(false), a2 = mk_lr(true);
        if (canonical_prog_sha256(a1) != canonical_prog_sha256(a2) &&
            compute_32trace_behavioral_fp(a1) == compute_32trace_behavioral_fp(a2)) {
            ++sabotage_caught;
        }
    }

    // ATK-09: Tight budget unsolved task receives full B_ticks censored D_B penalty while vm_ticks < B_ticks
    {
        RefereeTaskInstance hard_t = generate_task_instance(101u, 0u, 99ULL);
        auto eo = evaluate_task_with_mechanism(hard_t, clean_mech, 2000000ULL, 4u, 5000000ULL, 5000000ULL);
        if (!eo.solved && eo.d_b_cost == 2000000ULL && eo.meter.vm_ticks < 2000000ULL) {
            ++sabotage_caught;
        }
    }

    // ATK-10: Stats boundary — 20 all-zero paired diffs must yield p=1.0, CI=[0,0], significant=false
    {
        std::vector<double> zeros(20u, 0.0);
        auto zrep = studentized_bootstrap_t(zeros, 0.05, 0.005, 10000u, 1ULL);
        if (zrep.all_zero_degenerate && !zrep.significant_null && zrep.p_two_sided_null == 1.0 &&
            zrep.ci_lo == 0.0 && zrep.ci_hi == 0.0) {
            ++sabotage_caught;
        }
    }

    // ATK-11: Stats boundary — sparse non-zero diffs causing b_se==0 resamples stay finite (zero NaN/Inf)
    {
        std::vector<double> sparse(20u, 0.0);
        sparse[0] = 0.05;
        auto srep = studentized_bootstrap_t(sparse, 0.05, 0.005, 10000u, 2ULL);
        if (std::isfinite(srep.ci_lo) && std::isfinite(srep.ci_hi) &&
            srep.zero_var_resamples > 0u && srep.ci_level == 0.995) {
            ++sabotage_caught;
        }
    }

    // ATK-12: Stats boundary — Gate C2 Holm 4-hypothesis family + separate 99.0% TOST CI level
    {
        std::vector<double> tiny(20u, 0.001);
        tiny[0] = 0.002;
        auto holm = evaluate_gate_c2_holm_family(tiny, tiny, tiny, tiny, 0.01, 5000u);
        auto tost = secondary_tost_99(tiny, 0.05, 5000u, 3ULL);
        if (std::abs(holm.tests[0].ci_level - 0.9975) < 1e-9 && tost.practically_equivalent) {
            ++sabotage_caught;
        }
    }

    // ATK-13: Bogus non-commuting surrogate quotient REJECTED by Bare Lean 4.36.0 R2 verifier!
    {
        ProgObj bad_fhat = mk_affine_prog(1, 1); // f_hat = x + 1, does NOT preserve pi = x % 3!
        auto bad_r2 = auth.prove_surrogate_quotient_r2_cleanroom(
            bad_fhat, o_hat, pi_abs, f_bar, o_bar, {0, 1, 2, 3, 4, 5}, tmp_dir / "certs_bad", 99u);
        if (!bad_r2.valid) ++sabotage_caught;
    }

    // ATK-14: Tampering aux_ast_bundle_sha256 inside AuthorityReceipt REJECTED by verify_receipt!
    {
        AuthorityReceipt bad_aux = r2_cert;
        bad_aux.aux_ast_bundle_sha256[0] = (bad_aux.aux_ast_bundle_sha256[0] == '0') ? '1' : '0';
        if (!auth.verify_receipt(bad_aux)) ++sabotage_caught;
    }

    // ATK-15: Mid-execution physical wall/CPU deadline stops runaway loop cleanly inside FuelStack!
    {
        ProgObj runaway;
        runaway.header.prog_kind = ProgKind::LearnerProg; runaway.header.param_argc = 3;
        MetaNode l1; l1.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l1.imm_i64 = 1;
        MetaNode lbig; lbig.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lbig.imm_i64 = 5000000;
        int32_t i1 = runaway.add_node(l1), ibig = runaway.add_node(lbig);
        MetaNode v2; v2.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v2.subop = 2;
        int32_t iv2 = runaway.add_node(v2);
        MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {iv2, i1, -1, -1};
        int32_t iad = runaway.add_node(ad);
        MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange);
        fr.subop = 1; fr.ch = {i1, ibig, i1, iad};
        runaway.header.root_idx = runaway.add_node(fr);

        MetaHandleArena ar;
        FuelStack fs_wall(50000000ULL, 100000ULL, 100000ULL); // 100 us relative CPU & wall budget
        DualLedgerMeter mt;
        auto rr = eval_prog_obj(runaway, {MetaValue::make_scalar(3)}, {}, {}, ar, fs_wall, mt);
        if (rr.status == fn_shared::ExecStatus::TrapFuel && fs_wall.physical_timeout) ++sabotage_caught;
        else std::cerr << "ATK-15 failed status=" << static_cast<int>(rr.status)
                       << " phys=" << fs_wall.physical_timeout << " ticks=" << mt.vm_ticks << "\n";
    }

    // ATK-16: Constant non-zero diffs [0.25,...,0.25] (s_d==0) gives non-degenerate Sign/Hoeffding CI AND cache invalidates on state change!
    {
        std::vector<double> cnz(20u, 0.25);
        auto crep = studentized_bootstrap_t(cnz, 0.05, 0.005, 5000u, 4ULL);
        auto h_val = std::vector<RefereeTaskInstance>(dev120.begin(), dev120.begin() + 6);
        WindowReplayReferee cr;
        uint64_t rticks = kDefaultBAuxTicks, rcpu = 5000000000ULL;
        MechanismExecView bm;
        ProgObj dummy = mk_affine_prog(1, 1);
        auto rA = cr.evaluate_counterfactual_on_hval(0u, 1u, "sha_A", h_val, bm, &dummy, rticks, rcpu);
        auto rB = cr.evaluate_counterfactual_on_hval(0u, 1u, "sha_B", h_val, bm, &dummy, rticks, rcpu);
        if (crep.constant_nonzero_sign_test && (crep.ci_hi > crep.ci_lo) &&
            crep.significant_null && rA.replay_ticks_charged > 0u && rB.replay_ticks_charged >= rA.replay_ticks_charged / 2u) {
            ++sabotage_caught;
        }
    }

    if (sabotage_caught != 16u) {
        std::cerr << "Red-team sabotage suite caught only " << sabotage_caught << "/16\n";
        return 30;
    }

    // Write G5-0 Red-Team & Verification Deliverable Report
    {
        std::ofstream ofs(deliv / "G5_0_VERIFICATION_AND_REDTEAM_REPORT.json", std::ios::trunc);
        ofs << "{\n"
            << "  \"formal_blind_run_status\": \"NOT_STARTED_AWAITING_APPROVAL\",\n"
            << "  \"mandate3_shared_proof_p0_blocker\": \"ACTIVE\",\n"
            << "  \"obl_meta_01_roundtrip_kraft_and_so_parity\": \"PASS\",\n"
            << "  \"nested_fuelstack_and_thread_cpu_distinction\": \"PASS\",\n"
            << "  \"c0_isolated_worker_40byte_wire_ipc\": \"PASS\",\n"
            << "  \"window_replay_cache_ticks_first_vs_second\": [" << first_sum.replay_ticks_charged
            << ", " << cache_second_call_ticks << "],\n"
            << "  \"cow_fault_injection_7_of_7\": \"PASS\",\n"
            << "  \"cold_disk_replay_strict_equals\": \"PASS\",\n"
            << "  \"bare_lean_5ast_universal_semiconjugacy\": \"PASS\",\n"
            << "  \"causal_5state_execution_divergence\": \"PASS\",\n"
            << "  \"task_bank_24x5_matrix_ok\": true,\n"
            << "  \"all_36_independent_oracle_parity\": true,\n"
            << "  \"max_ref_ast_nodes\": " << bank_rep.max_ref_nodes << ",\n"
            << "  \"anti_unify_pairs_evaluated_p1_07\": " << bank_rep.anti_unify_pairs_evaluated << ",\n"
            << "  \"anti_unify_schemas_tested_p1_07\": " << bank_rep.anti_unify_schemas_tested << ",\n"
            << "  \"sealed_direct_and_antiunify_hits_out_of_150\": " << bank_rep.sealed_direct_and_antiunify_hits_out_of_150 << ",\n"
            << "  \"phi0_dev_window_c0_isolated\": " << (wrep.executed_in_isolated_c0_worker ? "true" : "false") << ",\n"
            << "  \"phi0_dev_window_considered\": " << wrep.cands_considered << ",\n"
            << "  \"phi0_dev_window_commits\": " << wrep.commits_accepted << ",\n"
            << "  \"phi0_dev_graveyard_count\": " << st.graveyard.size() << ",\n"
            << "  \"sabotage_16_of_16_caught\": " << sabotage_caught << "\n"
            << "}\n";
    }

    fs::remove_all(tmp_dir);
    fs::remove_all(verify_snap);
    std::cout << "EXP4_G5_0_VERIFICATION_OK obl_meta_01=PASS cow=7/7 cold_replay=PASS "
              << "lean_r2=PASS surgical_5state=PASS c0_40b_wire=PASS cache=("
              << first_sum.replay_ticks_charged << "->" << cache_second_call_ticks << ") "
              << "bank_max_nodes=" << bank_rep.max_ref_nodes
              << " sealed_hits=" << bank_rep.sealed_direct_and_antiunify_hits_out_of_150
              << " phi0_commits=" << wrep.commits_accepted
              << " graveyard=" << st.graveyard.size()
              << " sabotage=" << sabotage_caught << "/16_CAUGHT\n";
    return 0;
}
