// QUARANTINED PHASE 0 FIXTURE SUITE (exp1: CF-Math-CF)
#include "../include/fn_shared_bridge.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <vector>

using namespace fn_shared;

namespace {

AstProgram make_fixture_slow_loop_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t c0 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
    int32_t vp0 = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t vi = p.add({AstOp::Var, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t vs = p.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t add_is = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {vs, vi, -1, -1}});
    p.root = p.add({AstOp::ForRange, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c1, vp0, c0, add_is}});
    return p;
}

AstProgram make_fixture_fast_closed_ast() {
    AstProgram p;
    p.param_argc = 1;
    p.return_arity = 1;
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 2, {-1,-1,-1,-1}});
    int32_t vp0 = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t p0p1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {vp0, c1, -1, -1}});
    int32_t prod = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {vp0, p0p1, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {prod, c2, -1, -1}});
    return p;
}

LearnedLaw make_fixture_law(const AstProgram& fast_ast) {
    LearnedLaw l;
    l.id = 0;
    l.name = "fixture_synthetic_law_0";
    l.active = true;
    l.num_holes = 1;
    l.origin = "quarantined_fixture";
    l.lean_theorem = "FNConstitutional.ediv_emod_identity";
    l.guard_ast.param_argc = 1;
    int32_t c0 = l.guard_ast.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t v0 = l.guard_ast.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    l.guard_ast.root = l.guard_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c0, v0, -1, -1}});
    l.pattern_ast.param_argc = 1;
    l.pattern_ast.root = l.pattern_ast.add({AstOp::Var, kPatternHoleBase, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    l.replacement_ast = fast_ast;
    return l;
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";
    std::filesystem::path sandbox_dir = exp_root / "phase0_deliverables" / "quarantined_fixture_sandbox";
    std::filesystem::create_directories(sandbox_dir);

    ColdImageInspectResult s00_cold = FnCowPageStore::verify_and_extract_cold_image(s00_dir / "genome.fngenome");
    if (!s00_cold.valid) {
        std::cerr << "S00 cold extraction failed: " << s00_cold.error_reason << "\n";
        return 2;
    }
    SystemState state;
    {
        auto bits = unpack_kraft_bits(s00_cold.extracted_kraft_bytes);
        BitReader br(bits);
        state = decode_system_state(br);
    }

    std::vector<EvolutionEvent> events;
    auto push_apply = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(state);
        apply_evolution_event(state, ev);
        ev.post_state_sha256 = compute_state_canonical_sha256(state);
        events.push_back(std::move(ev));
    };

    AstProgram slow_ast = make_fixture_slow_loop_ast();
    std::string slow_sha = canonical_ast_sha256(slow_ast);
    {
        EvolutionEvent ev;
        ev.event_id = "ev00_organ_birth_slow";
        ev.type = EventType::OrganBirth;
        ev.target_id = 0u;
        ev.stage_name = "fixture_pre";
        ev.organ = {0u, "fixture_slow_loop_0", MutStage::Plastic, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, slow_ast, slow_sha, 0u, 0u, 0u};
        ev.has_provenance = true;
        ev.provenance = {0u, "organ", 0u, "quarantined_fixture", slow_sha};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev01_ossify_0"; ev.type = EventType::OrganOssified; ev.target_id = 0u; ev.stage_name = "fixture_pre";
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev02_cert_0"; ev.type = EventType::CertAttached; ev.target_id = 0u; ev.stage_name = "fixture_pre";
        ev.cert = {0u, slow_sha, CertGrade::LeanProved, CertGrade::LeanProved, CertGrade::LeanProved, CertGrade::ScopedCheck, "FNConstitutional.ediv_emod_identity", 26u, 5000u, {"checked_int128"}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev03_route_0"; ev.type = EventType::RouteUpdated; ev.target_id = 0u; ev.stage_name = "fixture_pre";
        ev.route = {0u, 0, 4u};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev04_rng_search_pre"; ev.type = EventType::RngSearchAdvanced; ev.target_id = 0u; ev.stage_name = "fixture_pre";
        ev.rng_state = {0x9E3779B97F4A7C15ULL, 0x1111222233334444ULL, 0x5555666677778888ULL, 12u};
        ev.search_state = {2u, 45u, 26u, 32u, {"cand_closed_form", "cand_loop_sum"}};
        push_apply(ev);
    }

    SystemState pre_state = state;
    std::filesystem::path pre_dir = sandbox_dir / "fixture_pre";
    SnapshotExportConfig pre_cfg;
    pre_cfg.schema_version = "FN-v2.3-Final";
    pre_cfg.include_physx_files = false;
    pre_cfg.prev_cow_genome_path = s00_dir / "genome.fngenome";
    pre_cfg.events = events;
    export_full_snapshot(pre_dir, const_dir, pre_state, pre_cfg);

    // Post-cutover events (all 11 event kinds cleanly represented)
    AstProgram fast_ast = make_fixture_fast_closed_ast();
    std::string fast_sha = canonical_ast_sha256(fast_ast);
    {
        EvolutionEvent ev;
        ev.event_id = "ev05_organ_birth_fast";
        ev.type = EventType::OrganBirth;
        ev.target_id = 1u;
        ev.stage_name = "fixture_post";
        ev.organ = {1u, "fixture_closed_sum_1", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::QuotientNode, 6u, {0u}, fast_ast, fast_sha, 0u, 0u, 0u};
        ev.has_provenance = true;
        ev.provenance = {1u, "organ", 1u, "quarantined_fixture", fast_sha};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev06_cert_1"; ev.type = EventType::CertAttached; ev.target_id = 1u; ev.stage_name = "fixture_post";
        ev.cert = {1u, fast_sha, CertGrade::LeanProved, CertGrade::LeanProved, CertGrade::LeanProved, CertGrade::LeanProved, "FNConstitutional.quartic_convex_safe_domain_bound", 26u, 16u, {"closed_form"}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev07_algebra_0"; ev.type = EventType::AlgebraRegistered; ev.target_id = 0u; ev.stage_name = "fixture_post";
        ev.algebra = {0u, "TriangularPrefixSumMonoid", "Int128", 0u, {"associativity", "bounded_n2_fit"}, true, "FNConstitutional.emod_in_half_open_range", {0u, 1u}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev08_law_learned"; ev.type = EventType::LawLearned; ev.target_id = 0u; ev.stage_name = "fixture_post";
        ev.law = make_fixture_law(fast_ast);
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev09_counterexample_resolved"; ev.type = EventType::CounterexampleAdded; ev.target_id = 0u; ev.stage_name = "fixture_post";
        ev.counterexample = {0u, 0u, "Negative input guard test (n = -3)", {-3}, "0", "trapped_or_guarded", true};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev10_supersede_0_and_reroute"; ev.type = EventType::OrganSuperseded; ev.target_id = 0u; ev.stage_name = "fixture_post";
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev11_route_to_1"; ev.type = EventType::RouteUpdated; ev.target_id = 1u; ev.stage_name = "fixture_post";
        ev.route = {0u, 1, 12u};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev12_learner_evolved"; ev.type = EventType::LearnerEvolved; ev.target_id = 0u; ev.stage_name = "fixture_post";
        ev.learner_state = {2u, 0x07u, 13u, 8192u, "phase0_fixture_policy"};
        push_apply(ev);
    }

    SystemState post_state = state;
    std::filesystem::path post_dir = sandbox_dir / "fixture_post";
    SnapshotExportConfig post_cfg;
    post_cfg.schema_version = "FN-v2.3-Final";
    post_cfg.include_physx_files = false;
    post_cfg.prev_cow_genome_path = pre_dir / "genome.fngenome";
    post_cfg.events = events;
    export_full_snapshot(post_dir, const_dir, post_state, post_cfg);

    uint64_t cbits = compute_constitution_bits(const_dir);
    auto diff = export_snapshot_diff(pre_dir, pre_state, post_dir, post_state, sandbox_dir / "fixture_diff", cbits);

    // Pure disk-only replay check starting ONLY from S00_initial/genome.fngenome + post_dir/events/event_stream.jsonl
    DiskReplayResult dr = replay_from_disk_only(s00_dir, post_dir / "events" / "event_stream.jsonl", cbits);
    bool exact_state_match = (compute_state_canonical_sha256(dr.final_state) == compute_state_canonical_sha256(post_state));
    // Also verify mid-history reconstruction (stop_after_n = 5 == pre_state!)
    DiskReplayResult dr_mid = replay_from_disk_only(s00_dir, post_dir / "events" / "event_stream.jsonl", cbits, 5);
    bool mid_match = (compute_state_canonical_sha256(dr_mid.final_state) == compute_state_canonical_sha256(pre_state));

    std::ostringstream erj, ermd;
    erj << "{\n  \"schema_version\": \"FN-v2.3-Final-Phase0\",\n"
        << "  \"events_total\": " << dr.steps.size() << ",\n"
        << "  \"disk_only_replay_ok\": " << ((dr.all_ok && exact_state_match && mid_match) ? "true" : "false") << ",\n"
        << "  \"mid_history_stop5_matches_pre\": " << (mid_match ? "true" : "false") << ",\n"
        << "  \"steps\": [\n";
    ermd << "# Event-Level Disk-Only Hash-Chain Replay Report (exp1)\n\n"
         << "- Events Replayed from `S00_initial/genome.fngenome` + `event_stream.jsonl`: `" << dr.steps.size() << "`\n"
         << "- Final State Match: `" << (exact_state_match ? "PASS" : "FAIL") << "` | Mid-History (seq 5 == fixture_pre): `" << (mid_match ? "PASS" : "FAIL") << "`\n\n"
         << "| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |\n| :---: | :--- | :--- | :---: | :---: | :---: | :--- |\n";
    for (size_t i = 0; i < dr.steps.size(); ++i) {
        const auto& s = dr.steps[i];
        erj << "    {\"seq\": " << s.seq_no << ", \"id\": \"" << s.event_id << "\", \"type\": \"" << s.type_name
            << "\", \"prev_ok\": " << (s.prev_hash_match ? "true" : "false")
            << ", \"post_ok\": " << (s.post_hash_match ? "true" : "false")
            << ", \"kraft_ok\": " << (s.kraft_ok ? "true" : "false")
            << ", \"post_sha256\": \"" << s.actual_post_sha256 << "\"}" << (i + 1 < dr.steps.size() ? "," : "") << "\n";
        ermd << "| " << s.seq_no << " | `" << s.event_id << "` | `" << s.type_name << "` | "
             << (s.prev_hash_match ? "PASS" : "FAIL") << " | " << (s.post_hash_match ? "PASS" : "FAIL")
             << " | " << (s.kraft_ok ? "PASS" : "FAIL") << " | `" << s.actual_post_sha256.substr(0, 16) << "...` |\n";
    }
    erj << "  ]\n}\n";
    write_text_file(exp_root / "phase0_deliverables" / "event_replay_report.json", erj.str());
    write_text_file(exp_root / "phase0_deliverables" / "EVENT_REPLAY_REPORT.md", ermd.str());

    if (!dr.all_ok || !exact_state_match || !mid_match || !diff.write_once_l2_ok) {
        std::cerr << "[FAIL] exp1 fixture disk replay or L2 immutability failed\n";
        return 1;
    }
    std::cout << "EXP1_FIXTURE_OK events=" << dr.steps.size() << " mid_match=" << mid_match
              << " write_once_l2=" << diff.write_once_l2_ok << "\n";
    return 0;
}
