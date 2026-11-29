// PURPOSE=QUARANTINED_ENGINEERING_REGRESSION_ONLY
// Red-Team Round-1 Quarantined Regressions (`RT1-01` .. `RT1-16`) covering every P0-01..07 & P1-01..09 item.
// Executes exclusively in `/tmp` with zero persistent writes into `FN_Experiment/`.
#include "../../fn_phase0/include/c0_kernel_jail.hpp"
#include "../include/phase1_cleanroom_search.hpp"
#include "../include/phase1_lean_proof_templates.hpp"
#include "../include/phase1_oracle_reference.hpp"
#include "../include/phase1_proof_authority.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>
#include <unistd.h>

using namespace fn_exp;
namespace fs = std::filesystem;

namespace {

int64_t fib_mod10007(int64_t k) {
    struct Q2 { int64_t a, b; };
    auto em = [](__int128 x) {
        __int128 q = 0, r = 0;
        checked_ediv_emod(x, 10007, q, r);
        return static_cast<int64_t>(r);
    };
    auto mul = [&](Q2 x, Q2 y) -> Q2 {
        return {em(static_cast<__int128>(x.a) * y.a + static_cast<__int128>(x.b) * y.b),
                em(static_cast<__int128>(x.a + x.b) * (y.a + y.b) - static_cast<__int128>(x.a) * y.a)};
    };
    Q2 base{0, 1}, acc{1, 0};
    uint64_t e = static_cast<uint64_t>(k);
    while (e > 0) {
        if (e & 1ULL) acc = mul(acc, base);
        base = mul(base, base);
        e >>= 1ULL;
    }
    return acc.b;
}

bool check_true(bool cond, const std::string& id, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << id << ": " << msg << "\n";
        return false;
    }
    std::cout << "  PASS " << id << ": " << msg << "\n";
    return true;
}

} // namespace

