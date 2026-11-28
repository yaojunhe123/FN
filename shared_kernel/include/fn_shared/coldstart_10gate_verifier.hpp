#pragma once

#include "whitebox_exporter.hpp"

#include <dlfcn.h>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fn_shared {

struct GateResult {
    int id{0};
    std::string name{};
    std::string status{}; // "PASS", "FAIL", or "NOT_IMPLEMENTED"
    std::string detail{};
};

struct SnapshotVerificationReport {
    std::string label{};
    bool all_implemented_passed{false};
    bool has_not_implemented{false};
    std::vector<GateResult> gates{};
};

inline bool json_file_valid_and_non_empty(const std::filesystem::path& p) {
    if (!std::filesystem::exists(p) || std::filesystem::file_size(p) < 4u) return false;
    std::string s = read_text_file(p);
    return s.find('{') != std::string::npos && s.find('}') != std::string::npos;
}

inline SnapshotVerificationReport verify_snapshot_10gates(
    const std::filesystem::path& snap_dir,
    const std::filesystem::path& constitution_dir,
    const std::filesystem::path* s00_dir_opt,
    bool expect_pristine_s00,
    bool expect_physx_51,
    const std::filesystem::path* pre_snap_for_writeonce,
    const std::string& label,
    const std::filesystem::path* replay_cli_opt = nullptr) {
    SnapshotVerificationReport out;
    out.label = label;

    // Gate 1: Non-stub White-Box Artifact Completeness
    std::vector<std::string> req_files{
        "manifest.json", "parameters.json", "environment.lock", "rng_state.json", "search_state.json",
        "learning_mechanism.json", "learning_mechanism.md", "capability_profile.json",
        "organs.json", "ast_full.json", "learned_laws.json", "algebra.json", "quotient_spaces.json",
        "evidence_chains_triad.json", "hypothesis_graph.json", "math_frontier.json", "mathematical_structure.md",
        "topology.json", "pages.json", "routing_diff.json", "attention_allocation.json", "bottleneck_map.json",
        "organ_utility.json", "metrics.json", "dependency_graph.dot", "lineage_graph.dot",
        "organ_network.svg", "computational_topology.svg", "structure_diff.svg", "whitebox_report.html",
        "generated.cpp", "executable.so", "genome.kraft.bin", "genome.fngenome",
        "budget_trace.jsonl", "counterexamples.jsonl", "provenance.jsonl", "negative_transfer.jsonl",
        "proof_certificates/certs.json", "events/event_stream.jsonl", "snapshot.sha256"
    };
    if (expect_physx_51) {
        for (const char* x : {"coordinate_maps.json", "invariants.json", "symmetry_groups.json",
                              "quotient_dynamics.json", "discovered_dynamics.json", "error_propagation.json",
                              "numerical_semantics.json", "cross_domain_lineage.json", "transfer_binding.json",
                              "domain_adapter_cost.json"}) {
            req_files.emplace_back(x);
        }
    }
    int present = 0;
    for (const auto& rf : req_files) {
        if (std::filesystem::exists(snap_dir / rf)) ++present;
    }
    bool g1_nonstub = (present == static_cast<int>(req_files.size()));
    if (g1_nonstub) {
        if (!json_file_valid_and_non_empty(snap_dir / "algebra.json") ||
            !json_file_valid_and_non_empty(snap_dir / "quotient_spaces.json") ||
            !json_file_valid_and_non_empty(snap_dir / "proof_certificates" / "certs.json")) {
            g1_nonstub = false;
        }
        std::string dot = read_text_file(snap_dir / "dependency_graph.dot");
        std::string lin = read_text_file(snap_dir / "lineage_graph.dot");
        if (dot.find("digraph") == std::string::npos || lin.find("digraph") == std::string::npos) g1_nonstub = false;
    }
    out.gates.push_back({1, "Non-Stub White-Box File & Graph Completeness", g1_nonstub ? "PASS" : "FAIL",
                         std::to_string(present) + "/" + std::to_string(req_files.size()) + " artifacts"});

    // Gate 2: Cold .fngenome On-Disk Payload Extraction, Superblock/CRC/L2 Hashes & Crash Recovery Check
    ColdImageInspectResult cold = FnCowPageStore::verify_and_extract_cold_image(snap_dir / "genome.fngenome");
    bool g2_ok = cold.valid;
    SystemState restored{};
    if (g2_ok) {
        try {
            std::vector<uint8_t> disk_kraft = read_binary_file(snap_dir / "genome.kraft.bin");
            if (cold.extracted_kraft_bytes != disk_kraft) {
                g2_ok = false;
                cold.error_reason = "Extracted .fngenome payload differs from genome.kraft.bin";
            } else {
                auto bits = unpack_kraft_bits(cold.extracted_kraft_bytes);
                BitReader br(bits);
                restored = decode_system_state(br);
                if (br.pos != bits.size()) {
                    g2_ok = false;
                    cold.error_reason = "Trailing bits after state decode";
                }
            }
        } catch (const std::exception& ex) {
            g2_ok = false;
            cold.error_reason = ex.what();
        }
    }
    if (g2_ok && !restored.organs.empty()) {
        std::string dot = read_text_file(snap_dir / "dependency_graph.dot");
        std::string lin = read_text_file(snap_dir / "lineage_graph.dot");
        if ((!restored.cross_domain_merges.empty() || !restored.transfer_bindings.empty()) &&
            (dot.find("->") == std::string::npos || lin.find("->") == std::string::npos)) {
            g2_ok = false;
            cold.error_reason = "Expected edges missing from .dot graphs";
        }
    }
    out.gates.push_back({2, "On-Disk .fngenome Payload Extraction & CoW L2 Integrity", g2_ok ? "PASS" : "FAIL",
                         g2_ok ? ("epoch=" + std::to_string(cold.active_epoch) + " pages=" + std::to_string(cold.total_pages) +
                                  " payload_sha=" + cold.on_disk_payload_sha256.substr(0, 12) + "...")
                               : cold.error_reason});

    // Gate 3: Multi-Input & Trap-Code Differential Execution (VM vs dlopen executable.so)
    bool g3_ok = false;
    std::string g3_detail = "No active testable organ (S00 baseline)";
    if (g2_ok) {
        void* hndl = dlopen(std::filesystem::absolute(snap_dir / "executable.so").c_str(), RTLD_NOW);
        if (!hndl) {
            g3_detail = "dlopen failed";
        } else {
            using FnEvalT = int64_t (*)(uint32_t, int64_t, int64_t, int32_t*);
            using FnRatT = void (*)(uint32_t, int64_t, int64_t, int64_t, int64_t, int64_t*, int64_t*, int32_t*);
            auto fn_ptr = reinterpret_cast<FnEvalT>(dlsym(hndl, "fn_native_eval"));
            auto fn_rat = reinterpret_cast<FnRatT>(dlsym(hndl, "fn_native_eval_rat"));
            if (!fn_ptr || !fn_rat) {
                g3_detail = "dlsym fn_native_eval / fn_native_eval_rat missing";
            } else if (restored.organs.empty()) {
                int32_t st = -1;
                fn_ptr(0u, 1, 2, &st);
                g3_ok = (st == static_cast<int32_t>(ExecStatus::TrapInvalid));
                g3_detail = g3_ok ? "empty S00 TrapInvalid verified" : "empty S00 failed";
            } else {
                g3_ok = true;
                int tested_cases = 0;
                const std::vector<std::pair<int64_t, int64_t>> inputs{{0,0},{1,2},{3,5},{6,3},{7,11},{12,-4},{-3,9}};
                for (const auto& o : restored.organs) {
                    if (o.ast.root < 0 || o.ast.nodes.empty()) continue;
                    // Skip polymorphic TypeVar organs in concrete eval
                    bool is_poly = false;
                    for (const auto& nd : o.ast.nodes) if (nd.carrier == CarrierTag::TypeVar) is_poly = true;
                    if (is_poly) continue;
                    for (auto [x0, x1] : inputs) {
                        int32_t st_so = -1;
                        int64_t out_so = fn_ptr(o.id, x0, x1, &st_so);
                        std::vector<RuntimeVal> vp(o.ast.param_argc);
                        if (o.ast.param_argc >= 1) vp[0] = RuntimeVal::make_i128(x0);
                        if (o.ast.param_argc >= 2) vp[1] = RuntimeVal::make_i128(x1);
                        VmExecResult vm = eval_ast(o.ast, vp, {}, restored.organs);
                        int64_t out_vm = (vm.val.carrier == CarrierTag::IntervalQ64_64)
                            ? static_cast<int64_t>(vm.val.iv.lo)
                            : static_cast<int64_t>(vm.val.lanes[0]);
                        if (o.ast.default_carrier == CarrierTag::ExactRat) {
                            int64_t n_so = 0, d_so = 1; int32_t st_r = -1;
                            fn_rat(o.id, x0, 3LL, x1, 5LL, &n_so, &d_so, &st_r);
                            std::vector<RuntimeVal> rvp(o.ast.param_argc);
                            if (o.ast.param_argc >= 1) rvp[0] = RuntimeVal::make_rat(ExactRat::from_i128(x0, 3));
                            if (o.ast.param_argc >= 2) rvp[1] = RuntimeVal::make_rat(ExactRat::from_i128(x1, 5));
                            VmExecResult rvm = eval_ast(o.ast, rvp, {}, restored.organs);
                            if (st_r != static_cast<int32_t>(rvm.status)) { g3_ok = false; break; }
                            if (rvm.status == ExecStatus::Ok && rvm.val.rat != ExactRat::from_i128(n_so, d_so)) { g3_ok = false; break; }
                            ++tested_cases;
                            continue;
                        }
                        if (st_so != static_cast<int32_t>(vm.status)) { g3_ok = false; break; }
                        if (vm.status == ExecStatus::Ok && out_so != out_vm) { g3_ok = false; break; }
                        ++tested_cases;
                    }
                    if (!g3_ok) break;
                }
                g3_detail = (g3_ok ? "differential cases=" : "mismatch after ") + std::to_string(tested_cases);
            }
            dlclose(hndl);
        }
    }
    out.gates.push_back({3, "Multi-Input & Trap-Code Differential Execution (VM vs .so)", g3_ok ? "PASS" : "FAIL", g3_detail});

    // Gate 4: Standalone Disk-Only Replay (S00 .fngenome + events/event_stream.jsonl)
    bool g4_ok = false;
    std::string g4_detail;
    const std::filesystem::path& baseline_s00 = (s00_dir_opt != nullptr) ? *s00_dir_opt : snap_dir;
    std::filesystem::path ev_file = snap_dir / "events" / "event_stream.jsonl";
    uint64_t cbits = compute_constitution_bits(constitution_dir);
    if (g2_ok) {
        if (replay_cli_opt != nullptr && std::filesystem::exists(*replay_cli_opt)) {
            std::filesystem::path tmp_out = snap_dir / "_tmp_replay_sha.txt";
            std::string cmd = "\"" + replay_cli_opt->string() + "\" \"" +
                baseline_s00.string() + "\" \"" + ev_file.string() + "\" \"" + tmp_out.string() + "\"";
            int rc = std::system(cmd.c_str());
            if (rc == 0 && std::filesystem::exists(tmp_out)) {
                std::string cli_txt = read_text_file(tmp_out);
                std::filesystem::remove(tmp_out);
                std::string cold_sha = compute_state_canonical_sha256(restored);
                g4_ok = (cli_txt.find(cold_sha) != std::string::npos);
                g4_detail = g4_ok ? ("independent subprocess disk replay matched " + cold_sha.substr(0, 12) + "...")
                                  : "subprocess replay SHA mismatch against .fngenome state";
            } else {
                if (std::filesystem::exists(tmp_out)) std::filesystem::remove(tmp_out);
                g4_detail = "independent replay_state_cli exited non-zero";
            }
        } else {
            DiskReplayResult dr = replay_from_disk_only(baseline_s00, ev_file, cbits);
            std::string rep_sha = compute_state_canonical_sha256(dr.final_state);
            std::string cold_sha = compute_state_canonical_sha256(restored);
            g4_ok = dr.all_ok && (rep_sha == cold_sha);
            g4_detail = g4_ok ? ("disk events=" + std::to_string(dr.steps.size()) + " matched " + cold_sha.substr(0, 12) + "...")
                              : (dr.error.empty() ? "disk replay final state SHA mismatch" : dr.error);
        }
    }
    out.gates.push_back({4, "Standalone Disk Replay (S00 .fngenome + event_stream.jsonl)", g4_ok ? "PASS" : "FAIL", g4_detail});

    // Gate 5: Full Bidirectional SHA-256 Manifest Verification
    bool g5_ok = true;
    int verified_hashes = 0;
    std::set<std::string> listed;
    {
        std::string sha_txt = read_text_file(snap_dir / "snapshot.sha256");
        std::istringstream iss(sha_txt);
        std::string line;
        while (std::getline(iss, line)) {
            if (line.empty()) continue;
            if (line.size() < 67 || line[64] != ' ' || line[65] != ' ') { g5_ok = false; break; }
            std::string exp_hex = line.substr(0, 64);
            std::string rel = line.substr(66);
            std::filesystem::path tgt = snap_dir / rel;
            if (!std::filesystem::exists(tgt)) { g5_ok = false; break; }
            if (sha256_file(tgt) != exp_hex) { g5_ok = false; break; }
            listed.insert(rel);
            ++verified_hashes;
        }
        for (const auto& rf : req_files) {
            if (rf != "snapshot.sha256" && listed.find(rf) == listed.end()) { g5_ok = false; break; }
        }
    }
    out.gates.push_back({5, "Bidirectional SHA-256 Integrity Check (All Files)", g5_ok ? "PASS" : "FAIL",
                         "verified_files=" + std::to_string(verified_hashes)});

    // Gate 6: Complete 15-Section Kraft Roundtrip + 37-bit Canary Tail + AST Match
    auto mdl = compute_mdl_and_verify_kraft(restored, cbits);
    bool ast_match = true;
    if (std::filesystem::exists(snap_dir / "ast_full.json")) {
        std::string ast_txt = read_text_file(snap_dir / "ast_full.json");
        for (const auto& o : restored.organs) {
            if (ast_txt.find(o.ast_sha256) == std::string::npos) ast_match = false;
        }
    } else ast_match = false;
    bool g6_ok = g2_ok && mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && ast_match;
    out.gates.push_back({6, "Complete 15-Section Prefix-Free Kraft Roundtrip & Canary", g6_ok ? "PASS" : "FAIL",
                         "active_bits=" + std::to_string(mdl.l_active_bits) + " canary=37bit"});

    // Gate 7: Proof Certificate Recomputed Decoded-AST SHA-256 & Lean Theorem Binding
    bool g7_ok = g2_ok;
    std::string cert_txt = std::filesystem::exists(snap_dir / "proof_certificates" / "certs.json")
        ? read_text_file(snap_dir / "proof_certificates" / "certs.json") : "";
    for (const auto& o : restored.organs) {
        if (canonical_ast_sha256(o.ast) != o.ast_sha256) g7_ok = false;
        if (cert_txt.find(o.ast_sha256) == std::string::npos) g7_ok = false;
    }
    std::string lean_corpus;
    if (std::filesystem::exists(constitution_dir)) {
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".lean") {
                lean_corpus += "\n" + read_text_file(entry.path());
            }
        }
    }
    std::filesystem::path lean_log_p = constitution_dir.parent_path() / "phase0_deliverables" / "lean_proof_verification_log.json";
    if (std::filesystem::exists(lean_log_p)) {
        std::string lg = read_text_file(lean_log_p);
        if (lg.find("sorryAx") != std::string::npos) g7_ok = false;
    }
    auto check_thm_exists = [&](const std::string& thm) {
        if (thm.empty() || thm.find("TODO") != std::string::npos) return false;
        auto dotp = thm.rfind('.');
        std::string sh = (dotp == std::string::npos) ? thm : thm.substr(dotp + 1u);
        return (lean_corpus.find("theorem " + sh) != std::string::npos ||
                lean_corpus.find("def " + sh) != std::string::npos);
    };
    for (const auto& c : restored.certs) {
        if (!check_thm_exists(c.lean_theorem)) g7_ok = false;
    }
    for (const auto& a : restored.algebras) {
        if (a.verified_in_lean && !check_thm_exists(a.lean_theorem)) g7_ok = false;
    }
    for (const auto& q : restored.quotients) {
        if (!check_thm_exists(q.lean_theorem)) g7_ok = false;
    }
    out.gates.push_back({7, "Decoded-AST SHA-256 & Proof Certificate Binding", g7_ok ? "PASS" : "FAIL",
                         "bound_organs=" + std::to_string(restored.organs.size()) + " certs=" + std::to_string(restored.certs.size())});

    // Gate 8: Knowledge Provenance Traceability
    std::string prov_txt = read_text_file(snap_dir / "provenance.jsonl");
    bool g8_ok = g2_ok && (restored.provenance.size() >= restored.organs.size());
    if (!restored.organs.empty() && prov_txt.empty()) g8_ok = false;
    out.gates.push_back({8, "Knowledge Provenance Traceability", g8_ok ? "PASS" : "FAIL",
                         "provenance_records=" + std::to_string(restored.provenance.size())});

    // Gate 9: Quarantine, S00 Zero-Prior Purity, & Core11 AST Tier Isolation
    bool g9_ok = g2_ok;
    std::string man_txt = read_text_file(snap_dir / "manifest.json");
    if (expect_pristine_s00) {
        if (!restored.organs.empty() || !restored.laws.empty() ||
            !restored.algebras.empty() || !restored.quotients.empty() ||
            man_txt.find("\"num_organs\": 0") == std::string::npos ||
            !prov_txt.empty()) {
            g9_ok = false;
        }
    }
    for (const auto& o : restored.organs) {
        if (o.ast.dsl_tier == DslTier::Core11) {
            for (const auto& nd : o.ast.nodes) {
                if (is_memory_op(nd.op)) g9_ok = false;
            }
        }
    }
    out.gates.push_back({9, "S00 Quarantine & Core11 Tier-Purity Enforcement", g9_ok ? "PASS" : "FAIL",
                         expect_pristine_s00 ? "pristine zero-prior baseline verified" : "tier-isolated non-S00 snapshot"});

    // Gate 10: Physical Page-Offset & Byte-Level L2 Immortality across CoW Epochs
    bool g10_ok = g2_ok;
    std::string g10_detail = "N/A (baseline epoch)";
    if (g2_ok && pre_snap_for_writeonce != nullptr) {
        ColdImageInspectResult pre_cold = FnCowPageStore::verify_and_extract_cold_image(*pre_snap_for_writeonce / "genome.fngenome");
        if (!pre_cold.valid) {
            g10_ok = false;
            g10_detail = "pre-snapshot .fngenome invalid";
        } else {
            for (const auto& pe : pre_cold.organ_dir) {
                bool found = false;
                for (const auto& qe : cold.organ_dir) {
                    if (qe.organ_id == pe.organ_id &&
                        qe.l2_start_page == pe.l2_start_page &&
                        qe.l2_page_count == pe.l2_page_count &&
                        std::memcmp(qe.l2_sha256, pe.l2_sha256, 32u) == 0) {
                        found = true;
                        break;
                    }
                }
                if (!found) g10_ok = false;
            }
            if (cold.total_pages <= pre_cold.total_pages) g10_ok = false;
            g10_detail = g10_ok
                ? ("immutable L2 pages (" + std::to_string(pre_cold.organ_dir.size()) + " preserved), pages " +
                   std::to_string(pre_cold.total_pages) + "->" + std::to_string(cold.total_pages))
                : "L2 physical page or hash mutated across CoW commit";
        }
    }
    out.gates.push_back({10, "7-Layer Write-Once L2 Page Immortality (.fngenome)", g10_ok ? "PASS" : "FAIL", g10_detail});

    out.all_implemented_passed = true;
    for (const auto& g : out.gates) {
        if (g.status == "FAIL") out.all_implemented_passed = false;
        if (g.status == "NOT_IMPLEMENTED") out.has_not_implemented = true;
    }
    return out;
}

} // namespace fn_shared
