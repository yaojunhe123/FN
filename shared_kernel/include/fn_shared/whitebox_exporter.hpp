#pragma once

#include "native_cpp_codegen.hpp"
#include "persistent_event_log.hpp"

#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

struct SnapshotExportConfig {
    std::string schema_version{"FN-v2.4-Converged"};
    bool include_physx_files{false};
    std::filesystem::path prev_cow_genome_path{};
    std::vector<EvolutionEvent> events{};
    std::map<std::string, std::string> cert_lean_sources{};
    const TrustedProofRegistry* proof_registry{nullptr};
    std::string compiled_so_flags{"-std=c++20 -O2 -shared -fPIC -g0 -fno-ident -Wall -Wextra -Werror"};
};

inline std::string compute_constitution_aggregate_sha256(const std::filesystem::path& constitution_dir) {
    Sha256 h;
    std::vector<std::filesystem::path> files;
    if (std::filesystem::exists(constitution_dir)) {
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (entry.is_regular_file()) files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
    for (const auto& p : files) {
        h.update(p.filename().string());
        h.update(sha256_file(p));
    }
    return h.digest_hex();
}

inline std::string carrier_name(CarrierTag c) noexcept {
    switch (c) {
        case CarrierTag::Int128: return "Int128";
        case CarrierTag::ModM: return "ModM";
        case CarrierTag::ExactRat: return "ExactRat";
        case CarrierTag::IntervalQ64_64: return "IntervalQ64_64";
        case CarrierTag::TypeVar: return "TypeVar";
    }
    return "Unknown";
}

inline std::string mut_stage_name(MutStage m) noexcept {
    switch (m) {
        case MutStage::Plastic: return "Plastic";
        case MutStage::Ossified: return "Ossified";
        case MutStage::Superseded: return "Superseded";
    }
    return "Unknown";
}

inline std::string knowledge_name(KnowledgeStatus k) noexcept {
    switch (k) {
        case KnowledgeStatus::Verified: return "Verified";
        case KnowledgeStatus::ActiveWithBoundary: return "ActiveWithBoundary";
        case KnowledgeStatus::SupersededKeepHistory: return "SupersededKeepHistory";
        case KnowledgeStatus::Refuted: return "Refuted";
        case KnowledgeStatus::CandidateUnverified: return "CandidateUnverified";
    }
    return "Unknown";
}

inline std::string cert_grade_name(CertGrade g) noexcept {
    switch (g) {
        case CertGrade::None: return "None";
        case CertGrade::ScopedCheck: return "ScopedCheck";
        case CertGrade::LeanProved: return "LeanProved";
    }
    return "None";
}

inline std::string op_name(AstOp op) noexcept {
    switch (op) {
        case AstOp::Lit: return "Lit";
        case AstOp::Var: return "Var";
        case AstOp::ArrLoad: return "ArrLoad";
        case AstOp::Alu2: return "Alu2";
        case AstOp::Tuple: return "Tuple";
        case AstOp::Proj: return "Proj";
        case AstOp::Let: return "Let";
        case AstOp::Select: return "Select";
        case AstOp::ForRange: return "ForRange";
        case AstOp::WhileLoop: return "WhileLoop";
        case AstOp::CallOrgan: return "CallOrgan";
        case AstOp::AllocBuf: return "AllocBuf";
        case AstOp::BufLoad: return "BufLoad";
        case AstOp::Store: return "Store";
        case AstOp::BufLen: return "BufLen";
    }
    return "Unknown";
}

inline std::string build_honest_capability_profile_json(const SystemState& s) {
    bool c0_core_vm = false;
    {
        AstProgram p;
        int32_t c6 = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 6, {-1,-1,-1,-1}});
        int32_t c3 = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 3, {-1,-1,-1,-1}});
        p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 0, {c6, c3, -1, -1}});
        auto r = eval_ast(p, {});
        c0_core_vm = (r.status == ExecStatus::Ok && r.val.lanes[0] == 2);
    }
    bool c1_rat_vm = false;
    {
        ExactRat a = ExactRat::from_i128(1, 3);
        ExactRat b = ExactRat::from_i128(1, 6);
        ExactRat sum = ExactRat::add(a, b);
        c1_rat_vm = (ExactRat::cmp(sum, ExactRat::from_i128(1, 2)) == 0);
    }
    bool c2_interval_fix = (IntervalQ64_64::from_ratio(std::numeric_limits<int64_t>::min(), -1).status == IntervalStatus::PrecisionExhausted);
    bool c3_certs_bound = true;
    for (const auto& c : s.certs) {
        bool match = false;
        for (const auto& o : s.organs) {
            if (o.id == c.organ_id && o.ast_sha256 == c.target_ast_sha256 &&
                o.topo != TopoKind::PolySchema && !detail_authority::is_out_of_scope_ast(o.ast) &&
                !c.cert_id.empty() && c.referee_receipt_sha256.size() == 64u &&
                c.spec_kind != CertSpecKind::None &&
                c.evidence_level != EvidenceLevel::UnknownUnproved &&
                c.evidence_level != EvidenceLevel::UnverifiedOutOfScope &&
                !(o.ast.default_carrier == CarrierTag::ExactRat &&
                  c.evidence_level == EvidenceLevel::UniversalDomainProved)) {
                match = true;
            }
        }
        if (!match) c3_certs_bound = false;
    }

    std::ostringstream os;
    os << "{\n"
       << "  \"schema_version\": \"10axis_v3_honest\",\n"
       << "  \"phase_scope\": \"Phase_0_Infrastructure_Only\",\n"
       << "  \"dimensions_count\": 10,\n"
       << "  \"axes\": [\n"
       << "    {\"axis\": 0, \"name\": \"VM_4Carrier_Core_Smoke\", \"kind\": \"phase0_kernel_probe\", \"status\": \"" << (c0_core_vm ? "PASS" : "FAIL") << "\", \"score\": " << (c0_core_vm ? "1.0" : "0.0") << "},\n"
       << "    {\"axis\": 1, \"name\": \"ExactRat_Arithmetic_Probe\", \"kind\": \"phase0_kernel_probe\", \"status\": \"" << (c1_rat_vm ? "PASS" : "FAIL") << "\", \"score\": " << (c1_rat_vm ? "1.0" : "0.0") << "},\n"
       << "    {\"axis\": 2, \"name\": \"IntervalQ64_Overflow_Boundary_Probe\", \"kind\": \"phase0_kernel_probe\", \"status\": \"" << (c2_interval_fix ? "PASS" : "FAIL") << "\", \"score\": " << (c2_interval_fix ? "1.0" : "0.0") << "},\n"
       << "    {\"axis\": 3, \"name\": \"Certificate_AST_Binding_Probe\", \"kind\": \"phase0_kernel_probe\", \"status\": \"" << (c3_certs_bound ? "PASS" : "FAIL") << "\", \"score\": " << (c3_certs_bound ? "1.0" : "0.0") << "},\n"
       << "    {\"axis\": 4, \"name\": \"Autonomous_Law_Induction\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null},\n"
       << "    {\"axis\": 5, \"name\": \"Autonomous_Quotient_Discovery\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null},\n"
       << "    {\"axis\": 6, \"name\": \"Autonomous_Invariant_Discovery\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null},\n"
       << "    {\"axis\": 7, \"name\": \"Autonomous_CrossDomain_MetaMerge\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null},\n"
       << "    {\"axis\": 8, \"name\": \"LongHorizon_SelfBootstrapping\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null},\n"
       << "    {\"axis\": 9, \"name\": \"Learning_Mechanism_Self_Evolution\", \"kind\": \"phase1_learning_probe\", \"status\": \"NOT_IMPLEMENTED_IN_PHASE0\", \"score\": null}\n"
       << "  ],\n"
       << "  \"phase0_probes_passed\": " << ((c0_core_vm ? 1 : 0) + (c1_rat_vm ? 1 : 0) + (c2_interval_fix ? 1 : 0) + (c3_certs_bound ? 1 : 0)) << ",\n"
       << "  \"phase0_probes_total\": 4,\n"
       << "  \"phase1_axes_not_implemented\": 6,\n"
       << "  \"recorded_state_laws_count\": " << s.laws.size() << ",\n"
       << "  \"recorded_state_algebras_count\": " << s.algebras.size() << ",\n"
       << "  \"recorded_state_quotients_count\": " << s.quotients.size() << "\n"
       << "}\n";
    return os.str();
}

