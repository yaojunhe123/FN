// QUARANTINED PHASE 0 FIXTURE SUITE
// Strictly isolated from S00_initial and production source code (`src/`).

#include "../include/whitebox_snapshot_engine.hpp"

#include <iostream>
#include <sstream>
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

LearnedLaw make_fixture_law(const AstProgram& fast_ast) {
    LearnedLaw l;
    l.id = 0;
    l.name = "fixture_synthetic_law_0";
    l.active = true;
    l.num_holes = 1;
    l.origin = "quarantined_fixture";
    l.lean_theorem = "FNFixture.synthetic_equivalence";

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
    fs::path exp_root = (argc > 1)
        ? fs::path(argv[1])
        : fs::path("FN_Experiment");
    fs::path constitution_dir = exp_root / "constitution";
    fs::path sandbox_dir = exp_root / "phase0_deliverables" / "quarantined_fixture_sandbox";
    fs::create_directories(sandbox_dir);

    OrganomeState s00;
    s00.constitution_sha256 = compute_constitution_aggregate_sha256(constitution_dir);
    s00.epoch = 0;
    s00.stage_name = "S00_initial";

    OrganomeState state = s00;
    std::vector<EvolutionEvent> events;

    auto push_and_apply = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(state);
        apply_evolution_event(state, ev);
        ev.post_state_sha256 = compute_state_canonical_sha256(state);
        events.push_back(std::move(ev));
    };

    const AstProgram slow_ast = make_fixture_slow_loop_ast();
    const AstProgram fast_ast = make_fixture_fast_closed_ast();
    const std::string slow_sha = compute_ast_sha256(slow_ast);
    const std::string fast_sha = compute_ast_sha256(fast_ast);

    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E00";
        ev.type = EvolutionEventType::OrganCommitted;
        ev.epoch = 1;
        ev.stage_name = "fixture_pre";
        ev.description = "Quarantined fixture commits Organ #0 (empirical loop sum)";
        ev.payload_organ.id = 0;
        ev.payload_organ.name = "fixture_emp_loop";
        ev.payload_organ.ast = slow_ast;
        ev.payload_organ.origin = "quarantined_fixture";
        ev.target_organ_id = -1;
        ev.has_route_update = true;
        ev.target_task_idx = 0;
        ev.target_task_name = "FIXTURE_TASK_0";
        ev.payload_provenance = {"organ", 0, "quarantined_fixture", "FIX_E00", "constitution"};
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E01";
        ev.type = EvolutionEventType::ProofAccepted;
        ev.epoch = 2;
        ev.stage_name = "fixture_pre";
        ev.description = "Safety+Termination proof cert for Organ #0";
        ev.payload_cert = {"CERT_FIX_0", "organ", 0, slow_sha, true, true, true, false, 0, "p0<=1e4", "FNFixture.loop_safe", true, true, 2, ""};
        push_and_apply(std::move(ev));
    }

    const OrganomeState pre_state = state;
    const std::vector<EvolutionEvent> pre_events = events;
    auto pre_mdl = write_full_snapshot(sandbox_dir / "fixture_pre", pre_state, pre_events, constitution_dir, true);

    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E02";
        ev.type = EvolutionEventType::HypothesisCreated;
        ev.epoch = 3;
        ev.stage_name = "fixture_mid";
        ev.description = "Propose naive linear scaling conjecture H_bad";
        ev.payload_algebra = {"ALG_FIX_H0", "LinearScaleConjecture", 1, 1, "accepted", "all", "FIX_E02", "Fixture hypothesis"};
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E03";
        ev.type = EvolutionEventType::CounterexampleFound;
        ev.epoch = 4;
        ev.stage_name = "fixture_mid";
        ev.description = "Counterexample found at p0=3 falsifies naive H_bad";
        ev.payload_counterexample = {"FIX_E03", "ALG_FIX_H0", "f(x)=x", "p0=3 -> 6 != 3", "Refuted H_bad"};
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E04";
        ev.type = EvolutionEventType::StructureRejected;
        ev.epoch = 5;
        ev.stage_name = "fixture_mid";
        ev.description = "Reject refuted candidate H_bad";
        ev.payload_algebra = {"ALG_FIX_H0_REJ", "LinearScaleConjecture", 1, 1, "refuted_counterexample", "p0=3", "FIX_E04", "Rejected"};
        push_and_apply(std::move(ev));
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
        push_and_apply(std::move(ev));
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
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E07";
        ev.type = EvolutionEventType::OperatorSynthesized;
        ev.epoch = 8;
        ev.stage_name = "fixture_mid";
        ev.description = "Synthesize closed-form Organ #1 (without mutating Organ #0)";
        ev.payload_organ.id = 1;
        ev.payload_organ.name = "fixture_fast_closed";
        ev.payload_organ.ast = fast_ast;
        ev.payload_organ.origin = "quarantined_fixture";
        ev.target_organ_id = 0;
        ev.has_route_update = false;
        ev.payload_provenance = {"organ", 1, "quarantined_fixture", "FIX_E07", "Organ#0+FIX_E06"};
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E08";
        ev.type = EvolutionEventType::ProofAccepted;
        ev.epoch = 9;
        ev.stage_name = "fixture_post";
        ev.description = "All 4 orthogonal certs issued for Organ #1";
        ev.payload_cert = {"CERT_FIX_1", "organ", 1, fast_sha, true, true, true, true, 16, "0<=p0<=1e9", "FNFixture.closed_refinement", true, true, 9, ""};
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E09";
        ev.type = EvolutionEventType::StructureSuperseded;
        ev.epoch = 10;
        ev.stage_name = "fixture_post";
        ev.description = "Atomically switch task route #0 -> Organ #1; mark #0 Superseded in L5 index (L2 untouched!)";
        ev.target_organ_id = 0;
        ev.replacement_organ_id = 1;
        ev.target_task_idx = 0;
        push_and_apply(std::move(ev));
    }
    {
        EvolutionEvent ev;
        ev.event_id = "FIX_E10";
        ev.type = EvolutionEventType::LearningPolicyChanged;
        ev.epoch = 11;
        ev.stage_name = "fixture_post";
        ev.description = "Promote acquired probe_finite_diff_monotone in L7 learner mechanism";
        ev.payload_learner = state.learner;
        ev.payload_learner.stage_id = 3;
        ev.payload_learner.probe_finite_diff_monotone = true;
        ev.payload_learner.bottleneck_guidance_enabled = true;
        ev.payload_provenance = {"probe", 1, "quarantined_fixture", "FIX_E10", "FIX_E09"};
        push_and_apply(std::move(ev));
    }

    auto post_mdl = write_full_snapshot(sandbox_dir / "fixture_post", state, events, constitution_dir, true);
    auto diff = compute_five_layer_diff(pre_state, state, sandbox_dir / "fixture_diff", compute_constitution_bits(constitution_dir));

    auto replay_checks = verify_event_chain_replay(s00, events);
    bool all_replay_ok = (replay_checks.size() == 11);
    for (const auto& rc : replay_checks) {
        if (!rc.prev_hash_match || !rc.post_hash_match || !rc.kraft_ok) all_replay_ok = false;
    }

    {
        std::ostringstream erj, ermd;
        erj << "{\n  \"all_events_replayed\": " << (all_replay_ok ? "true" : "false")
            << ",\n  \"event_count\": " << replay_checks.size()
            << ",\n  \"steps\": [\n";
        ermd << "# Phase 0 Event-Chain Incremental Replay Report\n\n"
             << "- Replayed from clean `S00_initial`: **" << replay_checks.size() << " / 11 events**\n"
             << "- All pre/post SHA-256 chain links & Kraft prefix-free roundtrips verified: **"
             << (all_replay_ok ? "PASS" : "FAIL") << "**\n\n"
             << "| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Kraft Prefix-Free | Post State SHA-256 |\n"
             << "| :---: | :--- | :--- | :---: | :---: | :---: | :--- |\n";
        for (size_t i = 0; i < replay_checks.size(); ++i) {
            const auto& rc = replay_checks[i];
            erj << "    {\"seq\": " << rc.seq_no << ", \"id\": \"" << rc.event_id
                << "\", \"type\": \"" << rc.type_name << "\", \"prev_ok\": " << (rc.prev_hash_match ? "true" : "false")
                << ", \"post_ok\": " << (rc.post_hash_match ? "true" : "false")
                << ", \"kraft_ok\": " << (rc.kraft_ok ? "true" : "false")
                << ", \"post_sha256\": \"" << rc.actual_post_sha256 << "\"}"
                << (i + 1 < replay_checks.size() ? "," : "") << "\n";
            ermd << "| " << rc.seq_no << " | `" << rc.event_id << "` | `" << rc.type_name << "` | "
                 << (rc.prev_hash_match ? "PASS" : "FAIL") << " | "
                 << (rc.post_hash_match ? "PASS" : "FAIL") << " | "
                 << (rc.kraft_ok ? "PASS" : "FAIL") << " | `" << rc.actual_post_sha256.substr(0, 16) << "...` |\n";
        }
        erj << "  ]\n}\n";
        write_text_file(exp_root / "phase0_deliverables" / "event_replay_report.json", erj.str());
        write_text_file(exp_root / "phase0_deliverables" / "EVENT_REPLAY_REPORT.md", ermd.str());
    }

    if (!pre_mdl.kraft_roundtrip_ok || !post_mdl.kraft_roundtrip_ok ||
        !diff.write_once_immutability_ok || !all_replay_ok) {
        std::cerr << "[FAIL] Quarantined fixture or event replay check failed!\n";
        return 1;
    }

    std::cout << "QUARANTINED_FIXTURE_TEST: events=11/11 replay=PASS write_once_L2=PASS"
              << " delta_active_bits=" << diff.delta_active_bits
              << " delta_archive_bits=" << diff.delta_archive_bits
              << " capability_passed=" << diff.capability_passed_before << "->" << diff.capability_passed_after << "\n";
    return 0;
}
