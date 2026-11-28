// QUARANTINED PHASE 0 FIXTURE SUITE
// Strictly isolated from S00_initial and production source code (`src/`).

#include "../include/whitebox_snapshot_engine.hpp"

#include <iostream>
#include <vector>

using namespace fn_exp;

namespace {

AstProgram make_fixture_slow_loop_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t c0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t c1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t vp0 = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
    int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
    int32_t add_is = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, vi, -1, -1}});
    p.root = p.add({AstOp::ForRange, 2, -1, 0, {c1, vp0, c0, add_is}});
    return p;
}

AstProgram make_fixture_fast_closed_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t c1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t c2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
    int32_t vp0 = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t p0p1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vp0, c1, -1, -1}});
    int32_t prod = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vp0, p0p1, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {prod, c2, -1, -1}});
    return p;
}

// Learner Organ #0 (DiagnosticFeatureExtractor): (A[2] - 2*A[1]) + A[0] -> 1 on triangle trace
AstProgram make_learner_second_diff_extractor_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t c0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t c1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t c2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
    int32_t a0 = p.add({AstOp::ArrLoad, 0, -1, 0, {c0, -1, -1, -1}});
    int32_t a1 = p.add({AstOp::ArrLoad, 0, -1, 0, {c1, -1, -1, -1}});
    int32_t a2 = p.add({AstOp::ArrLoad, 0, -1, 0, {c2, -1, -1, -1}});
    int32_t two_a1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {c2, a1, -1, -1}});
    int32_t d1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {a2, two_a1, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {d1, a0, -1, -1}});
    return p;
}

// Learner Organ #1 (SubtermGeneratorMacro): Wraps ?H0 into (?H0 >> 1) when wired by topology_edge!
AstProgram make_learner_macro_wrapper_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t hole0 = p.add({AstOp::Var, kPatternHoleBase, -1, 0, {-1, -1, -1, -1}});
    int32_t c1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Shr), -1, 0, {hole0, c1, -1, -1}});
    return p;
}

// Learner Organ #2 (PruningFilter): Keep candidate iff (wired_feat == 0 || cval != 1), pruning cval==1 when curvature feature=1!
AstProgram make_learner_pruning_filter_ast() {
    AstProgram p;
    p.param_argc = 4;
    p.return_arity = 1;
    int32_t vf = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t vc = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
    int32_t c0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t c1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t keep = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
    int32_t is_c1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Ne), -1, 0, {vc, c1, -1, -1}});
    int32_t feat_on = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Ne), -1, 0, {vf, c0, -1, -1}});
    p.root = p.add({AstOp::Select, 0, -1, 0, {feat_on, is_c1, keep, -1}});
    return p;
}

// Learner Organ #3 (CandidateScoringPolicy): p0 * 16 - p3 * 2 (p0 comes ONLY via wired topology_edge!)
AstProgram make_learner_candidate_scorer_ast() {
    AstProgram p;
    p.param_argc = 4;
    p.return_arity = 1;
    int32_t vf = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t vn = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
    int32_t w16 = p.add({AstOp::Lit, 0, -1, 16, {-1, -1, -1, -1}});
    int32_t w2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
    int32_t t1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vf, w16, -1, -1}});
    int32_t t2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {vn, w2, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {t1, t2, -1, -1}});
    return p;
}

LearnedLaw make_fixture_law(const AstProgram& fast_ast) {
    LearnedLaw l;
    l.id = 0;
    l.name = "fixture_synthetic_law_0";
    l.active = true;
    l.num_holes = 1;
    l.origin = "quarantined_fixture";
    l.lean_theorem = "FNConstitutional.for_loop_sum_10_exact";

    l.guard_ast.param_argc = 1;
    int32_t c0 = l.guard_ast.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
    int32_t v0 = l.guard_ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
    l.guard_ast.root = l.guard_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {c0, v0, -1, -1}});

    l.pattern_ast.param_argc = 1;
    l.pattern_ast.root = l.pattern_ast.add({AstOp::Var, kPatternHoleBase, -1, 0, {-1, -1, -1, -1}});
    l.replacement_ast = fast_ast;
    return l;
}

} // namespace

