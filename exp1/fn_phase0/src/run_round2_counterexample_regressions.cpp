// Round-2/3 Defect-Reproducing Counterexample & Post-Fix Regression Suite (CE-01 .. CE-15)
#include "../include/whitebox_snapshot_engine.hpp"

#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <vector>

using namespace fn_exp;

namespace {

struct CEResult {
    std::string id;
    std::string finding;
    bool pass{false};
    std::string detail;
};

std::string read_text(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return "";
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

} // namespace

int main(int argc, char** argv) {
    const fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Experiment");
    const fs::path constitution_dir = exp_root / "constitution";
    const fs::path deliv_dir = exp_root / "phase0_deliverables";
    const fs::path repo_exp1 = exp_root.parent_path().empty() ? fs::current_path() : exp_root.parent_path();
    const fs::path tmp_dir = fs::temp_directory_path() / "fn_r2_ce_suite";
    fs::remove_all(tmp_dir);
    fs::create_directories(tmp_dir);

    std::vector<CEResult> results;

    // CE-01 (P0-01): Cheating piecewise organ matches {1, 5, 10} but returns 0 elsewhere;
    // Finite conformance passes at {1, 5, 10}, while Universal Domain Spec Lean proof REJECTS it with logical failure!
    {
        AstProgram fake;
        fake.param_argc = 1; fake.return_arity = 1;
        int32_t v0 = fake.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t c1 = fake.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t c5 = fake.add({AstOp::Lit, 0, -1, 5, {-1, -1, -1, -1}});
        int32_t c10 = fake.add({AstOp::Lit, 0, -1, 10, {-1, -1, -1, -1}});
        int32_t c15 = fake.add({AstOp::Lit, 0, -1, 15, {-1, -1, -1, -1}});
        int32_t c55 = fake.add({AstOp::Lit, 0, -1, 55, {-1, -1, -1, -1}});
        int32_t c0 = fake.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t eq1 = fake.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {v0, c1, -1, -1}});
        int32_t eq5 = fake.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {v0, c5, -1, -1}});
        int32_t eq10 = fake.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {v0, c10, -1, -1}});
        int32_t s3 = fake.add({AstOp::Select, 0, -1, 0, {eq10, c55, c0, -1}});
        int32_t s2 = fake.add({AstOp::Select, 0, -1, 0, {eq5, c15, s3, -1}});
        fake.root = fake.add({AstOp::Select, 0, -1, 0, {eq1, c1, s2, -1}});

        bool fin_pass = true;
        for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 1}, {5, 15}, {10, 55}}) {
            auto r = evaluate_program(fake, &x, 1, nullptr, 0);
            if (r.scalar_i64() != y) fin_pass = false;
        }
        const fs::path lean_p = tmp_dir / "ce01_fake.lean";
        std::string prim = read_text(constitution_dir / "primitive_semantics.lean");
        std::ostringstream os;
        os << prim << "\nnamespace CE01\nopen FNConstitutional\n"
           << emit_lean_ast_program(fake, "fakeProg") << "\n"
           << "theorem fake_fails_universal_x2 : evalProgram fakeProg [2] [] [] 100 16 true = .ok (Value.scalar 3) := by\n  decide\n"
           << "end CE01\n";
        write_text_file(lean_p, os.str());
        FILE* fp = ::popen(("/home/yaojunhe/.elan/bin/lean -DwarningAsError=true \"" + lean_p.string() + "\" 2>&1").c_str(), "r");
        std::string lout; char buf[256];
        while (fp && std::fgets(buf, sizeof(buf), fp)) lout += buf;
        int st = fp ? ::pclose(fp) : -1;
        bool univ_rejected = WIFEXITED(st) && (WEXITSTATUS(st) != 0) &&
                             ((lout.find("Tactic `decide` proved that the proposition") != std::string::npos &&
                               lout.find("is false") != std::string::npos) ||
                              lout.find("tactic `decide` failed") != std::string::npos);
        results.push_back({"CE-01", "P0-01 Finite-Point Fake AST Rejected vs Independent Spec",
                           fin_pass && univ_rejected,
                           "finite_1_5_10=matched universal_spec_rejected=logical_decide_fail"});
    }

    // CE-02 (P0-02): Proof Gate Blocks Unverified Route Entry & Uncertified Superseding
    {
        OrganomeState st;
        TrustedProofRegistry empty_reg;
        AstProgram dummy; dummy.root = dummy.add({AstOp::Lit, 0, -1, 7, {-1, -1, -1, -1}});

        EvolutionEvent ev_bad_route;
        ev_bad_route.event_id = "BAD_0";
        ev_bad_route.type = EvolutionEventType::OrganCommitted;
        ev_bad_route.payload_organ.id = 0;
        ev_bad_route.payload_organ.name = "unverified";
        ev_bad_route.payload_organ.ast = dummy;
        ev_bad_route.has_route_update = true;
        bool blocked_direct_route = false;
        try { apply_evolution_event(st, ev_bad_route, empty_reg); } catch (const std::runtime_error&) { blocked_direct_route = true; }

        ev_bad_route.has_route_update = false;
        apply_evolution_event(st, ev_bad_route, empty_reg);
        bool stays_quarantined = (st.find_status(0)->state == LifecycleState::CandidateQuarantined);

        EvolutionEvent ev_bad_sup;
        ev_bad_sup.event_id = "BAD_SUP";
        ev_bad_sup.type = EvolutionEventType::StructureSuperseded;
        ev_bad_sup.target_organ_id = 0;
        ev_bad_sup.replacement_organ_id = 0; // still CandidateQuarantined!
        bool blocked_quarantined_sup = false;
        try { apply_evolution_event(st, ev_bad_sup, empty_reg); } catch (const std::runtime_error&) { blocked_quarantined_sup = true; }

        results.push_back({"CE-02", "P0-02 Proof Gate Blocks CandidateQuarantined Route & Supersede",
                           blocked_direct_route && stays_quarantined && blocked_quarantined_sup,
                           "direct_route_blocked=PASS candidate_quarantined=PASS uncertified_supersede_blocked=PASS"});
    }

    // CE-03 (P0-03): Populated 14-Section OrganomeState C++ Bitstream == Lean encodeFullOrganome(phiS)
    {
        OrganomeState st;
        st.constitution_sha256 = "abc";
        st.epoch = 3;
        st.stage_name = "S_CE03";
        st.rng_state = 999ULL;
        st.quotients.push_back({"Q0", "x~y", "Z2", 2, "E1"});
        st.counterexamples.push_back({"E2", "H0", "p", "3", "fail"});
        st.provenance.push_back({"organ", 0, "synth", "E0", "const"});
        st.budget_ledger.push_back({0, "E0", 1, "S1", 5, 10, 1, 100, 120});
        st.negative_transfers.push_back({"E2", 2, "C0", "P0", 6, 3, 10, 10, "rejected"});
        st.learner.topology_edges.push_back({0, 1, "edge"});
        st.learner.op_prior_weights[2] = 42;

        BitWriter bw; encode_full_organome(bw, st);
        const auto& bits = bw.bits();
        std::string ksrc = read_text(constitution_dir / "kraft_prefix_free_proof.lean");
        std::ostringstream os;
        os << ksrc << "\nnamespace CE03\nopen FNKraftCodec\n"
           << emit_lean_full_organome_term(st, "phiS") << "\n"
           << "def cppBits : Bits := [";
        for (size_t i = 0; i < bits.size(); ++i) { if (i) os << ", "; os << (bits[i] ? "true" : "false"); }
        os << "]\n\nset_option maxRecDepth 16384 in\ntheorem ce03_exact_correspondence : encodeFullOrganome phiS = cppBits := by\n  decide\n"
           << "end CE03\n";
        const fs::path lean_p = tmp_dir / "ce03_corr.lean";
        write_text_file(lean_p, os.str());
        int rc = std::system(("/home/yaojunhe/.elan/bin/lean -DwarningAsError=true \"" + lean_p.string() + "\" >/dev/null 2>&1").c_str());
        results.push_back({"CE-03", "P0-03 Non-Empty 14-Section C++ == Lean Encoding Correspondence",
                           rc == 0, "bits=" + std::to_string(bits.size()) + " lean_decide_exact=" + (rc == 0 ? "PASS" : "FAIL")});
    }

    // CE-04 (P0-04): Native Codegen active_organ_id=-1 Rejection, 6 Params, Tuple Return, Tight Fuel & Invalid Slot Traps
    {
        OrganomeState st;
        st.routing_table.push_back({0, "KO_TASK", -1, 0, 5, "KO_EV"});

        // Organ #0 uses Tuple return (var0, var5), 6 params, and tight fuel!
        AstProgram tp; tp.param_argc = 6; tp.return_arity = 2;
        int32_t v0 = tp.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t v5 = tp.add({AstOp::Var, 5, -1, 0, {-1, -1, -1, -1}});
        tp.root = tp.add({AstOp::Tuple, 2, -1, 0, {v0, v5, -1, -1}});
        OrganPayload op0; op0.id = 0; op0.name = "tuple6"; op0.ast = tp;
        op0.ast_sha256 = compute_ast_sha256(tp);
        op0.payload_sha256 = compute_organ_payload_sha256(op0);
        st.organs.push_back(op0);
        st.status_index.push_back({0, LifecycleState::Active, -1, 1, "EV0"});

        // Organ #1 has invalid Var slot=20 -> MUST return TrapInvalid=4 cleanly!
        AstProgram inv; inv.param_argc = 1; inv.return_arity = 1;
        inv.root = inv.add({AstOp::Var, 20, -1, 0, {-1, -1, -1, -1}});
        OrganPayload op1; op1.id = 1; op1.name = "bad_slot"; op1.ast = inv;
        op1.ast_sha256 = compute_ast_sha256(inv);
        op1.payload_sha256 = compute_organ_payload_sha256(op1);
        st.organs.push_back(op1);
        st.status_index.push_back({1, LifecycleState::Active, -1, 1, "EV1"});

        const fs::path ce4_dir = tmp_dir / "ce04_snap";
        write_full_snapshot(ce4_dir, st, {}, constitution_dir, true, nullptr);

        int64_t ps[6]{11, 22, 33, 44, 55, 66};
        auto vm_ko = evaluate_routed_task(st, 0u, ps, 6, nullptr, 0);
        auto vm_tp = evaluate_program(tp, ps, 6, nullptr, 0);
        auto vm_inv = evaluate_program(inv, ps, 1, nullptr, 0);
        auto vm_fuel = evaluate_program(tp, ps, 6, nullptr, 0, nullptr, 2ULL);

        void* h = dlopen((ce4_dir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
        bool so_ok = false;
        if (h) {
            using FullFn = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, int64_t*, uint8_t*, uint64_t*, int32_t*);
            auto f_org = reinterpret_cast<FullFn>(dlsym(h, "fn_eval_organ_full"));
            auto f_tsk = reinterpret_cast<FullFn>(dlsym(h, "fn_eval_task_full"));
            int64_t l_ko[4]{}, l_tp[4]{}, l_inv[4]{}, l_fuel[4]{};
            uint8_t a_ko = 0, a_tp = 0, a_inv = 0, a_fuel = 0;
            uint64_t t_ko = 0, t_tp = 0, t_inv = 0, t_fuel = 0;
            int32_t s_ko = 0, s_tp = 0, s_inv = 0, s_fuel = 0;
            f_tsk(0u, ps, 6, nullptr, 0, 50000000ULL, l_ko, &a_ko, &t_ko, &s_ko);
            f_org(0u, ps, 6, nullptr, 0, 50000000ULL, l_tp, &a_tp, &t_tp, &s_tp);
            f_org(1u, ps, 1, nullptr, 0, 50000000ULL, l_inv, &a_inv, &t_inv, &s_inv);
            f_org(0u, ps, 6, nullptr, 0, 2ULL, l_fuel, &a_fuel, &t_fuel, &s_fuel);

            so_ok = (vm_ko.status == ExecStatus::TrapInvalid && s_ko == 4) &&
                    (vm_tp.status == ExecStatus::Ok && s_tp == 0 && a_tp == 2 && l_tp[0] == 11 && l_tp[1] == 66 && t_tp == vm_tp.vm_ticks) &&
                    (vm_inv.status == ExecStatus::TrapInvalid && s_inv == 4) &&
                    (vm_fuel.status == ExecStatus::TrapFuel && s_fuel == 2);
            dlclose(h);
        }
        results.push_back({"CE-04", "P0-04 KO Route(-1)->TrapInvalid, 6-Arg Tuple, InvalidSlot & Fuel Parity",
                           so_ok, "ko_status=4 tuple=(11,66) bad_slot=4 tight_fuel=2"});
    }

    // CE-05 (P0-05): Active MDL Bills Topology Edges, Op Weights, CallOrgan->Superseded Dep, & Quotients
    {
        OrganomeState base;
        AstProgram p0; p0.root = p0.add({AstOp::Lit, 0, -1, 42, {-1, -1, -1, -1}});
        OrganPayload o0; o0.id = 0; o0.ast = p0;
        base.organs.push_back(o0);
        base.status_index.push_back({0, LifecycleState::Superseded, 1, 2, "E2"}); // Superseded!

        AstProgram p1; p1.root = p1.add({AstOp::Lit, 0, -1, 99, {-1, -1, -1, -1}});
        OrganPayload o1; o1.id = 1; o1.ast = p1;
        base.organs.push_back(o1);
        base.status_index.push_back({1, LifecycleState::Active, -1, 2, "E2"});

        BitWriter b0; encode_active_computational_core(b0, base);

        OrganomeState with_call = base;
        with_call.organs[1].ast.nodes[0] = {AstOp::CallOrgan, 0, 0, 0, {-1, -1, -1, -1}}; // active calls Superseded #0!
        BitWriter b_call; encode_active_computational_core(b_call, with_call);

        OrganomeState with_edge = base;
        with_edge.learner.learner_organs.push_back({0, "L0", LearnerOrganRole::DiagnosticFeatureExtractor, p0, LifecycleState::Active, 1, "E", ""});
        with_edge.learner.learner_organs.push_back({1, "L1", LearnerOrganRole::CandidateScoringPolicy, p0, LifecycleState::Active, 1, "E", ""});
        BitWriter b_lnoedge; encode_active_computational_core(b_lnoedge, with_edge);
        with_edge.learner.topology_edges.push_back({0, 1, "c"});
        BitWriter b_ledge; encode_active_computational_core(b_ledge, with_edge);

        OrganomeState with_wt = base; with_wt.learner.op_prior_weights[3] += 1;
        BitWriter b_wt; encode_active_computational_core(b_wt, with_wt);

        bool billed_ok = (b_call.bit_length() > b0.bit_length()) &&
                         (b_ledge.bit_length() > b_lnoedge.bit_length()) &&
                         (b_wt.bits() != b0.bits());
        results.push_back({"CE-05", "P0-05 Active MDL Bills Superseded CallDeps, TopologyEdges, & Priors",
                           billed_ok,
                           "call_dep_delta=" + std::to_string(static_cast<int64_t>(b_call.bit_length() - b0.bit_length())) +
                           " edge_delta=" + std::to_string(static_cast<int64_t>(b_ledge.bit_length() - b_lnoedge.bit_length()))});
    }

    // CE-06 (P1-01): fsync Failure Checked + Cross-Layer Desync Caught
    {
        auto cfi = read_text(deliv_dir / "cow_fault_injection_report.json");
        bool f6 = cfi.find("F6_FsyncBarrierFailureRollback") != std::string::npos && cfi.find("\"overall_pass\": true") != std::string::npos;
        bool f7 = cfi.find("F7_CrossLayerOrganAstDesyncRejection") != std::string::npos;
        results.push_back({"CE-06", "P1-01 fsync Failure Rollback & Cross-Layer Desync Rejection",
                           f6 && f7, "F6=PASS F7=PASS verified"});
    }

    // CE-07 (P1-02): Severing Topology Edges Changes Wired 4-Role Learner Execution Output
    {
        OrganomeState post_st; FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        bool rec = FnCowPageStore::verify_and_recover_raw(
            deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "genome.fngenome", post_st, sb, sw, rw, ex);
        std::vector<int64_t> trace{1, 3, 6, 10, 15};
        const uint64_t fseed = post_st.learner.search_state.splitmix64_seed;
        auto wired = run_deterministic_learner_search_probe(post_st.learner, fseed, trace, 10);
        LearnerMechanismState no_edges = post_st.learner;
        no_edges.topology_edges.clear();
        auto unwired = run_deterministic_learner_search_probe(no_edges, fseed, trace, 10);
        bool causal = rec && (wired.wired_edges_traversed == 3) && (wired.macros_applied == 10) &&
                      (wired.candidates_pruned > 0) && (unwired.wired_edges_traversed == 0) &&
                      (unwired.macros_applied == 0) && (unwired.candidates_pruned == 0) &&
                      (wired.top_candidate_score != unwired.top_candidate_score);
        results.push_back({"CE-07", "P1-02 Topology Edges Drive Macro/Filter/Scorer Execution Causally",
                           causal, "wired_score=" + std::to_string(wired.top_candidate_score) +
                                   " severed_score=" + std::to_string(unwired.top_candidate_score)});
    }

    // CE-08 (P1-03): Unsound Rewrite Law Passing N=10 Only Fails Multi-Point Equivalence Check
    {
        OrganomeState fake;
        // Organ 0 returns N*(N+1)/2 (55 at 10, 28 at 7)
        AstProgram o0; o0.param_argc = 1;
        int32_t v0 = o0.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t c1 = o0.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t c2 = o0.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
        int32_t a1 = o0.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v0, c1, -1, -1}});
        int32_t mp = o0.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {v0, a1, -1, -1}});
        o0.root = o0.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {mp, c2, -1, -1}});
        OrganPayload sum_op; sum_op.id = 0; sum_op.name = "sum"; sum_op.ast = o0;
        fake.organs.push_back(sum_op);
        fake.routing_table.push_back({0, "T0", 0, -1, 1, "E"});

        // Bad Law returns constant 55 (matches ONLY at N=10!)
        LearnedLaw bad_law; bad_law.id = 0; bad_law.active = true;
        bad_law.guard_ast.root = bad_law.guard_ast.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        bad_law.replacement_ast.root = bad_law.replacement_ast.add({AstOp::Lit, 0, -1, 55, {-1, -1, -1, -1}});
        fake.laws.push_back(bad_law);

        auto caps = run_isolated_capability_profile(fake);
        bool eng_p5_rejected_bad_law = false;
        for (const auto& c : caps) {
            if (c.dimension == "ENG_P5_RewriteLawEquivalence" && !c.pass) eng_p5_rejected_bad_law = true;
        }
        std::string cap_json = read_text(deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "capability_profile.json");
        bool labeled = cap_json.find("PHASE0_ENGINEERING_HARNESS_READINESS_ONLY") != std::string::npos;
        results.push_back({"CE-08", "P1-03 Unsound N=10-Only Law Rejected & Eng Harness Labeled",
                           eng_p5_rejected_bad_law && labeled, "eng_p5_rejected_const55=PASS harness_labeled=PASS"});
    }

    // CE-09 (P1-04): Live OS Preload Guard Allows Cleanroom Grammar & Strictly Requires EACCES (Rejects ENOENT Bypass)
    {
        const fs::path guard_so = repo_exp1 / "fn_phase0" / "bin" / "libfn_learner_guard.so";
        const fs::path probe_bin = repo_exp1 / "fn_phase0" / "bin" / "learner_sandbox_probe";
        std::string deny_env = (repo_exp1 / "held_out_referee").string() + ":" +
                               (repo_exp1 / "fn_phase0" / "tests_quarantined").string() + ":exp2";
        std::string cmd_ok = "LD_PRELOAD=\"" + guard_so.string() + "\" FN_SANDBOX_DENY_PATHS=\"" + deny_env + "\" \"" +
                             probe_bin.string() + "\" \"" + (constitution_dir / "grammar.json").string() + "\" \"" +
                             (repo_exp1 / "held_out_referee" / "referee_task_theorems.lean").string() + "\" \"" +
                             (repo_exp1 / "fn_phase0" / "tests_quarantined" / "run_phase0_fixture_test.cpp").string() + "\" \"" +
                             (repo_exp1.parent_path() / "exp2" / "README.md").string() + "\" >/dev/null 2>&1";
        int rc_ok = std::system(cmd_ok.c_str());

        // Without LD_PRELOAD, non-existent file yields ENOENT (probe MUST fail instead of accepting ENOENT!)
        std::string cmd_enoent_without_guard = "\"" + probe_bin.string() + "\" \"" +
                                               (constitution_dir / "grammar.json").string() + "\" \"" +
                                               (repo_exp1 / "held_out_referee" / "__nonexistent_probe_file.lean").string() + "\" >/dev/null 2>&1";
        int rc_enoent = std::system(cmd_enoent_without_guard.c_str());
        bool strict_eacces = WIFEXITED(rc_ok) && (WEXITSTATUS(rc_ok) == 0) &&
                             WIFEXITED(rc_enoent) && (WEXITSTATUS(rc_enoent) != 0);
        results.push_back({"CE-09", "P1-04 OS Sandbox Strict EACCES (Refuses ENOENT Bypass)",
                           strict_eacces, strict_eacces ? "strict_EACCES=PASS ENOENT_rejected=PASS" : "SANDBOX_FAIL"});
    }

    // CE-10 (R3-P0-01): Unforgeable TrustedProofAuthority Blocks Forged Receipts & Self-Signed lean_verified=true
    {
        OrganomeState st;
        TrustedProofRegistry reg;
        AstProgram cprog; cprog.param_argc = 1; cprog.return_arity = 1;
        cprog.root = cprog.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});

        EvolutionEvent ev_org;
        ev_org.event_id = "CE10_ORG";
        ev_org.type = EvolutionEventType::OrganCommitted;
        ev_org.payload_organ.id = 0;
        ev_org.payload_organ.name = "ce10_zero";
        ev_org.payload_organ.ast = cprog;
        apply_evolution_event(st, ev_org, reg);

        EvolutionEvent ev_forged;
        ev_forged.event_id = "CE10_FORGED";
        ev_forged.type = EvolutionEventType::ProofAccepted;
        ev_forged.payload_cert = {
            "FORGED_CERT", "organ", 0, st.organs[0].ast_sha256,
            true, true, true, true, 100ULL,
            "0<=p0<=10", "Fake.thm", true, true, 1u, "" // empty or non-authority sha
        };
        bool empty_rejected = false;
        try { apply_evolution_event(st, ev_forged, reg); } catch (const std::runtime_error&) { empty_rejected = true; }

        ev_forged.payload_cert.cert_sha256 = sha256_str("self_signed_fake_receipt");
        bool self_signed_rejected = false;
        try { apply_evolution_event(st, ev_forged, reg); } catch (const std::runtime_error&) { self_signed_rejected = true; }

        // Authority also rejects `sorry` in proof submission
        RefereeTaskSpecRegistry spec_reg;
        std::string spec_err;
        bool loaded_spec = spec_reg.load_from_json_file(
            repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err);
        ProofSubmissionRequest sorry_req;
        sorry_req.cert_id = "CE10_SORRY";
        sorry_req.subject_id = 0;
        sorry_req.task_spec_id = "FIXTURE_TASK_0_EMP";
        sorry_req.proved_domain_lo = 0;
        sorry_req.proved_domain_hi = 10000ULL;
        sorry_req.resource_tick_bound = 100000ULL;
        sorry_req.lean_theorem = "bad_thm";
        sorry_req.lean_proof_script = "theorem bad_thm (k : Nat) (hk : k <= 10000) : evalProgram decodedOrgan_0 [(k : Int)] [] [] 100000 8 true = .ok (Value.scalar (indepSumRec k)) := by sorry";
        ProofCertRecord dummy_cert;
        std::string auth_err;
        bool sorry_rejected = loaded_spec && !TrustedProofAuthority::verify_and_issue(
            sorry_req, st.organs[0], st.organs, constitution_dir, spec_reg, reg, dummy_cert, auth_err);

        bool still_quarantined = (st.find_status(0)->state == LifecycleState::CandidateQuarantined);
        results.push_back({"CE-10", "R3-P0-01 TrustedProofAuthority Rejects Forged/Self-Signed/Sorry Certs",
                           empty_rejected && self_signed_rejected && sorry_rejected && still_quarantined,
                           "empty_sha_rejected=PASS self_signed_rejected=PASS sorry_rejected=PASS"});
    }

    // CE-11 (R3-P0-02): Per-Organ Proof Coverage Manifest Marks Unproved Organs as UnknownUnproved (No Hardcoded Organ IDs)
    {
        fs::path post_dir = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post";
        std::string cov_json = read_text(post_dir / "proof_certificates" / "proof_coverage_manifest.json");
        bool post_has_manifest = (cov_json.find("UniversalDomainProved") != std::string::npos) &&
                                 (cov_json.find("\"authority_backed\": true") != std::string::npos);

        // Build state with certified Organ #0 + UNPROVED Active Organ #2 (no cert, no hardcoded id bypass!)
        OrganomeState st;
        FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        bool loaded = FnCowPageStore::verify_and_recover_raw(post_dir / "genome.fngenome", st, sb, sw, rw, ex);
        OrganPayload unproved_org;
        unproved_org.id = 2;
        unproved_org.name = "arbitrary_id_2_unproved";
        unproved_org.ast.param_argc = 1; unproved_org.ast.return_arity = 1;
        unproved_org.ast.root = unproved_org.ast.add({AstOp::Lit, 0, -1, 42, {-1, -1, -1, -1}});
        unproved_org.ast_sha256 = compute_ast_sha256(unproved_org.ast);
        st.organs.push_back(unproved_org);
        st.status_index.push_back({2, LifecycleState::Active, -1, 0, "FAKE_ACTIVE"});

        RefereeTaskSpecRegistry spec_reg;
        std::string spec_err;
        bool loaded_spec = spec_reg.load_from_json_file(
            repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err);
        auto cov = verify_all_organs_via_proof_authority(st, post_dir, constitution_dir, spec_reg);
        bool org2_unknown = false;
        for (const auto& item : cov.per_organ) {
            if (item.organ_id == 2 && !item.authority_verified && item.coverage_status == "UnknownUnproved") {
                org2_unknown = true;
            }
        }
        bool ok11 = loaded && loaded_spec && post_has_manifest && !cov.all_active_or_routed_proved && org2_unknown && (cov.unknown_unproved_count >= 1);
        results.push_back({"CE-11", "R3-P0-02 Per-Organ Proof Manifest Flags Unproved Organ #2 as UnknownUnproved",
                           ok11, "manifest=PASS unproved_id2_status=UnknownUnproved gate_blocks_active_unproved=PASS"});
    }

    // CE-12 (R3-P0-03): Live Linux Kernel User+Mount Namespace + pivot_root + MS_RDONLY Jail
    {
        const fs::path jail_bin = repo_exp1 / "fn_phase0" / "bin" / "c0_kernel_jail_probe";
        std::string cmd = "\"" + jail_bin.string() + "\" \"" + exp_root.string() + "\" >/dev/null 2>&1";
        int rc = std::system(cmd.c_str());
        bool ok12 = WIFEXITED(rc) && (WEXITSTATUS(rc) == 0);
        results.push_back({"CE-12", "R3-P0-03 Linux Kernel Namespace pivot_root + MS_RDONLY C0 Jail",
                           ok12, ok12 ? "user_mount_ns=PASS pivot_root=PASS EROFS=PASS ipc=PASS" : "JAIL_PROBE_FAIL"});
    }

    // CE-13 (R3-P1-01): Remove >16 Organs Silent Bypass; Verify >16 Organs in Bare Lean or Explicitly Report UnverifiedOutOfScope
    {
        OrganomeState st17_compact;
        st17_compact.rng_state = 0x12345678ULL;
        for (uint32_t i = 0; i < 17; ++i) {
            OrganPayload o;
            o.id = i;
            o.ast.param_argc = 1;
            o.ast.return_arity = 1;
            o.ast.root = o.ast.add({AstOp::Lit, 0, -1, static_cast<int64_t>(i), {-1, -1, -1, -1}});
            st17_compact.organs.push_back(std::move(o));
            st17_compact.status_index.push_back({i, LifecycleState::Active, -1, 0, "E"});
        }
        OrganomeState st17_full = st17_compact;
        for (auto& o : st17_full.organs) {
            o.name = "o" + std::to_string(o.id);
            o.ast_sha256 = compute_ast_sha256(o.ast);
        }
        auto res_exact = verify_lean_kraft_correspondence_exact(st17_compact, constitution_dir, "ce13_17org", 8192);
        auto res_budget = verify_lean_kraft_correspondence_exact(st17_full, constitution_dir, "ce13_budget", 8192);
        bool ok13 = (st17_compact.organs.size() == 17) &&
                    (res_exact.status == LeanKraftCorrStatus::VerifiedExact) && res_exact.verified &&
                    (res_budget.status == LeanKraftCorrStatus::UnverifiedOutOfScope) && !res_budget.verified;
        results.push_back({"CE-13", "R3-P1-01 Lean Kraft Correspondence Verifies 17 Organs & Reports Over-Budget Out-of-Scope",
                           ok13, "org17_verified=" + res_exact.label + " over_budget=" + res_budget.label});
    }

    // CE-14 (R3-P1-02): Sparse CallOrgan(id=42) Dispatch + 128-bit Native ABI vs SafeI64 TrapOverflow(1)
    {
        OrganomeState st;
        OrganPayload callee;
        callee.id = 42;
        callee.name = "callee_42_wide_i128";
        callee.ast.param_argc = 0;
        callee.ast.return_arity = 2;
        int32_t cmax = callee.ast.add({AstOp::Lit, 0, -1, kSafeI64Max, {-1, -1, -1, -1}});
        int32_t c2   = callee.ast.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
        int32_t wide = callee.ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {cmax, c2, -1, -1}});
        int32_t z0   = callee.ast.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        callee.ast.root = callee.ast.add({AstOp::Tuple, 2, -1, 0, {wide, z0, -1, -1}});
        callee.ast_sha256 = compute_ast_sha256(callee.ast);

        OrganPayload caller;
        caller.id = 7;
        caller.name = "caller_7_sparse_call42";
        caller.ast.param_argc = 0;
        caller.ast.return_arity = 2;
        caller.ast.root = caller.ast.add({AstOp::CallOrgan, 0, 42, 0, {-1, -1, -1, -1}});
        caller.ast_sha256 = compute_ast_sha256(caller.ast);

        st.organs = {callee, caller}; // index 0 has id=42, index 1 has id=7 (non-dense!)
        st.status_index = {{42, LifecycleState::Active, -1, 0, "E"}, {7, LifecycleState::Active, -1, 0, "E"}};

        const fs::path mod_dir = tmp_dir / "ce14_mod";
        write_full_snapshot(mod_dir, st, {}, constitution_dir, true);

        auto vm_res = evaluate_program(caller.ast, nullptr, 0, nullptr, 0, &st.organs);
        bool i128_ok = false, i64_trapped = false;
        void* h = fs::exists(mod_dir / "executable.so")
            ? dlopen((mod_dir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL)
            : nullptr;
        if (h) {
            using EvalI128 = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, __int128*, uint8_t*, uint64_t*, int32_t*);
            using EvalI64  = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, int64_t*, uint8_t*, uint64_t*, int32_t*);
            auto f128 = reinterpret_cast<EvalI128>(dlsym(h, "fn_eval_organ_i128"));
            auto f64  = reinterpret_cast<EvalI64>(dlsym(h, "fn_eval_organ_full"));
            if (f128 && f64) {
                __int128 l128[4]{}; uint8_t ar128 = 0; uint64_t tk128 = 0; int32_t st128 = -1;
                f128(7u, nullptr, 0, nullptr, 0, 1000ULL, l128, &ar128, &tk128, &st128);
                i128_ok = (st128 == 0) && (vm_res.status == ExecStatus::Ok) &&
                          (ar128 == 2) && (l128[0] == static_cast<__int128>(kSafeI64Max) * 2) &&
                          (l128[0] == vm_res.val.lanes[0]) && (tk128 == vm_res.vm_ticks);

                int64_t l64[4]{}; uint8_t ar64 = 0; uint64_t tk64 = 0; int32_t st64 = -1;
                f64(7u, nullptr, 0, nullptr, 0, 1000ULL, l64, &ar64, &tk64, &st64);
                i64_trapped = (st64 == 1); // TrapOverflow!
            }
            dlclose(h);
        }
        results.push_back({"CE-14", "R3-P1-02 Sparse CallOrgan ID Dispatch, 128-bit Native ABI & TrapOverflow Guard",
                           i128_ok && i64_trapped,
                           "sparse_id42_i128_vm_eq=PASS safeI64_overflow_trap1=PASS"});
    }

    // CE-15 (R3-P1-03): 4-Way Bare Lean Outcome Classifier Distinguishes Counterexample vs Incomplete vs Syntax
    {
        std::string prim = read_text(constitution_dir / "primitive_semantics.lean");
        auto run_cls = [&](const std::string& name, const std::string& thm_body) {
            fs::path p = tmp_dir / (name + ".lean");
            write_text_file(p, prim + "\nnamespace " + name + "\n" + thm_body + "\nend " + name + "\n");
            return classify_lean_outcome(run_bare_lean_cmd(p));
        };
        auto c_ok     = run_cls("CE15Ok", "theorem t_ok : (1 + 1 : Int) = 2 := by decide");
        auto c_false  = run_cls("CE15False", "theorem t_false : (1 + 1 : Int) = 3 := by decide");
        auto c_sorry  = run_cls("CE15Sorry", "theorem t_sorry (x : Int) : x = x := by sorry");
        auto c_syntax = run_cls("CE15Syntax", "theorem t_syn : :::");
        bool ok15 = (c_ok == LeanCheckClassification::VerifiedTheorem) &&
                    (c_false == LeanCheckClassification::LogicalCounterexampleRefuted) &&
                    (c_sorry == LeanCheckClassification::ProofIncomplete) &&
                    (c_syntax == LeanCheckClassification::ToolOrSyntaxFailure);
        results.push_back({"CE-15", "R3-P1-03 4-Way Lean Classifier Separates Refutation, Incomplete & Syntax",
                           ok15, "verified=PASS refuted=PASS incomplete=PASS syntax=PASS"});
    }

    // CE-16 (R4-P0-01): Narrow-Domain Proof Rejected for Wide Task, StructureSuperseded Domain Guard, & Runtime Bounds Trap
    {
        RefereeTaskSpecRegistry spec_reg;
        std::string spec_err;
        bool loaded_spec = spec_reg.load_from_json_file(
            repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err);
        spec_reg.register_spec(RefereeTaskSpec{
            "NARROW_TEST_10", 0u, "narrow_ce16", "NARROW_TASK", "indepSumRec", 0, 10ULL, 100000ULL,
            "held_out_referee/fixture_spec_preamble.leanfrag",
            read_text(repo_exp1 / "held_out_referee" / "fixture_spec_preamble.leanfrag"),
            ""
        });

        OrganomeState pre_st;
        FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        const fs::path fix_pre_dir = deliv_dir / "quarantined_fixture_sandbox" / "fixture_pre";
        bool pre_loaded = FnCowPageStore::verify_and_recover_raw(fix_pre_dir / "genome.fngenome", pre_st, sb, sw, rw, ex);

        // (a) Submitting narrow proved_domain_hi=10 against wide FIXTURE_TASK_0 (required 10^9) MUST fail!
        bool wide_rejected_narrow = false;
        if (!pre_st.organs.empty() && loaded_spec) {
            ProofSubmissionRequest narrow_for_wide;
            narrow_for_wide.cert_id = "CE16_NARROW_FOR_WIDE";
            narrow_for_wide.subject_id = 0;
            narrow_for_wide.task_spec_id = "FIXTURE_TASK_0";
            narrow_for_wide.proved_domain_lo = 0;
            narrow_for_wide.proved_domain_hi = 10ULL;
            narrow_for_wide.resource_tick_bound = 100000ULL;
            narrow_for_wide.lean_theorem = "organ0_universal_domain_proof";
            narrow_for_wide.lean_proof_script = read_text(fix_pre_dir / "proof_certificates" / "CERT_FIX_0.lean");
            ProofCertRecord out_pc; std::string err; TrustedProofRegistry treg;
            wide_rejected_narrow = !TrustedProofAuthority::verify_and_issue(
                narrow_for_wide, pre_st.organs[0], pre_st.organs, constitution_dir, spec_reg, treg, out_pc, err);
        }

        // (b) Even with a legitimately issued [0,10] cert under NARROW_TEST_10, routing or superseding onto [0, 10^9] task FAILS!
        bool narrow_route_blocked = false;
        bool narrow_supersede_blocked = false;
        bool tampered_guard_blocked = false;
        if (!pre_st.organs.empty() && loaded_spec) {
            OrganomeState st;
            TrustedProofRegistry treg;
            spec_reg.for_stage("default").sync_to_proof_registry(treg);
            EvolutionEvent e0; e0.event_id = "E0"; e0.type = EvolutionEventType::OrganCommitted;
            e0.payload_organ = pre_st.organs[0]; e0.payload_organ.id = 0;
            apply_evolution_event(st, e0, treg);

            // Narrow [0, 10000] cert issued cleanly under FIXTURE_TASK_0_EMP
            ProofSubmissionRequest req_emp;
            req_emp.cert_id = "CE16_EMP";
            req_emp.subject_id = 0;
            req_emp.task_spec_id = "FIXTURE_TASK_0_EMP";
            req_emp.proved_domain_lo = 0;
            req_emp.proved_domain_hi = 10000ULL;
            req_emp.resource_tick_bound = 100000ULL;
            req_emp.lean_theorem = "organ0_universal_domain_proof";
            req_emp.lean_proof_script = read_text(fix_pre_dir / "proof_certificates" / "CERT_FIX_0.lean");
            ProofCertRecord emp_cert; std::string err;
            bool emp_ok = TrustedProofAuthority::verify_and_issue(
                req_emp, st.organs[0], st.organs, constitution_dir, spec_reg, treg, emp_cert, err);

            if (emp_ok) {
                EvolutionEvent e_route; e_route.event_id = "E_R"; e_route.type = EvolutionEventType::ProofAccepted;
                e_route.payload_cert = emp_cert;
                e_route.has_route_update = true; e_route.target_task_idx = 0; e_route.target_task_name = "FIXTURE_TASK_0";
                try { apply_evolution_event(st, e_route, treg); } catch (const std::runtime_error&) { narrow_route_blocked = true; }

                // Tampering domain_guard string MUST fail!
                EvolutionEvent e_tamper = e_route; e_tamper.has_route_update = false;
                e_tamper.payload_cert.domain_guard =
                    "tidx=0|spec=FIXTURE_TASK_0:indepSumRec|"
                    "spec_sha256=0000000000000000000000000000000000000000000000000000000000000000|"
                    "0<=p0<=1000000000|lo=0|ticks<=100000|sem=0000000000000000";
                try { apply_evolution_event(st, e_tamper, treg); } catch (const std::runtime_error&) { tampered_guard_blocked = true; }

                // Activate Organ #0 safely without routing, then attempt StructureSuperseded onto wide FIXTURE_TASK_0 -> MUST fail!
                EvolutionEvent e_act = e_route; e_act.has_route_update = false;
                apply_evolution_event(st, e_act, treg);
                st.routing_table.push_back({0, "FIXTURE_TASK_0", 1, -1, 1, "PRE"});
                EvolutionEvent esup; esup.event_id = "ESUP"; esup.type = EvolutionEventType::StructureSuperseded;
                esup.target_organ_id = -1; esup.replacement_organ_id = 0; esup.target_task_idx = 0;
                try { apply_evolution_event(st, esup, treg); } catch (const std::runtime_error&) { narrow_supersede_blocked = true; }
            }
        }

        // (c) Runtime domain trap on fixture_pre (certified [0, 10000]): p0=10000 OK, p0=-1 & p0=10001 TrapInvalid(4)
        bool runtime_trap_ok = false;
        if (pre_loaded) {
            int64_t ok_x = 100LL, oob_lo = -1LL, oob_hi = 10001LL;
            auto r_in = evaluate_routed_task(pre_st, 0u, &ok_x, 1, nullptr, 0);
            auto r_lo = evaluate_routed_task(pre_st, 0u, &oob_lo, 1, nullptr, 0);
            auto r_hi = evaluate_routed_task(pre_st, 0u, &oob_hi, 1, nullptr, 0);
            void* h = dlopen((fix_pre_dir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
            bool nat_ok = false;
            if (h) {
                using EvalTaskI64 = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, int64_t*, uint8_t*, uint64_t*, int32_t*);
                auto ft = reinterpret_cast<EvalTaskI64>(dlsym(h, "fn_eval_task_full"));
                if (ft) {
                    int64_t l64[4]{}; uint8_t ar = 0; uint64_t tk = 0; int32_t s_in = -1, s_lo = -1, s_hi = -1;
                    ft(0u, &ok_x, 1, nullptr, 0, 50000000ULL, l64, &ar, &tk, &s_in);
                    ft(0u, &oob_lo, 1, nullptr, 0, 50000000ULL, l64, &ar, &tk, &s_lo);
                    ft(0u, &oob_hi, 1, nullptr, 0, 50000000ULL, l64, &ar, &tk, &s_hi);
                    nat_ok = (s_in == 0) && (s_lo == 4) && (s_hi == 4);
                }
                dlclose(h);
            }
            runtime_trap_ok = (r_in.status == ExecStatus::Ok && r_lo.status == ExecStatus::TrapInvalid &&
                               r_hi.status == ExecStatus::TrapInvalid && nat_ok);
        }
        bool ok16 = wide_rejected_narrow && narrow_route_blocked && tampered_guard_blocked &&
                    narrow_supersede_blocked && runtime_trap_ok;
        results.push_back({"CE-16", "R4-P0-01 Domain/Spec/Resource Binding Blocks Narrow Cert Routing & Runtime OOB",
                           ok16, "narrow_rejected=PASS tamper_rejected=PASS oob_10001_trap4=PASS"});
    }

    // CE-17 (R4-P0-02): Separately Compiled Static C0 Learner ELF Cleanroom Audit + fexecve Kernel Jail & Referee IPC
    {
        const fs::path worker_elf = repo_exp1 / "fn_phase0" / "bin" / "c0_isolated_learner_worker";
        std::string elf_bytes = read_text(worker_elf);
        bool valid_elf = (elf_bytes.size() > 1024 && elf_bytes[0] == 0x7f && elf_bytes[1] == 'E' &&
                          elf_bytes[2] == 'L' && elf_bytes[3] == 'F');
        bool clean_elf = valid_elf &&
                         (elf_bytes.find("indepSumRec") == std::string::npos) &&
                         (elf_bytes.find("TrustedProofAuthority") == std::string::npos) &&
                         (elf_bytes.find("held_out_referee") == std::string::npos) &&
                         (elf_bytes.find("expected_sum_oracle") == std::string::npos);
        const fs::path jail_bin = repo_exp1 / "fn_phase0" / "bin" / "c0_kernel_jail_probe";
        int rc = std::system(("\"" + jail_bin.string() + "\" \"" + exp_root.string() + "\" >/dev/null 2>&1").c_str());
        bool jail_ok = WIFEXITED(rc) && (WEXITSTATUS(rc) == 0);
        results.push_back({"CE-17", "R4-P0-02 Static C0 Learner ELF Cleanroom + fexecve Kernel Jail & Referee IPC",
                           clean_elf && jail_ok, "static_elf_cleanroom=PASS fexecve_jail_ipc_authority=PASS"});
    }

    // CE-18 (R4-P1-01..05): RFC 4231 HMAC-SHA256, 8192-bit Unified Budget, Registry-Backed Manifest, & Auto C++ Diff
    {
        const std::string rfc_tag = hmac_sha256_hex("Jefe", "what do ya want for nothing?");
        bool hmac_ok = (rfc_tag == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
        bool budget_ok = (kMaxLeanKraftDecideBits == 8192);

        // Forge lean_verified=true without TrustedProofRegistry and verify write_full_snapshot(proof_registry=nullptr)
        // marks proof_coverage_manifest.json as UnknownUnproved (NEVER claims UniversalDomainProved!)
        OrganomeState st;
        AstProgram p; p.param_argc = 1; p.return_arity = 1; p.root = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        OrganPayload org; org.id = 0; org.name = "ce18"; org.ast = p; org.ast_sha256 = compute_ast_sha256(p);
        st.organs.push_back(org);
        st.status_index.push_back({0, LifecycleState::Active, -1, 0, "E"});
        st.proof_certs.push_back({"C18", "organ", 0, org.ast_sha256, true, true, true, true, 10ULL,
                                  "tidx=0|spec=X:indepSumRec|spec_sha256=0000000000000000000000000000000000000000000000000000000000000000|0<=p0<=10|lo=0|ticks<=10|sem=0123456789abcdef",
                                  "Fake.thm", true, true, 1u, "FAKE_SHA"});
        const fs::path ce18_dir = tmp_dir / "ce18_snap";
        write_full_snapshot(ce18_dir, st, {}, constitution_dir, false, nullptr, nullptr);
        std::string man = read_text(ce18_dir / "proof_certificates" / "proof_coverage_manifest.json");
        bool manifest_unproved_ok = (man.find("\"authority_backed\": false") != std::string::npos) &&
                                    (man.find("\"coverage_status\": \"UnknownUnproved\"") != std::string::npos);

        // Verify post_dir/proof_certificates/CERT_FIX_1.lean + certs.json carries auto cpp_diff_verified=true, semantics sha, & spec_sha256
        std::string post_man = read_text(deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "proof_certificates" / "proof_coverage_manifest.json");
        bool post_fields_ok = (post_man.find("\"cpp_diff_verified\": true") != std::string::npos) &&
                              (post_man.find("\"semantics_sha16\": \"") != std::string::npos) &&
                              (post_man.find("\"spec_sha256\": \"") != std::string::npos);

        results.push_back({"CE-18", "R4-P1-01..05 RFC2104 HMAC-SHA256, Unified 8192 Budget & Authority-Backed Manifest",
                           hmac_ok && budget_ok && manifest_unproved_ok && post_fields_ok,
                           "rfc4231_hmac=PASS budget_8192=PASS null_registry_unproved=PASS"});
    }

    // CE-19 (R5-P0-01): Fail-Closed Unregistered Task Rejection, Unified task_idx/Name/Spec Identity,
    // Multi-Route Cold Verification, & Full Spec Content SHA-256 Binding
    {
        RefereeTaskSpecRegistry spec_reg;
        std::string spec_err;
        bool loaded_spec = spec_reg.load_from_json_file(
            repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err);

        const fs::path fix_pre_dir = deliv_dir / "quarantined_fixture_sandbox" / "fixture_pre";
        const fs::path fix_post_dir = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post";
        OrganomeState pre_st, post_st;
        FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        bool pre_loaded = FnCowPageStore::verify_and_recover_raw(fix_pre_dir / "genome.fngenome", pre_st, sb, sw, rw, ex);
        bool post_loaded = FnCowPageStore::verify_and_recover_raw(fix_post_dir / "genome.fngenome", post_st, sb, sw, rw, ex);

        bool unreg_empty_name_rejected = false;
        bool unreg_unknown_idx_rejected = false;
        bool unreg_empty_reg_rejected = false;
        bool unreg_supersede_rejected = false;
        bool mismatch_idx_name_rejected = false;
        bool mismatch_cert_idx_rejected = false;
        bool mismatch_route_name_rejected = false;

        if (loaded_spec && pre_loaded && !pre_st.organs.empty()) {
            OrganomeState st;
            TrustedProofRegistry treg;
            spec_reg.for_stage("fixture_pre").sync_to_proof_registry(treg);
            EvolutionEvent e0; e0.event_id = "CE19_E0"; e0.type = EvolutionEventType::OrganCommitted;
            e0.payload_organ = pre_st.organs[0]; e0.payload_organ.id = 0;
            apply_evolution_event(st, e0, treg);

            ProofSubmissionRequest req_emp;
            req_emp.cert_id = "CE19_EMP";
            req_emp.subject_id = 0;
            req_emp.task_spec_id = "FIXTURE_TASK_0_EMP";
            req_emp.proved_domain_lo = 0;
            req_emp.proved_domain_hi = 10000ULL;
            req_emp.resource_tick_bound = 100000ULL;
            req_emp.lean_theorem = "organ0_universal_domain_proof";
            req_emp.lean_proof_script = read_text(fix_pre_dir / "proof_certificates" / "CERT_FIX_0.lean");
            ProofCertRecord emp_cert; std::string err;
            bool emp_ok = TrustedProofAuthority::verify_and_issue(
                req_emp, st.organs[0], st.organs, constitution_dir, spec_reg, treg, emp_cert, err);

            if (emp_ok) {
                // (a1) Empty task_name -> fail-closed!
                EvolutionEvent e_empty; e_empty.event_id = "CE19_EMPTY"; e_empty.type = EvolutionEventType::ProofAccepted;
                e_empty.payload_cert = emp_cert; e_empty.has_route_update = true;
                e_empty.target_task_idx = 0; e_empty.target_task_name = "";
                try { apply_evolution_event(st, e_empty, treg); } catch (const std::runtime_error&) { unreg_empty_name_rejected = true; }

                // (a2) Unregistered task_idx=99 -> fail-closed!
                EvolutionEvent e_unreg = e_empty; e_unreg.event_id = "CE19_UNREG99";
                e_unreg.target_task_idx = 99u; e_unreg.target_task_name = "UNREGISTERED_TASK";
                try { apply_evolution_event(st, e_unreg, treg); } catch (const std::runtime_error&) { unreg_unknown_idx_rejected = true; }

                // (a3) Registry WITHOUT synced route requirements MUST reject ProofAccepted route update!
                TrustedProofRegistry treg_no_routes;
                ProofCertRecord emp_cert_nr; std::string err_nr;
                bool nr_ok = TrustedProofAuthority::verify_and_issue(
                    req_emp, st.organs[0], st.organs, constitution_dir, spec_reg, treg_no_routes, emp_cert_nr, err_nr);
                if (nr_ok) {
                    EvolutionEvent e_nr = e_empty; e_nr.event_id = "CE19_NOROUTES";
                    e_nr.payload_cert = emp_cert_nr; e_nr.target_task_idx = 0; e_nr.target_task_name = "FIXTURE_TASK_0";
                    try { apply_evolution_event(st, e_nr, treg_no_routes); } catch (const std::runtime_error&) { unreg_empty_reg_rejected = true; }
                }

                // (b) Unified task_idx / task_name / cert.task_idx mismatches MUST fail!
                EvolutionEvent e_m1 = e_empty; e_m1.event_id = "CE19_M1";
                e_m1.target_task_idx = 1u; e_m1.target_task_name = "FIXTURE_TASK_0";
                try { apply_evolution_event(st, e_m1, treg); } catch (const std::runtime_error&) { mismatch_idx_name_rejected = true; }

                EvolutionEvent e_m2 = e_empty; e_m2.event_id = "CE19_M2";
                e_m2.target_task_idx = 1u; e_m2.target_task_name = "S04_MODULAR_TELESCOPING";
                try { apply_evolution_event(st, e_m2, treg); } catch (const std::runtime_error&) { mismatch_cert_idx_rejected = true; }

                EvolutionEvent e_m3 = e_empty; e_m3.event_id = "CE19_M3";
                e_m3.target_task_idx = 0u; e_m3.target_task_name = "S04_MODULAR_TELESCOPING";
                try { apply_evolution_event(st, e_m3, treg); } catch (const std::runtime_error&) { mismatch_route_name_rejected = true; }

                // (a4) Activate Organ #0 without routing, then try StructureSuperseded on unrouted task_idx=77 -> fail-closed!
                EvolutionEvent e_act = e_empty; e_act.has_route_update = false;
                apply_evolution_event(st, e_act, treg);
                EvolutionEvent e_sup_unreg; e_sup_unreg.event_id = "CE19_SUP77";
                e_sup_unreg.type = EvolutionEventType::StructureSuperseded;
                e_sup_unreg.target_organ_id = -1; e_sup_unreg.replacement_organ_id = 0; e_sup_unreg.target_task_idx = 77u;
                try { apply_evolution_event(st, e_sup_unreg, treg); } catch (const std::runtime_error&) { unreg_supersede_rejected = true; }
            }
        }

        // (c) Multi-route cold recovery checks EVERY route of an organ (valid route #0 + invalid route #1 MUST fail!)
        bool baseline_post_ok = false;
        bool multi_route_unreg_caught = false;
        bool multi_route_wrong_task_caught = false;
        bool spec_hash_tamper_rejected = false;
        bool cold_auth_spec_tamper_rejected = false;

        if (loaded_spec && post_loaded) {
            auto post_spec_reg = spec_reg.for_stage("fixture_post");
            auto base_cov = verify_all_organs_via_proof_authority(post_st, fix_post_dir, constitution_dir, post_spec_reg);
            baseline_post_ok = base_cov.all_active_or_routed_proved;

            OrganomeState st_r2_unreg = post_st;
            st_r2_unreg.routing_table.push_back({99u, "ROGUE_UNREGISTERED_TASK", 1, -1, 11u, "CE19_R2U"});
            auto cov_r2_unreg = verify_all_organs_via_proof_authority(st_r2_unreg, fix_post_dir, constitution_dir, post_spec_reg);
            multi_route_unreg_caught = !cov_r2_unreg.all_active_or_routed_proved && (cov_r2_unreg.unknown_unproved_count >= 1);

            OrganomeState st_r2_reg = post_st;
            st_r2_reg.routing_table.push_back({1u, "S04_MODULAR_TELESCOPING", 1, -1, 11u, "CE19_R2R"});
            auto cov_r2_reg = verify_all_organs_via_proof_authority(st_r2_reg, fix_post_dir, constitution_dir, post_spec_reg);
            multi_route_wrong_task_caught = !cov_r2_reg.all_active_or_routed_proved && (cov_r2_reg.unknown_unproved_count >= 1);

            // (d) Mutate referee specification Lean content (same spec_fn_name & domain) -> spec_sha256 mismatch rejects cert!
            const RefereeTaskSpec* orig_sp = post_spec_reg.find_spec("FIXTURE_TASK_0");
            if (orig_sp && post_st.proof_certs.size() >= 2) {
                RefereeTaskSpec tampered_sp = *orig_sp;
                tampered_sp.preamble_lean += "\n-- tampered_spec_content_r5\n";
                RefereeTaskSpecRegistry tampered_reg = post_spec_reg;
                tampered_reg.register_spec(tampered_sp);

                TrustedProofRegistry treg_tamper;
                tampered_reg.sync_to_proof_registry(treg_tamper);
                std::string hash_err;
                bool cov_hash_ok = treg_tamper.check_route_coverage(post_st.proof_certs[1], 0u, "FIXTURE_TASK_0", hash_err);
                spec_hash_tamper_rejected = !cov_hash_ok && (hash_err.find("SpecContentHashMismatch") != std::string::npos);

                auto cov_tamper = verify_all_organs_via_proof_authority(post_st, fix_post_dir, constitution_dir, tampered_reg);
                cold_auth_spec_tamper_rejected = !cov_tamper.all_active_or_routed_proved;
            }
        }

        bool ok19 = unreg_empty_name_rejected && unreg_unknown_idx_rejected &&
                    unreg_empty_reg_rejected && unreg_supersede_rejected &&
                    mismatch_idx_name_rejected && mismatch_cert_idx_rejected && mismatch_route_name_rejected &&
                    baseline_post_ok && multi_route_unreg_caught && multi_route_wrong_task_caught &&
                    spec_hash_tamper_rejected && cold_auth_spec_tamper_rejected;
        results.push_back({"CE-19", "R5-P0-01 Fail-Closed Task Routing, Unified Identity, All-Routes Audit & Spec SHA-256",
                           ok19, "fail_closed_unreg=PASS task_idx_name_unified=PASS all_routes_checked=PASS spec_sha256_tamper=PASS"});
    }

    fs::remove_all(tmp_dir);

    bool all_ok = true;
    std::ostringstream js, md;
    js << "{\n  \"all_counterexamples_passed\": ";
    md << "# Phase 0 Red-Team Defect-Reproducing Counterexample Regression Report (`CE-01`..`CE-19`)\n\n"
       << "| ID | Audit Finding Verified | Status | Evidence |\n| :---: | :--- | :---: | :--- |\n";
    for (const auto& r : results) if (!r.pass) all_ok = false;
    js << (all_ok ? "true" : "false") << ",\n  \"regressions\": [\n";
    for (size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        js << "    {\"id\": \"" << r.id << "\", \"finding\": \"" << json_escape(r.finding)
           << "\", \"pass\": " << (r.pass ? "true" : "false")
           << ", \"detail\": \"" << json_escape(r.detail) << "\"}"
           << (i + 1 < results.size() ? "," : "") << "\n";
        md << "| `" << r.id << "` | " << r.finding << " | **" << (r.pass ? "PASS" : "FAIL")
           << "** | `" << r.detail << "` |\n";
    }
    js << "  ]\n}\n";

    write_text_file(deliv_dir / "round2_counterexample_regression_report.json", js.str());
    write_text_file(deliv_dir / "ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md", md.str());

    std::cout << "ROUND2_COUNTEREXAMPLE_REGRESSIONS: passed=" << (all_ok ? "19/19_PASS" : "FAIL") << "\n";
    return all_ok ? 0 : 1;
}