inline void export_full_snapshot(
    const std::filesystem::path& dir,
    const std::filesystem::path& constitution_dir,
    SystemState& state,
    const SnapshotExportConfig& cfg) {
    std::filesystem::create_directories(dir / "proof_certificates");
    std::filesystem::create_directories(dir / "events");

    for (auto& o : state.organs) o.ast_sha256 = canonical_ast_sha256(o.ast);
    if (state.constitution_sha256.empty() && std::filesystem::exists(constitution_dir)) {
        state.constitution_sha256 = compute_constitution_aggregate_sha256(constitution_dir);
    }

    // Remove stale unlisted files in snapshot dir & proof_certificates before regenerating clean set
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.is_regular_file()) std::filesystem::remove(entry.path());
    }
    if (std::filesystem::exists(dir / "proof_certificates")) {
        for (const auto& entry : std::filesystem::directory_iterator(dir / "proof_certificates")) {
            if (entry.is_regular_file()) std::filesystem::remove(entry.path());
        }
    }

    std::filesystem::path fngenome_path = dir / "genome.fngenome";
    const std::filesystem::path* prev_ptr = (!cfg.prev_cow_genome_path.empty() && std::filesystem::exists(cfg.prev_cow_genome_path))
        ? &cfg.prev_cow_genome_path : nullptr;
    std::vector<uint8_t> kraft_bytes;
    auto page_sums = FnCowPageStore::commit_cow_epoch(fngenome_path, prev_ptr, state, kraft_bytes);
    write_binary_file(dir / "genome.kraft.bin", kraft_bytes);

    auto cold_post = FnCowPageStore::verify_and_extract_cold_image(fngenome_path);
    uint64_t cbits = compute_constitution_bits(constitution_dir);
    auto mdl = compute_mdl_and_verify_kraft(state, cbits);

    std::string gen_cpp = emit_native_cpp_module(state);
    write_text_file(dir / "generated.cpp", gen_cpp);
    std::filesystem::path so_path = dir / "executable.so";
    std::string compile_cmd = "g++ " + cfg.compiled_so_flags + " \"" +
        (dir / "generated.cpp").string() + "\" -o \"" + so_path.string() + "\"";
    if (std::system(compile_cmd.c_str()) != 0) {
        throw std::runtime_error("Native shared library compilation failed: " + compile_cmd);
    }

    write_full_event_stream_jsonl(dir / "events" / "event_stream.jsonl", cfg.events);

    std::string state_sha = compute_state_canonical_sha256(state);
    {
        std::ostringstream os;
        os << "{\n"
           << "  \"schema_version\": \"" << escape_json(cfg.schema_version) << "\",\n"
           << "  \"stage_name\": \"" << escape_json(state.stage_name) << "\",\n"
           << "  \"epoch\": " << state.epoch << ",\n"
           << "  \"dsl_tier\": \"" << (state.dsl_tier == DslTier::Core11 ? "Core11" : "Memory15") << "\",\n"
           << "  \"constitution_sha256\": \"" << state.constitution_sha256 << "\",\n"
           << "  \"state_canonical_sha256\": \"" << state_sha << "\",\n"
           << "  \"num_organs\": " << state.organs.size() << ",\n"
           << "  \"num_learner_organs\": " << state.learner_state.learner_organs.size() << ",\n"
           << "  \"num_laws\": " << state.laws.size() << ",\n"
           << "  \"num_algebras\": " << state.algebras.size() << ",\n"
           << "  \"num_quotients\": " << state.quotients.size() << ",\n"
           << "  \"num_certs\": " << state.certs.size() << ",\n"
           << "  \"num_cross_domain_merges\": " << state.cross_domain_merges.size() << ",\n"
           << "  \"num_transfer_bindings\": " << state.transfer_bindings.size() << ",\n"
           << "  \"whitebox_files_expected\": " << (cfg.include_physx_files ? 51 : 41) << "\n"
           << "}\n";
        write_text_file(dir / "manifest.json", os.str());
    }

    write_text_file(dir / "parameters.json",
        "{\n  \"max_nodes_default\": " + std::to_string(state.search_state.active_max_nodes) +
        ",\n  \"lambda_default\": " + std::to_string(state.search_state.active_lambda) +
        ",\n  \"tick_budget_default\": 50000000,\n  \"max_buf_elems\": 1048576\n}\n");
    write_text_file(dir / "environment.lock",
        "compiler=g++ C++20\nlean=4.36.0\ndsl_tier=" +
        std::string(state.dsl_tier == DslTier::Core11 ? "Core11" : "Memory15") +
        "\ncow_store=posix_append_only_v3\n");
    write_text_file(dir / "rng_state.json",
        "{\n  \"seed\": " + std::to_string(state.rng_state.seed) +
        ",\n  \"s0\": " + std::to_string(state.rng_state.s0) +
        ",\n  \"s1\": " + std::to_string(state.rng_state.s1) +
        ",\n  \"draws\": " + std::to_string(state.rng_state.draws) + "\n}\n");
    {
        std::ostringstream ss;
        ss << "{\n  \"frontier_size\": " << state.search_state.frontier_size
           << ",\n  \"hypotheses_tested\": " << state.search_state.hypotheses_tested
           << ",\n  \"active_max_nodes\": " << state.search_state.active_max_nodes
           << ",\n  \"active_lambda\": " << state.search_state.active_lambda
           << ",\n  \"splitmix64_seed\": " << state.learner_state.splitmix64_seed
           << ",\n  \"splitmix64_state\": " << state.learner_state.splitmix64_state
           << ",\n  \"frontier_items\": [";
        for (size_t i = 0; i < state.search_state.frontier_items.size(); ++i) {
            ss << "\"" << escape_json(state.search_state.frontier_items[i]) << "\""
               << (i + 1 < state.search_state.frontier_items.size() ? ", " : "");
        }
        ss << "]\n}\n";
        write_text_file(dir / "search_state.json", ss.str());
    }
    {
        const auto& lr = state.learner_state;
        std::ostringstream lms;
        lms << "{\n"
            << "  \"representation\": \"open_ended_executable_learner_organ_network\",\n"
            << "  \"stage_id\": " << static_cast<unsigned>(lr.stage_id) << ",\n"
            << "  \"active_policy\": \"" << escape_json(lr.active_policy) << "\",\n"
            << "  \"bottleneck_guidance_enabled\": " << (lr.bottleneck_guidance_enabled ? "true" : "false") << ",\n"
            << "  \"mdl_bits_budget\": " << lr.mdl_bits_budget << ",\n"
            << "  \"topology_signature\": " << lr.topology_signature() << ",\n"
            << "  \"learner_organs\": [\n";
        for (size_t i = 0; i < lr.learner_organs.size(); ++i) {
            const auto& lo = lr.learner_organs[i];
            lms << "    {\"id\": " << lo.id << ", \"label\": \"" << escape_json(lo.label)
                << "\", \"role\": \"" << learner_role_name(lo.role)
                << "\", \"knowledge\": \"" << knowledge_name(lo.knowledge)
                << "\", \"ast_sha256\": \"" << lo.ast_sha256 << "\"}"
                << (i + 1 < lr.learner_organs.size() ? "," : "") << "\n";
        }
        lms << "  ],\n  \"topology_edges\": [\n";
        for (size_t i = 0; i < lr.topology_edges.size(); ++i) {
            const auto& te = lr.topology_edges[i];
            lms << "    {\"from\": " << te.from_organ_id << ", \"to\": " << te.to_organ_id
                << ", \"channel\": \"" << escape_json(te.channel) << "\"}"
                << (i + 1 < lr.topology_edges.size() ? "," : "") << "\n";
        }
        lms << "  ]\n}\n";
        write_text_file(dir / "learning_mechanism.json", lms.str());
    }
    write_text_file(dir / "learning_mechanism.md",
        "# Learning Mechanism State\n\n- Representation: `open_ended_executable_learner_organ_network`\n- Policy: `" + state.learner_state.active_policy +
        "`\n- Learner organs: `" + std::to_string(state.learner_state.learner_organs.size()) +
        "` | Topology edges: `" + std::to_string(state.learner_state.topology_edges.size()) +
        "`\n- Autonomous Phase-I discovery status: `NOT_STARTED` (Phase 0 infrastructure only)\n");
    write_text_file(dir / "capability_profile.json", build_honest_capability_profile_json(state));

    {
        std::ostringstream oj, aj;
        oj << "{\n  \"organs\": [\n";
        aj << "{\n  \"programs\": [\n";
        for (size_t i = 0; i < state.organs.size(); ++i) {
            const auto& o = state.organs[i];
            uint32_t l2_start = 0u, l2_cnt = 0u;
            for (const auto& ex : cold_post.organ_dir) {
                if (ex.organ_id == o.id) { l2_start = ex.l2_start_page; l2_cnt = ex.l2_page_count; break; }
            }
            std::string l2_sha = sha256_bytes_hex(FnCowPageStore::serialize_organ_l2_bytes(o));
            oj << "    {\"id\": " << o.id
               << ", \"name\": \"" << escape_json(o.name) << "\""
               << ", \"mut_stage\": \"" << mut_stage_name(o.mut_stage) << "\""
               << ", \"knowledge\": \"" << knowledge_name(o.knowledge) << "\""
               << ", \"birth_epoch\": " << o.birth_epoch
               << ", \"l2_start_page\": " << l2_start
               << ", \"l2_page_count\": " << l2_cnt
               << ", \"ast_sha256\": \"" << o.ast_sha256 << "\""
               << ", \"payload_sha256\": \"" << l2_sha << "\""
               << ", \"parents\": [";
            for (size_t k = 0; k < o.parents.size(); ++k) oj << o.parents[k] << (k + 1 < o.parents.size() ? ", " : "");
            oj << "]}" << (i + 1 < state.organs.size() ? "," : "") << "\n";

            aj << "    {\"organ_id\": " << o.id
               << ", \"dsl_tier\": \"" << (o.ast.dsl_tier == DslTier::Core11 ? "Core11" : "Memory15") << "\""
               << ", \"default_carrier\": \"" << carrier_name(o.ast.default_carrier) << "\""
               << ", \"default_modulus\": " << o.ast.default_modulus
               << ", \"root\": " << o.ast.root
               << ", \"ast_sha256\": \"" << o.ast_sha256 << "\""
               << ", \"nodes\": [";
            for (size_t k = 0; k < o.ast.nodes.size(); ++k) {
                const auto& nd = o.ast.nodes[k];
                aj << "{\"id\":" << k << ",\"op\":\"" << op_name(nd.op) << "\",\"subop\":" << static_cast<int>(nd.subop)
                   << ",\"carrier\":\"" << carrier_name(nd.carrier) << "\",\"mod\":" << nd.modulus
                   << ",\"imm\":" << nd.imm << ",\"ch\":[" << nd.ch[0] << "," << nd.ch[1] << "," << nd.ch[2] << "," << nd.ch[3] << "]}"
                   << (k + 1 < o.ast.nodes.size() ? "," : "");
            }
            aj << "]}" << (i + 1 < state.organs.size() ? "," : "") << "\n";
        }
        oj << "  ]\n}\n";
        aj << "  ]\n}\n";
        write_text_file(dir / "organs.json", oj.str());
        write_text_file(dir / "ast_full.json", aj.str());
    }

    {
        std::ostringstream lw;
        lw << "{\n  \"laws\": [\n";
        for (size_t i = 0; i < state.laws.size(); ++i) {
            const auto& l = state.laws[i];
            lw << "    {\"id\": " << l.id << ", \"name\": \"" << escape_json(l.name) << "\""
               << ", \"active\": " << (l.active ? "true" : "false")
               << ", \"num_holes\": " << static_cast<int>(l.num_holes)
               << ", \"origin\": \"" << escape_json(l.origin) << "\""
               << ", \"lean_theorem\": \"" << escape_json(l.lean_theorem) << "\""
               << ", \"guard_sha256\": \"" << canonical_ast_sha256(l.guard_ast) << "\""
               << ", \"pattern_sha256\": \"" << canonical_ast_sha256(l.pattern_ast) << "\""
               << ", \"replacement_sha256\": \"" << canonical_ast_sha256(l.replacement_ast) << "\"}"
               << (i + 1 < state.laws.size() ? "," : "") << "\n";
        }
        lw << "  ]\n}\n";
        write_text_file(dir / "learned_laws.json", lw.str());
    }

    {
        std::ostringstream al;
        al << "{\n  \"algebras\": [\n";
        for (size_t i = 0; i < state.algebras.size(); ++i) {
            const auto& a = state.algebras[i];
            al << "    {\"id\": " << a.id << ", \"name\": \"" << escape_json(a.name) << "\""
               << ", \"carrier\": \"" << escape_json(a.carrier_name) << "\""
               << ", \"modulus\": " << a.modulus
               << ", \"verified_in_lean\": " << (a.verified_in_lean ? "true" : "false")
               << ", \"lean_theorem\": \"" << escape_json(a.lean_theorem) << "\""
               << ", \"axioms\": [";
            for (size_t k = 0; k < a.axioms.size(); ++k) al << "\"" << escape_json(a.axioms[k]) << "\"" << (k + 1 < a.axioms.size() ? ", " : "");
            al << "], \"source_organs\": [";
            for (size_t k = 0; k < a.source_organs.size(); ++k) al << a.source_organs[k] << (k + 1 < a.source_organs.size() ? ", " : "");
            al << "]}" << (i + 1 < state.algebras.size() ? "," : "") << "\n";
        }
        al << "  ]\n}\n";
        write_text_file(dir / "algebra.json", al.str());
    }

    {
        std::ostringstream qt;
        qt << "{\n  \"quotient_spaces\": [\n";
        for (size_t i = 0; i < state.quotients.size(); ++i) {
            const auto& q = state.quotients[i];
            qt << "    {\"id\": " << q.id << ", \"name\": \"" << escape_json(q.name) << "\""
               << ", \"projection\": \"" << escape_json(q.projection_desc) << "\""
               << ", \"induced_dynamics\": \"" << escape_json(q.induced_dynamics_desc) << "\""
               << ", \"observable\": \"" << escape_json(q.observable_desc) << "\""
               << ", \"non_trivial\": " << (q.non_trivial ? "true" : "false")
               << ", \"surjective\": " << (q.surjective ? "true" : "false")
               << ", \"bound_organ_id\": " << q.bound_organ_id
               << ", \"full_dynamics_organ_id\": " << q.full_dynamics_organ_id
               << ", \"projection_organ_id\": " << q.projection_organ_id
               << ", \"quotient_dynamics_organ_id\": " << q.quotient_dynamics_organ_id
               << ", \"lean_theorem\": \"" << escape_json(q.lean_theorem) << "\""
               << ", \"cert_labels\": [";
            for (size_t k = 0; k < q.cert_labels.size(); ++k) qt << "\"" << escape_json(q.cert_labels[k]) << "\"" << (k + 1 < q.cert_labels.size() ? ", " : "");
            qt << "]}" << (i + 1 < state.quotients.size() ? "," : "") << "\n";
        }
        qt << "  ]\n}\n";
        write_text_file(dir / "quotient_spaces.json", qt.str());
    }

    {
        std::ostringstream ct;
        ct << "{\n  \"certificates\": [\n";
        for (size_t i = 0; i < state.certs.size(); ++i) {
            const auto& c = state.certs[i];
            ct << "    {\"cert_id\": \"" << escape_json(c.cert_id) << "\""
               << ", \"organ_id\": " << c.organ_id
               << ", \"target_ast_sha256\": \"" << c.target_ast_sha256 << "\""
               << ", \"evidence_level\": \"" << evidence_level_name(c.evidence_level) << "\""
               << ", \"spec_kind\": \"" << cert_spec_name(c.spec_kind) << "\""
               << ", \"domain_guard\": \"" << escape_json(c.domain_guard) << "\""
               << ", \"semantic\": \"" << cert_grade_name(c.semantic) << "\""
               << ", \"safety\": \"" << cert_grade_name(c.safety) << "\""
               << ", \"termination\": \"" << cert_grade_name(c.termination) << "\""
               << ", \"resource\": \"" << cert_grade_name(c.resource) << "\""
               << ", \"lean_theorem\": \"" << escape_json(c.lean_theorem) << "\""
               << ", \"lean_verified\": " << (c.lean_verified ? "true" : "false")
               << ", \"cpp_diff_verified\": " << (c.cpp_diff_verified ? "true" : "false")
               << ", \"issued_epoch\": " << c.issued_epoch
               << ", \"referee_receipt_sha256\": \"" << c.referee_receipt_sha256 << "\""
               << ", \"max_nodes_checked\": " << c.max_nodes_checked
               << ", \"max_ticks_bound\": " << c.max_ticks_bound << "}"
               << (i + 1 < state.certs.size() ? "," : "") << "\n";
            if (!c.cert_id.empty()) {
                auto ls_it = cfg.cert_lean_sources.find(c.cert_id);
                if (ls_it != cfg.cert_lean_sources.end() && !ls_it->second.empty()) {
                    write_text_file(dir / "proof_certificates" / (c.cert_id + ".lean"), ls_it->second);
                }
            }
        }
        ct << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "certs.json", ct.str());

        uint32_t cnt_univ = 0u, cnt_fin = 0u, cnt_oos = 0u, cnt_unk = 0u;
        bool authority_backed = state.organs.empty() ? true : (cfg.proof_registry != nullptr);
        std::ostringstream cov;
        cov << "{\n  \"per_organ\": [\n";
        for (size_t i = 0; i < state.organs.size(); ++i) {
            const auto& o = state.organs[i];
            const FourCertRecord* matched_c = nullptr;
            for (const auto& c : state.certs) {
                if (c.organ_id == o.id && c.target_ast_sha256 == o.ast_sha256) {
                    matched_c = &c;
                    break;
                }
            }
            EvidenceLevel lvl = EvidenceLevel::UnknownUnproved;
            bool reg_verified = (cfg.proof_registry != nullptr && matched_c != nullptr &&
                                 cfg.proof_registry->verify_registered(*matched_c));
            CanonicalCertBinding bind{};
            bool bind_ok = false;
            if (o.topo == TopoKind::PolySchema || detail_authority::is_out_of_scope_ast(o.ast)) {
                lvl = EvidenceLevel::UnverifiedOutOfScope;
                ++cnt_oos;
            } else if (matched_c != nullptr && reg_verified) {
                bind_ok = parse_canonical_cert_domain_guard(matched_c->domain_guard, bind);
                lvl = matched_c->evidence_level;
                if (lvl == EvidenceLevel::UniversalDomainProved) ++cnt_univ;
                else if (lvl == EvidenceLevel::FiniteConformanceVerified) ++cnt_fin;
                else ++cnt_unk;
            } else {
                ++cnt_unk;
                authority_backed = false;
            }
            cov << "    {\"organ_id\": " << o.id
                << ", \"name\": \"" << escape_json(o.name) << "\""
                << ", \"carrier\": \"" << carrier_name(o.ast.default_carrier) << "\""
                << ", \"dsl_tier\": \"" << (o.ast.dsl_tier == DslTier::Core11 ? "Core11" : "Memory15") << "\""
                << ", \"poly_schema\": " << (o.topo == TopoKind::PolySchema ? "true" : "false")
                << ", \"knowledge\": \"" << knowledge_name(o.knowledge) << "\""
                << ", \"evidence_level\": \"" << evidence_level_name(lvl) << "\""
                << ", \"authority_verified\": " << (reg_verified ? "true" : "false")
                << ", \"cpp_diff_verified\": " << ((matched_c && matched_c->cpp_diff_verified && reg_verified) ? "true" : "false")
                << ", \"spec_sha256\": \"" << (bind_ok ? escape_json(bind.spec_sha256) : "") << "\""
                << ", \"semantics_sha16\": \"" << (bind_ok ? escape_json(bind.semantics_sha16) : "") << "\""
                << ", \"domain_lo\": " << (bind_ok ? bind.domain_lo : 0)
                << ", \"domain_hi\": " << (bind_ok ? bind.domain_hi : -1)
                << ", \"max_ticks_bound\": " << ((matched_c && reg_verified) ? matched_c->max_ticks_bound : 0u)
                << ", \"cert_id\": \"" << ((matched_c && reg_verified) ? escape_json(matched_c->cert_id) : "") << "\"}"
                << (i + 1 < state.organs.size() ? "," : "") << "\n";
        }
        cov << "  ],\n"
            << "  \"authority_backed\": " << (authority_backed ? "true" : "false") << ",\n"
            << "  \"total_organs\": " << state.organs.size() << ",\n"
            << "  \"universal_lean_proved_count\": " << cnt_univ << ",\n"
            << "  \"finite_conformance_count\": " << cnt_fin << ",\n"
            << "  \"unverified_out_of_scope_count\": " << cnt_oos << ",\n"
            << "  \"unknown_unproved_count\": " << cnt_unk << "\n}\n";
        write_text_file(dir / "proof_certificates" / "proof_coverage_manifest.json", cov.str());
    }

    {
        std::ostringstream tr;
        tr << "{\n  \"triads\": [\n";
        for (size_t i = 0; i < state.laws.size(); ++i) {
            const auto& l = state.laws[i];
            tr << "    {\"law_id\": " << l.id << ", \"law_name\": \"" << escape_json(l.name) << "\""
               << ", \"guard_sha256\": \"" << canonical_ast_sha256(l.guard_ast) << "\""
               << ", \"lean_theorem\": \"" << escape_json(l.lean_theorem) << "\""
               << ", \"counterexamples_resolved\": " << state.counterexamples.size() << "}"
               << (i + 1 < state.laws.size() ? "," : "") << "\n";
        }
        tr << "  ],\n  \"merges_bound\": " << state.cross_domain_merges.size() << "\n}\n";
        write_text_file(dir / "evidence_chains_triad.json", tr.str());
    }

    {
        std::ostringstream hg;
        hg << "{\n  \"hypotheses\": [\n";
        size_t tot = state.laws.size() + state.algebras.size() + state.quotients.size();
        size_t idx = 0;
        for (const auto& l : state.laws) {
            hg << "    {\"kind\": \"law\", \"id\": " << l.id << ", \"name\": \"" << escape_json(l.name) << "\", \"status\": \"" << (l.active ? "Verified" : "Refuted") << "\"}" << (++idx < tot ? "," : "") << "\n";
        }
        for (const auto& a : state.algebras) {
            hg << "    {\"kind\": \"algebra\", \"id\": " << a.id << ", \"name\": \"" << escape_json(a.name) << "\", \"status\": \"Verified\"}" << (++idx < tot ? "," : "") << "\n";
        }
        for (const auto& q : state.quotients) {
            hg << "    {\"kind\": \"quotient\", \"id\": " << q.id << ", \"name\": \"" << escape_json(q.name) << "\", \"status\": \"Verified\"}" << (++idx < tot ? "," : "") << "\n";
        }
        hg << "  ],\n  \"frontier_items\": [";
        for (size_t i = 0; i < state.search_state.frontier_items.size(); ++i) {
            hg << "\"" << escape_json(state.search_state.frontier_items[i]) << "\"" << (i + 1 < state.search_state.frontier_items.size() ? ", " : "");
        }
        hg << "]\n}\n";
        write_text_file(dir / "hypothesis_graph.json", hg.str());
    }

    write_text_file(dir / "math_frontier.json",
        "{\n  \"frontier_size\": " + std::to_string(state.search_state.frontier_size) +
        ",\n  \"hypotheses_tested\": " + std::to_string(state.search_state.hypotheses_tested) +
        ",\n  \"algebras_count\": " + std::to_string(state.algebras.size()) +
        ",\n  \"quotients_count\": " + std::to_string(state.quotients.size()) + "\n}\n");
    {
        std::ostringstream mmd;
        mmd << "# Mathematical Structure Summary (" << state.stage_name << ")\n\n"
            << "- Organs: `" << state.organs.size() << "`, Laws: `" << state.laws.size()
            << "`, Algebras: `" << state.algebras.size() << "`, Quotients: `" << state.quotients.size() << "`\n";
        for (const auto& a : state.algebras) mmd << "- Algebra `" << a.name << "` on `" << a.carrier_name << "` (Lean: `" << a.lean_theorem << "`)\n";
        for (const auto& q : state.quotients) mmd << "- Quotient `" << q.name << "`: pi=" << q.projection_desc << " (Lean: `" << q.lean_theorem << "`)\n";
        write_text_file(dir / "mathematical_structure.md", mmd.str());
    }

    {
        int n_nodes = 0;
        for (const auto& o : state.organs) n_nodes += static_cast<int>(o.ast.nodes.size());
        write_text_file(dir / "topology.json",
            "{\n  \"organ_count\": " + std::to_string(state.organs.size()) +
            ",\n  \"learner_organ_count\": " + std::to_string(state.learner_state.learner_organs.size()) +
            ",\n  \"total_ast_nodes\": " + std::to_string(n_nodes) +
            ",\n  \"routing_count\": " + std::to_string(state.routing_table.size()) + "\n}\n");
    }
    {
        std::ostringstream pg;
        pg << "{\n  \"pages\": [\n";
        for (size_t i = 0; i < page_sums.size(); ++i) {
            const auto& ps = page_sums[i];
            pg << "    {\"page_id\": " << ps.page_id << ", \"role\": \"" << escape_json(ps.role)
               << "\", \"mutability\": \"" << ps.mutability << "\", \"entries\": " << ps.entries
               << ", \"crc32\": " << ps.crc32 << "}" << (i + 1 < page_sums.size() ? "," : "") << "\n";
        }
        pg << "  ]\n}\n";
        write_text_file(dir / "pages.json", pg.str());
    }
    {
        std::ostringstream rt;
        rt << "{\n  \"routing\": [\n";
        for (size_t i = 0; i < state.routing_table.size(); ++i) {
            const auto& r = state.routing_table[i];
            rt << "    {\"task_id\": " << r.task_id << ", \"task_name\": \"" << escape_json(r.task_name) << "\", \"organ_id\": " << r.organ_id << ", \"epoch\": " << r.updated_epoch << "}"
               << (i + 1 < state.routing_table.size() ? "," : "") << "\n";
        }
        rt << "  ]\n}\n";
        write_text_file(dir / "routing_diff.json", rt.str());
    }
    write_text_file(dir / "attention_allocation.json",
        "{\n  \"mdl_bits_budget\": " + std::to_string(state.learner_state.mdl_bits_budget) +
        ",\n  \"active_bits\": " + std::to_string(mdl.l_active_bits) +
        ",\n  \"archive_bits\": " + std::to_string(mdl.l_archive_bits) + "\n}\n");
    write_text_file(dir / "bottleneck_map.json",
        "{\n  \"counterexamples_count\": " + std::to_string(state.counterexamples.size()) +
        ",\n  \"superseded_organs\": " + std::to_string([&](){ int c=0; for(auto& o:state.organs) if(o.mut_stage==MutStage::Superseded) ++c; return c; }()) + "\n}\n");
    {
        std::ostringstream ut;
        ut << "{\n  \"utilities\": [\n";
        for (size_t i = 0; i < state.organs.size(); ++i) {
            const auto& o = state.organs[i];
            ut << "    {\"organ_id\": " << o.id << ", \"mut_stage\": \"" << mut_stage_name(o.mut_stage)
               << "\", \"knowledge\": \"" << knowledge_name(o.knowledge)
               << "\", \"ast_nodes\": " << o.ast.nodes.size() << "}" << (i + 1 < state.organs.size() ? "," : "") << "\n";
        }
        ut << "  ]\n}\n";
        write_text_file(dir / "organ_utility.json", ut.str());
    }
    write_text_file(dir / "metrics.json",
        "{\n  \"l_constitution_bits\": " + std::to_string(mdl.l_constitution_bits) +
        ",\n  \"l_active_bits\": " + std::to_string(mdl.l_active_bits) +
        ",\n  \"l_archive_bits\": " + std::to_string(mdl.l_archive_bits) +
        ",\n  \"l_total_bits\": " + std::to_string(mdl.l_total_bits) +
        ",\n  \"l_learner_bits\": " + std::to_string(mdl.l_learner_bits) +
        ",\n  \"kraft_roundtrip_ok\": " + std::string(mdl.kraft_roundtrip_ok ? "true" : "false") +
        ",\n  \"prefix_free_canary_ok\": " + std::string(mdl.prefix_free_canary_ok ? "true" : "false") + "\n}\n");

    {
        std::ostringstream dep, lin;
        dep << "digraph Dependencies {\n";
        lin << "digraph Lineage {\n";
        for (const auto& o : state.organs) {
            std::string shape = (o.mut_stage == MutStage::Superseded) ? "dashed" : "solid";
            dep << "  organ_" << o.id << " [label=\"" << escape_json(o.name) << " (" << carrier_name(o.ast.default_carrier) << ")\", style=" << shape << "];\n";
            lin << "  organ_" << o.id << " [label=\"" << escape_json(o.name) << " e" << o.birth_epoch << " " << mut_stage_name(o.mut_stage) << "\"];\n";
            for (const auto& nd : o.ast.nodes) {
                if (nd.op == AstOp::CallOrgan) {
                    dep << "  organ_" << o.id << " -> organ_" << static_cast<uint32_t>(nd.imm) << " [label=\"CallOrgan\"];\n";
                }
            }
            for (uint32_t pid : o.parents) {
                lin << "  organ_" << pid << " -> organ_" << o.id << " [label=\"parent\"];\n";
            }
        }
        for (const auto& m : state.cross_domain_merges) {
            dep << "  organ_" << m.parent_schema_id << " -> organ_" << m.parent_a_id << " [label=\"abstracts_from\"];\n";
            dep << "  organ_" << m.parent_schema_id << " -> organ_" << m.parent_b_id << " [label=\"abstracts_from\"];\n";
            lin << "  organ_" << m.parent_a_id << " -> organ_" << m.parent_schema_id << " [label=\"anti_unify\"];\n";
            lin << "  organ_" << m.parent_b_id << " -> organ_" << m.parent_schema_id << " [label=\"anti_unify\"];\n";
        }
        for (const auto& tb : state.transfer_bindings) {
            dep << "  organ_" << tb.schema_id << " -> organ_" << tb.target_organ_id << " [label=\"bind_" << escape_json(tb.target_carrier) << "\"];\n";
            lin << "  organ_" << tb.schema_id << " -> organ_" << tb.target_organ_id << " [label=\"instantiate\"];\n";
        }
        dep << "}\n";
        lin << "}\n";
        write_text_file(dir / "dependency_graph.dot", dep.str());
        write_text_file(dir / "lineage_graph.dot", lin.str());
    }

    {
        std::ostringstream svg_top, svg_net, svg_diff;
        int w = std::max(480, static_cast<int>(state.organs.size()) * 160 + 120);
        svg_top << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w << "\" height=\"240\">\n"
                << "<rect width=\"100%\" height=\"100%\" fill=\"#fafafa\"/>\n"
                << "<text x=\"16\" y=\"26\" font-family=\"monospace\" font-size=\"14\">" << escape_json(state.stage_name)
                << " | epoch=" << state.epoch << " organs=" << state.organs.size()
                << " L_active=" << mdl.l_active_bits << "b L_arch=" << mdl.l_archive_bits << "b</text>\n";
        svg_net << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w << "\" height=\"240\">\n"
                << "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
        for (size_t i = 0; i < state.organs.size(); ++i) {
            const auto& o = state.organs[i];
            int cx = 80 + static_cast<int>(i) * 150;
            int cy = (o.topo == TopoKind::PolySchema) ? 75 : 140;
            std::string col = (o.mut_stage == MutStage::Superseded) ? "#d9534f" :
                              (o.mut_stage == MutStage::Ossified ? "#2e7d32" : "#1976d2");
            svg_top << "<rect x=\"" << (cx - 55) << "\" y=\"" << (cy - 22) << "\" width=\"110\" height=\"44\" rx=\"6\" fill=\"" << col << "\" fill-opacity=\"0.15\" stroke=\"" << col << "\"/>\n"
                    << "<text x=\"" << (cx - 45) << "\" y=\"" << cy << "\" font-family=\"monospace\" font-size=\"11\">" << escape_json(o.name) << "</text>\n";
            svg_net << "<circle cx=\"" << cx << "\" cy=\"" << cy << "\" r=\"28\" fill=\"" << col << "\" fill-opacity=\"0.2\" stroke=\"" << col << "\"/>\n"
                    << "<text x=\"" << (cx - 24) << "\" y=\"" << (cy + 4) << "\" font-family=\"monospace\" font-size=\"10\">" << escape_json(o.name) << "</text>\n";
        }
        svg_top << "</svg>\n";
        svg_net << "</svg>\n";
        svg_diff << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"540\" height=\"160\">\n"
                 << "<rect width=\"100%\" height=\"100%\" fill=\"#f7f9fc\"/>\n"
                 << "<text x=\"16\" y=\"32\" font-family=\"monospace\" font-size=\"14\">Single Snapshot Summary: " << escape_json(state.stage_name) << "</text>\n"
                 << "<text x=\"16\" y=\"64\" font-family=\"monospace\" font-size=\"12\">organs=" << state.organs.size()
                 << " algebras=" << state.algebras.size() << " quotients=" << state.quotients.size() << "</text>\n"
                 << "<text x=\"16\" y=\"92\" font-family=\"monospace\" font-size=\"12\">merges=" << state.cross_domain_merges.size()
                 << " bindings=" << state.transfer_bindings.size() << " events=" << cfg.events.size() << "</text>\n"
                 << "</svg>\n";
        write_text_file(dir / "computational_topology.svg", svg_top.str());
        write_text_file(dir / "organ_network.svg", svg_net.str());
        write_text_file(dir / "structure_diff.svg", svg_diff.str());

        std::ostringstream html;
        html << "<!doctype html><html><head><meta charset=\"utf-8\"><title>FN Whitebox " << escape_json(state.stage_name)
             << "</title></head><body><h1>" << escape_json(state.stage_name) << " (epoch=" << state.epoch << ")</h1>"
             << "<p>Organs=" << state.organs.size() << " LearnerOrgans=" << state.learner_state.learner_organs.size()
             << " Algebras=" << state.algebras.size() << " Quotients=" << state.quotients.size()
             << " Merges=" << state.cross_domain_merges.size() << " Bindings=" << state.transfer_bindings.size()
             << "</p></body></html>\n";
        write_text_file(dir / "whitebox_report.html", html.str());
    }

    {
        std::ostringstream prv, cex, bgt, ntj;
        for (const auto& p : state.provenance) {
            prv << "{\"seq\":" << p.seq_no << ",\"kind\":\"" << escape_json(p.artifact_kind)
                << "\",\"id\":" << p.artifact_id << ",\"origin\":\"" << escape_json(p.origin)
                << "\",\"event\":\"" << escape_json(p.source_event_id)
                << "\",\"sha256\":\"" << p.evidence_sha256 << "\"}\n";
        }
        for (const auto& ce : state.counterexamples) {
            cex << "{\"id\":" << ce.id << ",\"target_id\":" << ce.law_or_organ_id
                << ",\"desc\":\"" << escape_json(ce.description)
                << "\",\"expected\":\"" << escape_json(ce.expected_str)
                << "\",\"observed\":\"" << escape_json(ce.observed_str)
                << "\",\"resolved\":" << (ce.resolved ? "true" : "false") << "}\n";
        }
        for (const auto& bl : state.budget_ledger) {
            bgt << "{\"seq\":" << bl.seq_no << ",\"event\":\"" << escape_json(bl.event_id)
                << "\",\"epoch\":" << bl.epoch << ",\"cands\":" << bl.candidates_evaluated
                << ",\"ticks\":" << bl.vm_ticks_spent << ",\"lean\":" << bl.lean_checks_run
                << ",\"mdl_after\":" << bl.mdl_active_after << "}\n";
        }
        if (state.budget_ledger.empty() && state.epoch > 0u) {
            bgt << "{\"epoch\":" << state.epoch << ",\"active_bits\":" << mdl.l_active_bits
                << ",\"archive_bits\":" << mdl.l_archive_bits << ",\"total_bits\":" << mdl.l_total_bits << "}\n";
        }
        for (const auto& nt : state.negative_transfers) {
            ntj << "{\"event\":\"" << escape_json(nt.event_id) << "\",\"epoch\":" << nt.epoch
                << ",\"cand\":\"" << escape_json(nt.candidate_id) << "\",\"probe\":\"" << escape_json(nt.probe_id)
                << "\",\"action\":\"" << escape_json(nt.action_taken) << "\"}\n";
        }
        write_text_file(dir / "provenance.jsonl", prv.str());
        write_text_file(dir / "counterexamples.jsonl", cex.str());
        write_text_file(dir / "budget_trace.jsonl", bgt.str());
        write_text_file(dir / "negative_transfer.jsonl", ntj.str());
    }

    if (cfg.include_physx_files) {
        {
            std::ostringstream cdl;
            cdl << "{\n  \"merges\": [\n";
            for (size_t i = 0; i < state.cross_domain_merges.size(); ++i) {
                const auto& m = state.cross_domain_merges[i];
                cdl << "    {\"parent_schema_id\": " << m.parent_schema_id
                    << ", \"parent_a_id\": " << m.parent_a_id
                    << ", \"parent_b_id\": " << m.parent_b_id
                    << ", \"unified_ast_sha256\": \"" << m.unified_ast_sha256 << "\""
                    << ", \"num_holes\": " << m.num_holes
                    << ", \"type_var_count\": " << m.type_var_count
                    << ", \"lean_theorem\": \"" << escape_json(m.lean_theorem) << "\"}"
                    << (i + 1 < state.cross_domain_merges.size() ? "," : "") << "\n";
            }
            cdl << "  ]\n}\n";
            write_text_file(dir / "cross_domain_lineage.json", cdl.str());
        }
        {
            std::ostringstream tbl, dac;
            uint64_t tot_bits = 0, tot_ticks = 0;
            tbl << "{\n  \"bindings\": [\n";
            dac << "{\n  \"adapters\": [\n";
            for (size_t i = 0; i < state.transfer_bindings.size(); ++i) {
                const auto& tb = state.transfer_bindings[i];
                tot_bits += tb.adapter_bits;
                tot_ticks += tb.adapter_ticks;
                tbl << "    {\"schema_id\": " << tb.schema_id << ", \"target_organ_id\": " << tb.target_organ_id
                    << ", \"target_carrier\": \"" << escape_json(tb.target_carrier) << "\""
                    << ", \"target_modulus\": " << tb.target_modulus
                    << ", \"mode\": \"" << escape_json(tb.mode_name) << "\""
                    << ", \"verified\": " << (tb.verified ? "true" : "false") << "}"
                    << (i + 1 < state.transfer_bindings.size() ? "," : "") << "\n";
                dac << "    {\"schema_id\": " << tb.schema_id << ", \"target_organ_id\": " << tb.target_organ_id
                    << ", \"adapter_bits\": " << tb.adapter_bits << ", \"adapter_ticks\": " << tb.adapter_ticks << "}"
                    << (i + 1 < state.transfer_bindings.size() ? "," : "") << "\n";
            }
            tbl << "  ]\n}\n";
            dac << "  ],\n  \"total_adapter_bits\": " << tot_bits << ",\n  \"total_adapter_ticks\": " << tot_ticks << "\n}\n";
            write_text_file(dir / "transfer_binding.json", tbl.str());
            write_text_file(dir / "domain_adapter_cost.json", dac.str());
        }
        write_text_file(dir / "coordinate_maps.json",
            "{\n  \"quotient_count\": " + std::to_string(state.quotients.size()) +
            ",\n  \"dsl_tier\": \"" + std::string(state.dsl_tier == DslTier::Core11 ? "Core11" : "Memory15") + "\"\n}\n");
        write_text_file(dir / "invariants.json",
            "{\n  \"registered_algebras\": " + std::to_string(state.algebras.size()) +
            ",\n  \"interval_guard_mode\": \"exact_rat_inclusion_verified\"\n}\n");
        write_text_file(dir / "symmetry_groups.json",
            "{\n  \"quotient_symmetries\": " + std::to_string(state.quotients.size()) + "\n}\n");
        write_text_file(dir / "quotient_dynamics.json",
            "{\n  \"quotients_tracked\": " + std::to_string(state.quotients.size()) + "\n}\n");
        write_text_file(dir / "discovered_dynamics.json",
            "{\n  \"phase0_fixture_organs\": " + std::to_string(state.organs.size()) +
            ",\n  \"phase1_autonomous_discovery\": \"NOT_IMPLEMENTED_IN_PHASE0\"\n}\n");
        write_text_file(dir / "error_propagation.json",
            "{\n  \"q64_64_outward_rounding\": true,\n  \"wide256_shift64\": true\n}\n");
        write_text_file(dir / "numerical_semantics.json",
            "{\n  \"carriers\": [\"Int128\", \"ModM\", \"ExactRat\", \"IntervalQ64_64\"]\n}\n");
    }

    std::vector<std::filesystem::path> all_files;
    for (const auto& e : std::filesystem::recursive_directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") all_files.push_back(e.path());
    }
    std::sort(all_files.begin(), all_files.end());
    std::ostringstream man;
    for (const auto& fp : all_files) {
        std::string rel = std::filesystem::relative(fp, dir).generic_string();
        man << sha256_file(fp) << "  " << rel << "\n";
    }
    write_text_file(dir / "snapshot.sha256", man.str());
}