int main(int argc, char** argv) {
    fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Experiment");
    fs::path constitution_dir = exp_root / "constitution";
    fs::path s00_img = exp_root / "phase0_deliverables" / "S00_initial" / "genome.fngenome";
    fs::path sandbox_dir = exp_root / "phase0_deliverables" / "quarantined_fixture_sandbox";
    fs::create_directories(sandbox_dir);

    OrganomeState state;
    FnSuperblockPage sb0{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    if (!FnCowPageStore::verify_and_recover_raw(s00_img, state, sb0, sw, rw, ex)) {
        std::cerr << "[FAIL] Could not load pristine S00_initial/genome.fngenome!\n";
        return 1;
    }

    const fs::path evolving_img = sandbox_dir / "evolving_cow.tmp.fngenome";
    fs::copy_file(s00_img, evolving_img, fs::copy_options::overwrite_existing);

    std::vector<EvolutionEvent> events;
    auto push_and_commit = [&](EvolutionEvent ev, uint64_t cands, uint64_t ticks, uint32_t leans) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(state);
        ev.has_rng_update = true;
        uint64_t next_rng = state.rng_state;
        splitmix64_next(next_rng);
        ev.rng_state_after = next_rng;

        uint64_t mdl_pre = compute_mdl_and_verify_kraft(state, 0).l_active_bits;
        ev.has_budget_entry = true;
        ev.payload_budget_entry = {
            ev.seq_no, ev.event_id, ev.epoch, ev.stage_name,
            cands, ticks, leans, mdl_pre, mdl_pre
        };

        apply_evolution_event(state, ev);
        uint64_t mdl_post = compute_mdl_and_verify_kraft(state, 0).l_active_bits;
        ev.payload_budget_entry.mdl_active_after = mdl_post;
        state.budget_ledger.back().mdl_active_after = mdl_post;
        ev.post_state_sha256 = compute_state_canonical_sha256(state);

        BitWriter bw;
        encode_full_organome(bw, state);
        FnCowPageStore::commit_append_transaction(evolving_img, state, bw.to_packed_bytes());

        events.push_back(std::move(ev));
    };

    const AstProgram slow_ast = make_fixture_slow_loop_ast();
    const AstProgram fast_ast = make_fixture_fast_closed_ast();
    const std::string slow_sha = compute_ast_sha256(slow_ast);
    const std::string fast_sha = compute_ast_sha256(fast_ast);

    // P0-02 Trusted Gate: FIX_E00 enters strictly as CandidateQuarantined with has_route_update=false;
    // FIX_E01 (ProofAccepted) verifies all obligations and promotes Organ #0 to Active + routes Task #0 -> #0!
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E00";
        ev.type = EvolutionEventType::OrganCommitted;
        ev.epoch = 1;
        ev.stage_name = "fixture_pre";
        ev.description = "Quarantined fixture proposes Organ #0 as CandidateQuarantined prior to ProofAccepted";
        ev.payload_organ.id = 0;
        ev.payload_organ.name = "fixture_emp_loop";
        ev.payload_organ.ast = slow_ast;
        ev.payload_organ.origin = "quarantined_fixture";
        ev.target_organ_id = -1;
        ev.has_route_update = false;
        ev.payload_provenance = {"organ", 0, "quarantined_fixture", "FIX_E00", "constitution"};
        push_and_commit(std::move(ev), 42, 310, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E01";
        ev.type = EvolutionEventType::ProofAccepted;
        ev.epoch = 2;
        ev.stage_name = "fixture_pre";
        ev.description = "Verified proof cert promotes Organ #0 -> Active and binds Route Task #0";
        ev.payload_cert = {"CERT_FIX_0", "organ", 0, slow_sha, true, true, true, false, 100000, "0<=p0<=10000",
                           "FNFixtureSpec.organ0_universal_domain_proof", true, true, 2, ""};
        ev.has_route_update = true;
        ev.target_task_idx = 0;
        ev.target_task_name = "FIXTURE_TASK_0";
        push_and_commit(std::move(ev), 1, 20, 1);
    }

    const OrganomeState pre_state = state;
    const std::vector<EvolutionEvent> pre_events = events;
    auto pre_mdl = write_full_snapshot(sandbox_dir / "fixture_pre", pre_state, pre_events, constitution_dir, true, &evolving_img);
    fs::copy_file(sandbox_dir / "fixture_pre" / "genome.fngenome", evolving_img, fs::copy_options::overwrite_existing);

    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E02";
        ev.type = EvolutionEventType::HypothesisCreated;
        ev.epoch = 3;
        ev.stage_name = "fixture_mid";
        ev.description = "Propose naive linear scaling conjecture H_bad";
        ev.payload_algebra = {"ALG_FIX_H0", "LinearScaleConjecture", 1, 1, "proposed", "all", "FIX_E02", "Fixture hypothesis"};
        push_and_commit(std::move(ev), 16, 48, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E03";
        ev.type = EvolutionEventType::CounterexampleFound;
        ev.epoch = 4;
        ev.stage_name = "fixture_mid";
        ev.description = "Counterexample found at p0=3 falsifies naive H_bad (expected=6, observed=3)";
        ev.payload_counterexample = {"FIX_E03", "ALG_FIX_H0", "f(x)=x", "p0=3 -> 6 != 3", "Refuted H_bad"};
        ev.has_neg_transfer = true;
        ev.payload_neg_transfer = {"FIX_E03", 4, "ALG_FIX_H0", "PROBE_P3", 6, 3, 12, 12, "Refuted_Counterexample"};
        push_and_commit(std::move(ev), 3, 12, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E04";
        ev.type = EvolutionEventType::StructureRejected;
        ev.epoch = 5;
        ev.stage_name = "fixture_mid";
        ev.description = "Reject refuted candidate H_bad";
        ev.payload_algebra = {"ALG_FIX_H0_REJ", "LinearScaleConjecture", 1, 1, "refuted_counterexample", "p0=3", "FIX_E04", "Rejected"};
        push_and_commit(std::move(ev), 1, 4, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E05";
        ev.type = EvolutionEventType::QuotientCreated;
        ev.epoch = 6;
        ev.stage_name = "fixture_mid";
        ev.description = "Pairwise symmetry quotient on fixture index reflection";
        ev.payload_quotient = {"QUOT_FIX_0", "i <-> (N+1-i)", "SymQuotient_Z2", 2, "FIX_E05"};
        ev.payload_provenance = {"quotient", 0, "quarantined_fixture", "FIX_E05", "FIX_E00"};
        push_and_commit(std::move(ev), 12, 64, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E06";
        ev.type = EvolutionEventType::ClosureDiscovered;
        ev.epoch = 7;
        ev.stage_name = "fixture_mid";
        ev.description = "Synthetic bilinear closure law added";
        ev.payload_algebra = {"ALG_FIX_SYM", "SymmetricBilinear", 1, 1, "accepted", "0<=p0<=1e9", "FIX_E06", "Valid closure"};
        ev.payload_law = make_fixture_law(fast_ast);
        push_and_commit(std::move(ev), 24, 96, 1);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E07";
        ev.type = EvolutionEventType::OperatorSynthesized;
        ev.epoch = 8;
        ev.stage_name = "fixture_mid";
        ev.description = "Synthesize closed-form Organ #1 as CandidateQuarantined (without mutating Organ #0)";
        ev.payload_organ.id = 1;
        ev.payload_organ.name = "fixture_fast_closed";
        ev.payload_organ.ast = fast_ast;
        ev.payload_organ.origin = "quarantined_fixture";
        ev.target_organ_id = 0;
        ev.has_route_update = false;
        ev.payload_provenance = {"organ", 1, "quarantined_fixture", "FIX_E07", "Organ#0+FIX_E06"};
        push_and_commit(std::move(ev), 32, 110, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E08";
        ev.type = EvolutionEventType::ProofAccepted;
        ev.epoch = 9;
        ev.stage_name = "fixture_post";
        ev.description = "All 4 orthogonal certs verified -> promote Organ #1 from CandidateQuarantined to Active";
        ev.payload_cert = {"CERT_FIX_1", "organ", 1, fast_sha, true, true, true, true, 6, "0<=p0<=1e9",
                           "FNFixtureSpec.organ1_universal_domain_proof", true, true, 9, ""};
        push_and_commit(std::move(ev), 1, 16, 1);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E09";
        ev.type = EvolutionEventType::StructureSuperseded;
        ev.epoch = 10;
        ev.stage_name = "fixture_post";
        ev.description = "Atomically switch task route #0 -> verified Active Organ #1; mark #0 Superseded in L5 index";
        ev.target_organ_id = 0;
        ev.replacement_organ_id = 1;
        ev.target_task_idx = 0;
        push_and_commit(std::move(ev), 1, 8, 0);
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E10";
        ev.type = EvolutionEventType::LearningPolicyChanged;
        ev.epoch = 11;
        ev.stage_name = "fixture_post";
        ev.description = "Grow graph-wired 4-role executable LearnerOrgan network (Extractor -> Macro, Filter, Scorer)";
        ev.payload_learner = state.learner;
        ev.payload_learner.stage_id = 3;
        ev.payload_learner.bottleneck_guidance_enabled = true;

        auto make_lo = [&](uint32_t id, const std::string& label, LearnerOrganRole role, AstProgram ast) {
            LearnerOrgan lo;
            lo.id = id; lo.label = label; lo.role = role; lo.ast = std::move(ast);
            lo.state = LifecycleState::Active; lo.birth_epoch = 11; lo.birth_event_id = "FIX_E10";
            lo.ast_sha256 = compute_ast_sha256(lo.ast);
            return lo;
        };

        ev.payload_learner.learner_organs = {
            make_lo(0, "fixture_arr_second_diff_extractor", LearnerOrganRole::DiagnosticFeatureExtractor, make_learner_second_diff_extractor_ast()),
            make_lo(1, "fixture_macro_shift_wrapper", LearnerOrganRole::SubtermGeneratorMacro, make_learner_macro_wrapper_ast()),
            make_lo(2, "fixture_c1_pruning_filter", LearnerOrganRole::PruningFilter, make_learner_pruning_filter_ast()),
            make_lo(3, "fixture_curvature_complexity_scorer", LearnerOrganRole::CandidateScoringPolicy, make_learner_candidate_scorer_ast()),
        };
        ev.payload_learner.topology_edges = {
            {0, 1, "feature_to_macro"},
            {0, 2, "feature_to_filter"},
            {0, 3, "feature_to_score"},
        };

        std::vector<int64_t> probe_trace{1, 3, 6, 10, 15};
        auto sp = run_deterministic_learner_search_probe(ev.payload_learner, state.rng_state, probe_trace, 10);
        ev.payload_learner.search_state.splitmix64_seed = state.rng_state;
        ev.payload_learner.search_state.splitmix64_state = sp.end_rng_state;
        ev.payload_learner.search_state.enumerator_cursor = 10;
        ev.payload_learner.search_state.evaluated_candidates = sp.candidates_ranked;
        ev.payload_learner.search_state.explored_hashes = sp.candidate_hashes;
        ev.payload_provenance = {"learner_organ", 0, "quarantined_fixture", "FIX_E10", "FIX_E09"};
        push_and_commit(std::move(ev), 10, sp.total_vm_ticks, 0);
    }

    auto post_mdl = write_full_snapshot(sandbox_dir / "fixture_post", state, events, constitution_dir, true, &evolving_img);
    fs::remove(evolving_img);

    auto diff = compute_five_layer_diff(pre_state, state, sandbox_dir / "fixture_diff", compute_constitution_bits(constitution_dir));

    if (!pre_mdl.kraft_roundtrip_ok || !pre_mdl.full_state_lossless_eq_ok ||
        !post_mdl.kraft_roundtrip_ok || !post_mdl.full_state_lossless_eq_ok ||
        !diff.write_once_immutability_ok) {
        std::cerr << "[FAIL] Quarantined fixture or WriteOnce check failed!\n";
        return 1;
    }

    std::cout << "QUARANTINED_FIXTURE_GENERATED: events=11 write_once_L2=PASS"
              << " lossless_eq=PASS proof_gate=PASS delta_active_bits=" << diff.delta_active_bits
              << " delta_archive_bits=" << diff.delta_archive_bits
              << " eng_harness_8d=" << diff.capability_passed_before << "->" << diff.capability_passed_after << "\n";
    return 0;
}