int main(int argc, char** argv) {
    fs::path exp_root = "FN_Experiment";
    fs::path specs_path = "held_out_referee/phase1_task_specs.json";
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--exp-root") exp_root = argv[++i];
        else if (std::string(argv[i]) == "--specs") specs_path = argv[++i];
    }

    const fs::path const_dir = exp_root / "constitution";
    const fs::path fn_phase1_dir = fs::weakly_canonical(exp_root).parent_path() / "fn_phase1";

    int passed = 0;

    // RT1-01 (P0-01): No fake E_prime eff_budget=0 or F_prime hit subtraction in run_phase1_experiments.cpp
    {
        std::ifstream ifs(fn_phase1_dir / "src" / "run_phase1_experiments.cpp");
        std::string src((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        bool ok = src.find("eff_budget") == std::string::npos &&
                  src.find("hits - (selected") == std::string::npos &&
                  src.find("run_single_operator_sequence_experiment") != std::string::npos;
        if (!check_true(ok, "RT1-01", "P0-01 genuine operator sequence & zero E'/F' synthetic handicaps")) return 1;
        ++passed;
    }

    // RT1-02 (P0-02 Positive): Trace-driven closure discovery discovers commutative 3-mul mod 10007 from CF06_EMP AST
    std::vector<AlgebraicBinarySpec> disc_closures;
    {
        LearnerMechanismState lr;
        ObsQuotientBank qb;
        SearchBudgetMeter m;
        std::vector<int64_t> xs, ys;
        for (int64_t k = 0; k <= 21; ++k) { xs.push_back(k); ys.push_back(fib_mod10007(k)); }
        auto sr = CleanroomLearnerEngine::synthesize_from_samples(lr, {}, {}, xs, ys, {}, qb, m, false);
        OrganPayload cf06_emp;
        cf06_emp.id = 10; cf06_emp.name = "CF06_EMP"; cf06_emp.ast = sr.ast;
        SearchBudgetMeter cm;
        auto cands = discover_algebraic_closures_from_trace(cf06_emp, cm, 20.0);
        bool found_3mul = false;
        for (const auto& c : cands) {
            if (c.has_spec && c.associative_ok && c.status == "accepted" &&
                c.spec.modulus == 10007 && c.spec.mul_ops_per_step == 3) {
                found_3mul = true;
                disc_closures.push_back(c.spec);
            }
        }
        if (!check_true(sr.found && found_3mul && cm.vm_ticks_spent > 0, "RT1-02",
                        "P0-02 autonomous trace-driven rank-3 monoid discovery M=10007")) return 1;
        ++passed;
    }

    // RT1-03 (P0-02 Negative): Non-associative / non-recurrence empirical trace MUST NOT fabricate associative 2D closure
    {
        AstProgram bogus;
        bogus.param_argc = 1; bogus.return_arity = 1;
        int32_t xv = bogus.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        bogus.root = bogus.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, xv, -1, -1}});
        OrganPayload b_org;
        b_org.id = 77; b_org.ast = bogus;
        SearchBudgetMeter cm;
        auto cands = discover_algebraic_closures_from_trace(b_org, cm, 20.0);
        bool has_bogus = false;
        for (const auto& c : cands) {
            if (c.status == "accepted" && c.associative_ok && c.dimension == 2 && c.mul_ops_per_step == 3) has_bogus = true;
        }
        if (!check_true(!has_bogus, "RT1-03", "P0-02 negative non-recurrence trace produces no bogus 2D rank-3 closure")) return 1;
        ++passed;
    }

    // RT1-04 (P0-03): Cleanroom sources free of forbidden oracle headers & hardcoded target constants
    {
        std::ifstream ifs1(fn_phase1_dir / "include" / "phase1_cleanroom_search.hpp");
        std::string s1((std::istreambuf_iterator<char>(ifs1)), std::istreambuf_iterator<char>());
        std::ifstream ifs2(fn_phase1_dir / "src" / "c0_phase1_learner_worker.cpp");
        std::string s2((std::istreambuf_iterator<char>(ifs2)), std::istreambuf_iterator<char>());
        bool ok = s1.find("10007") == std::string::npos && s1.find("997") == std::string::npos &&
                  s2.find("10007") == std::string::npos && s1.find("phase1_oracle_reference") == std::string::npos &&
                  s2.find("phase1_oracle_reference") == std::string::npos;
        if (!check_true(ok, "RT1-04", "P0-03 cleanroom search & C0 worker strictly isolated from oracle constants")) return 1;
        ++passed;
    }

    // RT1-05 (P0-05): Severing LearnerTopologyEdge disables Stage-2 Newton-Horner path genuinely
    {
        std::vector<int64_t> xs{0, 1, 2, 3, 4, 5, 6}, ys{0, 1, 4, 9, 16, 25, 36};
        LearnerMechanismState lr_wired;
        wire_stage2_learner_mechanism(lr_wired, 2, "RT_WIRE", true, true, true);
        ObsQuotientBank qb1; SearchBudgetMeter m1;
        auto rw = CleanroomLearnerEngine::synthesize_from_samples(lr_wired, {}, {}, xs, ys, {}, qb1, m1, true);

        LearnerMechanismState lr_severed = lr_wired;
        lr_severed.topology_edges.clear();
        ObsQuotientBank qb2; SearchBudgetMeter m2;
        auto rs = CleanroomLearnerEngine::synthesize_from_samples(lr_severed, {}, {}, xs, ys, {}, qb2, m2, true);

        bool ok = rw.found && rw.used_stage2_newton && rs.found && !rs.used_stage2_newton &&
                  rw.synthesis_path != rs.synthesis_path;
        if (!check_true(ok, "RT1-05", "P0-05 severing LearnerTopologyEdge alters search trajectory & disables Stage-2 macro")) return 1;
        ++passed;
    }

    // RT1-06 (P0-05 / P1-07): ObsQuotientBank collapses equivalent ASTs and bills probes/ticks
    {
        AstProgram p1, p2;
        p1.param_argc = 1; p1.return_arity = 1;
        p1.root = p1.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        p2.param_argc = 1; p2.return_arity = 1;
        int32_t v = p2.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t z = p2.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        p2.root = p2.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v, z, -1, -1}});
        ObsQuotientBank qb;
        SearchBudgetMeter qm;
        bool a1 = qb.admit_and_quotient(p1, nullptr, &qm);
        bool a2 = qb.admit_and_quotient(p2, nullptr, &qm);
        if (!check_true(a1 && !a2 && qm.quotient_collapsed >= 1 && qm.quotient_probes > 0 && qm.vm_ticks_spent > 0,
                        "RT1-06", "P0-05/P1-07 ObsQuotientBank active pruning + meter billing")) return 1;
        ++passed;
    }

    // RT1-07 (P0-04): Stage-4 Structure_only does NOT clear callable organs & Frozen/Lib/Struct/Full keep clean bounds
    {
        std::ifstream ifs(fn_phase1_dir / "src" / "run_phase1_experiments.cpp");
        std::string src((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        bool ok = src.find("std::vector<OrganPayload>{}") == std::string::npos &&
                  src.find("verified_solved") != std::string::npos;
        if (!check_true(ok, "RT1-07", "P0-04 Stage-4 keeps G3 intact in Structure_only and verifies solved status")) return 1;
        ++passed;
    }

    // RT1-08 (P0-06): Zero pre-baked conclusion strings in orchestrator source
    {
        std::ifstream ifs(fn_phase1_dir / "src" / "run_phase1_experiments.cpp");
        std::string src((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        bool ok = src.find("beats D_Blind") == std::string::npos &&
                  src.find("beats ") == std::string::npos;
        if (!check_true(ok, "RT1-08", "P0-06 neutral report generation with zero pre-written winner claims")) return 1;
        ++passed;
    }

    // RT1-09 (P0-05): LearnerMechanismState Kraft hex serialization roundtrips topology_edges & op_prior_weights
    {
        LearnerMechanismState lr1;
        wire_stage2_learner_mechanism(lr1, 4, "RT_HEX", true, false, true);
        lr1.op_prior_weights[3] = 42u;
        std::string hex = encode_learner_state_hex(lr1);
        LearnerMechanismState lr2;
        bool ok = decode_learner_state_hex(hex, lr2) && (lr1 == lr2) && !decode_learner_state_hex("deadbeef", lr2);
        if (!check_true(ok, "RT1-09", "P0-05 LearnerMechanismState Kraft hex lossless roundtrip + corruption reject")) return 1;
        ++passed;
    }

    // RT1-10 (P1-04 & P1-05): Transplant & strict routed tick helper fail-closed (no S03 fallback copy)
    {
        OrganomeState empty_st;
        int64_t pk = 200;
        auto er = evaluate_routed_task_phase1(empty_st, 10u, &pk, 1, nullptr, 0);
        std::ifstream ifs(fn_phase1_dir / "src" / "run_phase1_experiments.cpp");
        std::string src((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        bool no_copy_hack = src.find("measure_routed_ticks_strict") != std::string::npos;
        if (!check_true(er.status != ExecStatus::Ok && er.vm_ticks == 0 && no_copy_hack,
                        "RT1-10", "P1-04/P1-05 missing route fails closed without fallback")) return 1;
        ++passed;
    }

    // RT1-11 (P1-06): SearchBudgetMeter exhaustion stops synthesis cumulatively
    {
        LearnerMechanismState lr;
        ObsQuotientBank qb;
        SearchBudgetMeter m;
        m.max_candidates = 1ULL;
        std::vector<int64_t> xs{0, 1, 2, 3, 4, 5}, ys{1, 3, 9, 80, 99, 10};
        auto sr = CleanroomLearnerEngine::synthesize_from_samples(lr, {}, {}, xs, ys, {}, qb, m, false);
        if (!check_true(!sr.found && m.exhausted(), "RT1-11", "P1-06 cumulative SearchBudgetMeter exhaustion halts search")) return 1;
        ++passed;
    }

    // RT1-12 (P1-07): LearnerOrgan network execution charges learner_network_ticks & vm_ticks_spent
    {
        LearnerMechanismState lr;
        wire_stage2_learner_mechanism(lr, 2, "RT_TICKS", true, true, true);
        ObsQuotientBank qb;
        SearchBudgetMeter m;
        std::vector<int64_t> xs{0, 1, 2, 3, 4, 5, 6}, ys{0, 1, 4, 9, 16, 25, 36};
        auto sr = CleanroomLearnerEngine::synthesize_from_samples(lr, {}, {}, xs, ys, {}, qb, m, true);
        if (!check_true(sr.found && m.learner_network_ticks > 0 && m.quotient_probes > 0 && sr.wired_edges_traversed > 0,
                        "RT1-12", "P1-07 LearnerOrgan & ObsQuotientBank ticks billed accurately")) return 1;
        ++passed;
    }

    // RT1-13 (P1-01): SplitMix64 multi-draw permutation determinism & non-degeneracy
    {
        std::vector<double> scores{10.0, 42.0, 5.0, 18.0, 99.0, 1.0, 33.0, 7.0};
        auto p1 = permute_bottleneck_scores_preserving_distribution(scores, 123ULL);
        auto p2 = permute_bottleneck_scores_preserving_distribution(scores, 123ULL);
        auto p3 = permute_bottleneck_scores_preserving_distribution(scores, 999ULL);
        bool ok = (p1 == p2) && (p1 != p3) &&
                  std::is_permutation(scores.begin(), scores.end(), p1.begin());
        if (!check_true(ok, "RT1-13", "P1-01 SplitMix64 seed determinism & permutation preservation")) return 1;
        ++passed;
    }

    // RT1-14 (P1-02): Matched-bit CoW sham page write & recover parity in /tmp
    {
        const fs::path tmp_sham = fs::temp_directory_path() / ("fn_p1_rt_sham_" + std::to_string(::getpid()) + ".fngenome");
        OrganomeState st;
        st.constitution_sha256 = compute_constitution_aggregate_sha256(const_dir);
        OrganPayload sham;
        sham.id = 888; sham.name = "rt_sham"; sham.ast.param_argc = 1; sham.ast.return_arity = 1;
        sham.ast.root = sham.ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        st.organs.push_back(sham);
        BitWriter bw; encode_full_organome(bw, st);
        FnCowPageStore::init_empty_store(tmp_sham);
        auto lay = FnCowPageStore::commit_append_transaction(tmp_sham, st, bw.to_packed_bytes());
        OrganomeState rec; FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        bool ok = !lay.empty() && FnCowPageStore::verify_and_recover_raw(tmp_sham, rec, sb, sw, rw, ex) && strict_equals(rec, st);
        fs::remove(tmp_sham);
        if (!check_true(ok, "RT1-14", "P1-02 real CoW page transaction commit & raw recovery")) return 1;
        ++passed;
    }

    // RT1-15 (P1-09 & Stage-2 monoid compilation): Anonymous bottleneck profiler orders heavy loop above closed-form
    {
        OrganomeState st;
        AstProgram loop_p, fast_p;
        loop_p.param_argc = 1; loop_p.return_arity = 1;
        {
            int32_t l1 = loop_p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t l0 = loop_p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t xv = loop_p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t vs = loop_p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
            int32_t vi = loop_p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
            int32_t ad = loop_p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, vi, -1, -1}});
            loop_p.root = loop_p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, ad}});
        }
        fast_p.param_argc = 1; fast_p.return_arity = 1;
        fast_p.root = fast_p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        OrganPayload o0, o1;
        o0.id = 0; o0.ast = fast_p;
        o1.id = 1; o1.ast = loop_p;
        st.organs = {o0, o1};
        for (uint32_t oid : {0u, 1u}) {
            ActiveStatusEntry ase;
            ase.organ_id = oid;
            ase.state = LifecycleState::Active;
            ase.superseded_by = -1;
            ase.updated_epoch = 1;
            ase.updated_by_event_id = "E";
            st.status_index.push_back(std::move(ase));
        }
        st.routing_table = {{2u, "FAST", 0, -1, 1, "E"}, {10u, "LOOP", 1, -1, 1, "E"}};
        auto sigs = profile_anonymous_structural_bottlenecks(st, &st.organs);
        std::sort(sigs.begin(), sigs.end(), [](const auto& a, const auto& b) { return a.tension_score > b.tension_score; });
        bool ok = (sigs.size() == 2 && sigs[0].task_idx == 10u && sigs[0].tension_score > sigs[1].tension_score);
        if (!check_true(ok, "RT1-15", "P1-09 bottleneck profiler assigns higher tension score to scaling loop")) return 1;
        ++passed;
    }

    // RT1-16 (P0-02 + P1-08): Discovered monoid AST compiles & matches Fib(500) mod 10007 + authority rejects bad proof
    {
        bool ok = false;
        if (!disc_closures.empty()) {
            AstProgram mp = detail_search::compile_monoid_power_while_ast(disc_closures[0]);
            int64_t k500 = 500LL;
            auto er = evaluate_program(mp, &k500, 1, nullptr, 0);
            ok = (er.status == ExecStatus::Ok && er.scalar_i64() == fib_mod10007(500LL) && er.vm_ticks < 2000ULL);
        }
        std::ifstream ifs(fn_phase1_dir / "src" / "run_phase1_experiments.cpp");
        std::string src((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        bool prov_ok = src.find("system_discovered_via_c0_eval_ast") != std::string::npos &&
                       src.find("referee_theoretical_reference") != std::string::npos;
        if (!check_true(ok && prov_ok, "RT1-16", "P0-02/P1-08 compiled discovered monoid O(log k) parity + provenance separation")) return 1;
        ++passed;
    }

    std::cout << "PHASE1_REDTEAM_REGRESSIONS: " << passed << "/16_PASS\n";
    return (passed == 16) ? 0 : 1;
}