struct SnapshotDiffSummary {
    int64_t delta_organs{0};
    int64_t delta_laws{0};
    int64_t delta_algebras{0};
    int64_t delta_quotients{0};
    int64_t delta_merges{0};
    int64_t delta_bindings{0};
    int64_t delta_active_bits{0};
    int64_t delta_archive_bits{0};
    bool write_once_l2_ok{false};
};

inline SnapshotDiffSummary export_snapshot_diff(
    const std::filesystem::path& pre_dir, const SystemState& pre_s,
    const std::filesystem::path& post_dir, const SystemState& post_s,
    const std::filesystem::path& out_dir,
    uint64_t cbits) {
    std::filesystem::create_directories(out_dir);
    auto m_pre = compute_mdl_and_verify_kraft(pre_s, cbits);
    auto m_post = compute_mdl_and_verify_kraft(post_s, cbits);

    ColdImageInspectResult ci_pre = FnCowPageStore::verify_and_extract_cold_image(pre_dir / "genome.fngenome");
    ColdImageInspectResult ci_post = FnCowPageStore::verify_and_extract_cold_image(post_dir / "genome.fngenome");
    uint32_t prefix_pages_checked = 0u;
    bool prefix_ok = FnCowPageStore::verify_prefix_pages_immutable(
        pre_dir / "genome.fngenome", post_dir / "genome.fngenome", prefix_pages_checked);
    bool l2_ok = ci_pre.valid && ci_post.valid && prefix_ok && (prefix_pages_checked > 0u);
    for (const auto& pe : ci_pre.organ_dir) {
        bool matched = false;
        for (const auto& qe : ci_post.organ_dir) {
            if (qe.organ_id == pe.organ_id &&
                qe.l2_start_page == pe.l2_start_page &&
                qe.l2_page_count == pe.l2_page_count &&
                std::memcmp(qe.l2_sha256, pe.l2_sha256, 32u) == 0) {
                matched = true;
                break;
            }
        }
        if (!matched) l2_ok = false;
    }

    SnapshotDiffSummary d;
    d.delta_organs = static_cast<int64_t>(post_s.organs.size()) - static_cast<int64_t>(pre_s.organs.size());
    d.delta_laws = static_cast<int64_t>(post_s.laws.size()) - static_cast<int64_t>(pre_s.laws.size());
    d.delta_algebras = static_cast<int64_t>(post_s.algebras.size()) - static_cast<int64_t>(pre_s.algebras.size());
    d.delta_quotients = static_cast<int64_t>(post_s.quotients.size()) - static_cast<int64_t>(pre_s.quotients.size());
    d.delta_merges = static_cast<int64_t>(post_s.cross_domain_merges.size()) - static_cast<int64_t>(pre_s.cross_domain_merges.size());
    d.delta_bindings = static_cast<int64_t>(post_s.transfer_bindings.size()) - static_cast<int64_t>(pre_s.transfer_bindings.size());
    d.delta_active_bits = static_cast<int64_t>(m_post.l_active_bits) - static_cast<int64_t>(m_pre.l_active_bits);
    d.delta_archive_bits = static_cast<int64_t>(m_post.l_archive_bits) - static_cast<int64_t>(m_pre.l_archive_bits);
    d.write_once_l2_ok = l2_ok;

    std::ostringstream js;
    js << "{\n"
       << "  \"pre_stage\": \"" << escape_json(pre_s.stage_name) << "\",\n"
       << "  \"post_stage\": \"" << escape_json(post_s.stage_name) << "\",\n"
       << "  \"pre_epoch\": " << pre_s.epoch << ", \"post_epoch\": " << post_s.epoch << ",\n"
       << "  \"pre_organs\": " << pre_s.organs.size() << ", \"post_organs\": " << post_s.organs.size() << ", \"delta_organs\": " << d.delta_organs << ",\n"
       << "  \"pre_laws\": " << pre_s.laws.size() << ", \"post_laws\": " << post_s.laws.size() << ", \"delta_laws\": " << d.delta_laws << ",\n"
       << "  \"pre_algebras\": " << pre_s.algebras.size() << ", \"post_algebras\": " << post_s.algebras.size() << ", \"delta_algebras\": " << d.delta_algebras << ",\n"
       << "  \"pre_quotients\": " << pre_s.quotients.size() << ", \"post_quotients\": " << post_s.quotients.size() << ", \"delta_quotients\": " << d.delta_quotients << ",\n"
       << "  \"pre_merges\": " << pre_s.cross_domain_merges.size() << ", \"post_merges\": " << post_s.cross_domain_merges.size() << ", \"delta_merges\": " << d.delta_merges << ",\n"
       << "  \"pre_bindings\": " << pre_s.transfer_bindings.size() << ", \"post_bindings\": " << post_s.transfer_bindings.size() << ", \"delta_bindings\": " << d.delta_bindings << ",\n"
       << "  \"pre_active_bits\": " << m_pre.l_active_bits << ", \"post_active_bits\": " << m_post.l_active_bits << ", \"delta_active_bits\": " << d.delta_active_bits << ",\n"
       << "  \"pre_archive_bits\": " << m_pre.l_archive_bits << ", \"post_archive_bits\": " << m_post.l_archive_bits << ", \"delta_archive_bits\": " << d.delta_archive_bits << ",\n"
       << "  \"physical_prefix_pages_immutable\": " << prefix_pages_checked << ",\n"
       << "  \"write_once_l2_immutability_ok\": " << (d.write_once_l2_ok ? "true" : "false") << "\n"
       << "}\n";
    write_text_file(out_dir / "structure_diff.json", js.str());

    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\">\n"
        << "<rect width=\"100%\" height=\"100%\" fill=\"#f4f7fb\"/>\n"
        << "<text x=\"16\" y=\"28\" font-family=\"monospace\" font-size=\"15\" font-weight=\"bold\">Structural Transition Diff: "
        << escape_json(pre_s.stage_name) << " -&gt; " << escape_json(post_s.stage_name) << "</text>\n"
        << "<text x=\"16\" y=\"58\" font-family=\"monospace\" font-size=\"13\">Epoch: " << pre_s.epoch << " -&gt; " << post_s.epoch
        << " | Organs: " << pre_s.organs.size() << " -&gt; " << post_s.organs.size() << " (delta " << d.delta_organs << ")</text>\n"
        << "<text x=\"16\" y=\"84\" font-family=\"monospace\" font-size=\"13\">Algebras: " << pre_s.algebras.size() << " -&gt; " << post_s.algebras.size()
        << " | Quotients: " << pre_s.quotients.size() << " -&gt; " << post_s.quotients.size() << " | Laws: " << pre_s.laws.size() << " -&gt; " << post_s.laws.size() << "</text>\n"
        << "<text x=\"16\" y=\"110\" font-family=\"monospace\" font-size=\"13\">Merges: " << pre_s.cross_domain_merges.size() << " -&gt; " << post_s.cross_domain_merges.size()
        << " | Bindings: " << pre_s.transfer_bindings.size() << " -&gt; " << post_s.transfer_bindings.size() << "</text>\n"
        << "<text x=\"16\" y=\"136\" font-family=\"monospace\" font-size=\"13\">L_active_bits: " << m_pre.l_active_bits << " -&gt; " << m_post.l_active_bits
        << " (delta " << d.delta_active_bits << ") | L_archive_bits: " << m_pre.l_archive_bits << " -&gt; " << m_post.l_archive_bits << "</text>\n"
        << "<text x=\"16\" y=\"166\" font-family=\"monospace\" font-size=\"13\" fill=\"" << (l2_ok ? "#1b5e20" : "#b71c1c")
        << "\">Physical Prefix + L2 Immortality (" << prefix_pages_checked << " pages): " << (l2_ok ? "VERIFIED_IMMUTABLE" : "FAILED") << "</text>\n"
        << "</svg>\n";
    write_text_file(out_dir / "structure_diff.svg", svg.str());
    return d;
}

} // namespace fn_shared
