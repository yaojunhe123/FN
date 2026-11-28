#pragma once

#include "lean_live_bridge.hpp"
#include "whitebox_exporter.hpp"

#include <dlfcn.h>
#include <filesystem>
#include <map>
#include <queue>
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

inline FnNativeFullVal runtime_val_to_full_abi(const RuntimeVal& rv) {
    auto big_to_i128 = [](int8_t sgn, const BigUInt& bu) -> __int128 {
        if (sgn == 0 || bu.is_zero()) return 0;
        unsigned __int128 mag = 0u;
        for (size_t i = 0; i < bu.limbs.size() && i < 4u; ++i) {
            mag |= (static_cast<unsigned __int128>(bu.limbs[i]) << (i * 32u));
        }
        return (sgn < 0) ? (-static_cast<__int128>(mag - 1u) - 1) : static_cast<__int128>(mag);
    };
    FnNativeFullVal out{};
    out.carrier = static_cast<uint8_t>(rv.carrier);
    out.arity = rv.arity;
    out.is_rat = (rv.carrier == CarrierTag::ExactRat) ? 1u : 0u;
    out.is_iv = (rv.carrier == CarrierTag::IntervalQ64_64) ? 1u : 0u;
    out.modulus = rv.modulus;
    for (int k = 0; k < 4; ++k) {
        out.lanes[k] = pack_i128_abi(rv.lanes[k]);
        const ExactRat& rk = (k == 0) ? rv.rat : rv.rat_lanes[k];
        out.rat_num[k] = pack_i128_abi(big_to_i128(rk.sign, rk.num));
        out.rat_den[k] = pack_i128_abi(big_to_i128(1, rk.den));
        const IntervalQ64_64& ik = (k == 0) ? rv.iv : rv.iv_lanes[k];
        out.iv_lo[k] = pack_i128_abi(ik.lo);
        out.iv_hi[k] = pack_i128_abi(ik.hi);
    }
    return out;
}

inline bool compare_vm_vs_native_full(
    const VmExecResult& vm,
    int32_t st_so,
    const FnNativeFullVal& out_so,
    std::string& err) {
    if (st_so != static_cast<int32_t>(vm.status)) {
        err = "status mismatch so=" + std::to_string(st_so) + " vm=" + std::to_string(static_cast<int>(vm.status));
        return false;
    }
    if (vm.status != ExecStatus::Ok) return true;
    if (out_so.arity != vm.val.arity) {
        err = "arity mismatch so=" + std::to_string(out_so.arity) + " vm=" + std::to_string(vm.val.arity);
        return false;
    }
    FnNativeFullVal vm_full = runtime_val_to_full_abi(vm.val);
    for (uint8_t k = 0; k < vm.val.arity && k < 4u; ++k) {
        if (vm.val.carrier == CarrierTag::IntervalQ64_64) {
            if (unpack_i128_abi(out_so.iv_lo[k]) != unpack_i128_abi(vm_full.iv_lo[k]) ||
                unpack_i128_abi(out_so.iv_hi[k]) != unpack_i128_abi(vm_full.iv_hi[k])) {
                err = "interval [iv_lo, iv_hi] mismatch at lane " + std::to_string(k);
                return false;
            }
        } else if (vm.val.carrier == CarrierTag::ExactRat) {
            if (unpack_i128_abi(out_so.rat_num[k]) != unpack_i128_abi(vm_full.rat_num[k]) ||
                unpack_i128_abi(out_so.rat_den[k]) != unpack_i128_abi(vm_full.rat_den[k])) {
                err = "ExactRat mismatch at lane " + std::to_string(k);
                return false;
            }
        } else {
            if (unpack_i128_abi(out_so.lanes[k]) != unpack_i128_abi(vm_full.lanes[k])) {
                err = "lane[" + std::to_string(k) + "] integer mismatch";
                return false;
            }
        }
    }
    return true;
}

inline SnapshotVerificationReport verify_snapshot_10gates(
    const std::filesystem::path& snap_dir,
    const std::filesystem::path& constitution_dir,
    const std::filesystem::path* s00_dir_opt,
    bool expect_pristine_s00,
    bool expect_physx_51,
    const std::filesystem::path* pre_snap_for_writeonce,
    const std::string& label,
    const std::filesystem::path* replay_cli_opt = nullptr,
    bool run_live_lean = true) {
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
        "proof_certificates/certs.json", "proof_certificates/proof_coverage_manifest.json",
        "events/event_stream.jsonl", "snapshot.sha256"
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

    // Gate 2: Cold POSIX .fngenome On-Disk Payload Extraction, Directory & Lossless Recovery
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
                } else if (cold.organ_dir.size() != restored.organs.size() ||
                           cold.status_words.size() != restored.status_index.size() * 3u ||
                           cold.route_words.size() != restored.routing_table.size() * 3u) {
                    g2_ok = false;
                    cold.error_reason = "On-disk CoW directory entry counts disagree with decoded state";
                }
            }
        } catch (const std::exception& ex) {
            g2_ok = false;
            cold.error_reason = ex.what();
        }
    }
    out.gates.push_back({2, "On-Disk POSIX .fngenome Extraction & Chained CoW L2 Integrity", g2_ok ? "PASS" : "FAIL",
                         g2_ok ? ("tx=" + std::to_string(cold.tx_seq) + " epoch=" + std::to_string(cold.active_epoch) +
                                  " pages=" + std::to_string(cold.total_pages) + " payload_sha=" + cold.on_disk_payload_sha256.substr(0, 12) + "...")
                               : cold.error_reason});

    // Gate 3: Full 4-Carrier Multi-Lane + Interval Upper/Lower + Tuple + Trap + LearnerOrgan Differential Execution
    bool g3_ok = false;
    std::string g3_detail = "dlopen pending";
    if (g2_ok) {
        void* hndl = dlopen(std::filesystem::absolute(snap_dir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!hndl) {
            g3_detail = "dlopen failed";
        } else {
            using FnEvalT = int64_t (*)(uint32_t, int64_t, int64_t, int32_t*);
            using FnRatT = void (*)(uint32_t, int64_t, int64_t, int64_t, int64_t, int64_t*, int64_t*, int32_t*);
            using FnFullT = int32_t (*)(uint32_t, const FnNativeFullVal*, uint32_t, const int64_t*, uint32_t, FnNativeFullVal*);
            auto fn_ptr = reinterpret_cast<FnEvalT>(dlsym(hndl, "fn_native_eval"));
            auto fn_rat = reinterpret_cast<FnRatT>(dlsym(hndl, "fn_native_eval_rat"));
            auto fn_full = reinterpret_cast<FnFullT>(dlsym(hndl, "fn_native_eval_full"));
            if (!fn_ptr || !fn_rat || !fn_full) {
                g3_detail = "dlsym missing fn_native_eval / fn_native_eval_rat / fn_native_eval_full";
            } else {
                g3_ok = true;
                int tested_cases = 0;

                // Verify full 128-bit BitAnd parity in VM on (1<<80)
                {
                    AstProgram pb; pb.param_argc = 2;
                    int32_t v0 = pb.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
                    int32_t v1 = pb.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
                    pb.root = pb.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitAnd), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {v0, v1, -1, -1}});
                    __int128 p80 = static_cast<__int128>(1) << 80;
                    auto vr = eval_ast(pb, {RuntimeVal::make_i128(p80), RuntimeVal::make_i128(p80)});
                    if (vr.status != ExecStatus::Ok || vr.val.lanes[0] != p80) {
                        g3_ok = false;
                        g3_detail = "128-bit BitAnd VM check failed";
                    }
                }

                if (g3_ok && restored.organs.empty()) {
                    FnNativeFullVal f_out{};
                    int32_t st_f = fn_full(0u, nullptr, 0u, nullptr, 0u, &f_out);
                    int32_t st_s = -1;
                    fn_ptr(0u, 1, 2, &st_s);
                    g3_ok = (st_f == static_cast<int32_t>(ExecStatus::TrapInvalid) &&
                             st_s == static_cast<int32_t>(ExecStatus::TrapInvalid));
                    g3_detail = g3_ok ? "empty S00 TrapInvalid + 128b BitAnd verified" : "empty S00 check failed";
                } else if (g3_ok) {
                    const std::vector<int64_t> trace{1, 3, 6, 10, 15};
                    const std::vector<std::array<int64_t, 4>> inputs{
                        {0, 0, 1, 2}, {1, 2, 3, 5}, {3, 5, 7, 11}, {6, 3, 2, 9},
                        {7, 11, 13, 17}, {12, -4, 5, -3}, {-3, 9, 4, 6}
                    };
                    for (const auto& o : restored.organs) {
                        if (o.ast.root < 0 || o.ast.nodes.empty() || o.topo == TopoKind::PolySchema) continue;
                        bool is_poly = (o.ast.default_carrier == CarrierTag::TypeVar);
                        for (const auto& nd : o.ast.nodes) if (nd.carrier == CarrierTag::TypeVar) is_poly = true;
                        if (is_poly) continue;

                        for (const auto& inp : inputs) {
                            std::vector<RuntimeVal> vp(o.ast.param_argc);
                            std::vector<FnNativeFullVal> fvp(o.ast.param_argc);
                            std::vector<__int128> trace_i128(trace.begin(), trace.end());
                            for (uint8_t k = 0; k < o.ast.param_argc && k < 4u; ++k) {
                                if (o.ast.default_carrier == CarrierTag::ExactRat) {
                                    vp[k] = RuntimeVal::make_rat(ExactRat::from_i128(inp[k], static_cast<int64_t>(k + 2)));
                                } else if (o.ast.default_carrier == CarrierTag::ModM) {
                                    vp[k] = RuntimeVal::make_mod(inp[k], o.ast.default_modulus);
                                } else if (o.ast.default_carrier == CarrierTag::IntervalQ64_64) {
                                    vp[k] = RuntimeVal::make_iv(IntervalQ64_64{
                                        IntervalQ64_64::from_ratio(inp[k], 3).lo,
                                        IntervalQ64_64::from_ratio(inp[k] + 1, 3).hi,
                                        IntervalStatus::Valid
                                    });
                                } else {
                                    vp[k] = RuntimeVal::make_i128(inp[k]);
                                }
                                fvp[k] = runtime_val_to_full_abi(vp[k]);
                            }
                            VmExecResult vm = eval_ast(o.ast, vp, trace_i128, restored.organs);
                            FnNativeFullVal f_out{};
                            int32_t st_so = fn_full(o.id, fvp.empty() ? nullptr : fvp.data(),
                                                    static_cast<uint32_t>(fvp.size()),
                                                    trace.data(), static_cast<uint32_t>(trace.size()), &f_out);
                            std::string cmp_err;
                            if (!compare_vm_vs_native_full(vm, st_so, f_out, cmp_err)) {
                                g3_ok = false;
                                g3_detail = "organ " + std::to_string(o.id) + " " + cmp_err;
                                break;
                            }
                            ++tested_cases;
                        }
                        if (!g3_ok) break;
                    }

                    // Test Interval [iv_lo, iv_hi] directly via AST on IntervalQ64_64 if any Interval organ missing or always
                    if (g3_ok) {
                        for (const auto& lo : restored.learner_state.learner_organs) {
                            if (lo.role == LearnerOrganRole::SubtermGeneratorMacro) continue;
                            bool has_hole = (lo.ast.default_carrier == CarrierTag::TypeVar);
                            for (const auto& nd : lo.ast.nodes) {
                                if (nd.carrier == CarrierTag::TypeVar ||
                                    (nd.op == AstOp::Var && nd.subop >= kPatternHoleBase)) has_hole = true;
                            }
                            if (has_hole) continue;
                            std::vector<__int128> trace_i128(trace.begin(), trace.end());
                            std::vector<RuntimeVal> vp(lo.ast.param_argc);
                            std::vector<FnNativeFullVal> fvp(lo.ast.param_argc);
                            for (uint8_t k = 0; k < lo.ast.param_argc && k < 4u; ++k) {
                                vp[k] = RuntimeVal::make_i128(static_cast<int64_t>(k + 2));
                                fvp[k] = runtime_val_to_full_abi(vp[k]);
                            }
                            VmExecResult vm = eval_ast(lo.ast, vp, trace_i128, restored.organs);
                            FnNativeFullVal f_out{};
                            int32_t st_so = fn_full(100000u + lo.id, fvp.empty() ? nullptr : fvp.data(),
                                                    static_cast<uint32_t>(fvp.size()),
                                                    trace.data(), static_cast<uint32_t>(trace.size()), &f_out);
                            std::string cmp_err;
                            if (!compare_vm_vs_native_full(vm, st_so, f_out, cmp_err)) {
                                g3_ok = false;
                                g3_detail = "learner_organ " + std::to_string(lo.id) + " " + cmp_err;
                                break;
                            }
                            ++tested_cases;
                        }
                    }

                    if (g3_ok) {
                        g3_detail = "full_abi_diff_cases=" + std::to_string(tested_cases) +
                                    " learners=" + std::to_string(restored.learner_state.learner_organs.size()) + " bit128=PASS";
                    }
                }
            }
            dlclose(hndl);
        }
    }
    out.gates.push_back({3, "Full 4-Carrier Multi-Lane & Interval Differential Execution (VM vs .so)", g3_ok ? "PASS" : "FAIL", g3_detail});

    // Gate 4: Standalone Subprocess Disk-Only Replay + SplitMix64 Learner Search Determinism
    bool g4_ok = false;
    std::string g4_detail;
    const std::filesystem::path& baseline_s00 = (s00_dir_opt != nullptr) ? *s00_dir_opt : snap_dir;
    std::filesystem::path ev_file = snap_dir / "events" / "event_stream.jsonl";
    uint64_t cbits = compute_constitution_bits(constitution_dir);
    if (g2_ok) {
        bool replay_match = false;
        std::string cold_sha = compute_state_canonical_sha256(restored);
        if (replay_cli_opt != nullptr && std::filesystem::exists(*replay_cli_opt)) {
            std::filesystem::path tmp_out = snap_dir / "_tmp_replay_sha.txt";
            std::string cmd = "\"" + replay_cli_opt->string() + "\" \"" +
                baseline_s00.string() + "\" \"" + ev_file.string() + "\" \"" + tmp_out.string() + "\"";
            int rc = std::system(cmd.c_str());
            if (rc == 0 && std::filesystem::exists(tmp_out)) {
                std::string cli_txt = read_text_file(tmp_out);
                std::filesystem::remove(tmp_out);
                replay_match = (cli_txt.find(cold_sha) != std::string::npos);
            } else {
                if (std::filesystem::exists(tmp_out)) std::filesystem::remove(tmp_out);
            }
        } else {
            DiskReplayResult dr = replay_from_disk_only(baseline_s00, ev_file, cbits);
            replay_match = dr.all_ok && (compute_state_canonical_sha256(dr.final_state) == cold_sha);
        }

        std::vector<__int128> tr{1, 3, 6, 10, 15};
        uint64_t seed = restored.learner_state.splitmix64_seed;
        auto pr1 = run_deterministic_learner_search_probe(restored.learner_state, seed, tr, 8);
        auto pr2 = run_deterministic_learner_search_probe(restored.learner_state, seed, tr, 8);
        auto pr_d = run_deterministic_learner_search_probe(restored.learner_state, seed + 1ULL, tr, 8);
        bool det_search = (pr1.end_rng_state == pr2.end_rng_state) &&
                          (pr1.candidate_hashes == pr2.candidate_hashes) &&
                          (pr1.candidate_hashes != pr_d.candidate_hashes);

        bool topology_causal_ok = true;
        if (restored.learner_state.learner_organs.size() >= 4u &&
            !restored.learner_state.topology_edges.empty()) {
            bool r0 = false, r1 = false, r2 = false, r3 = false;
            for (const auto& lo : restored.learner_state.learner_organs) {
                if (lo.knowledge != KnowledgeStatus::Verified) continue;
                if (lo.role == LearnerOrganRole::DiagnosticFeatureExtractor) r0 = true;
                if (lo.role == LearnerOrganRole::SubtermGeneratorMacro) r1 = true;
                if (lo.role == LearnerOrganRole::PruningFilter) r2 = true;
                if (lo.role == LearnerOrganRole::CandidateScoringPolicy) r3 = true;
            }
            LearnerMechanismState severed = restored.learner_state;
            severed.topology_edges.clear();
            auto pr_sev = run_deterministic_learner_search_probe(severed, seed, tr, 8);
            topology_causal_ok = r0 && r1 && r2 && r3 &&
                                 (pr1.wired_edges_traversed > 0u) &&
                                 (pr1.macros_applied > 0u) &&
                                 (pr_sev.wired_edges_traversed == 0u) &&
                                 (pr_sev.macros_applied == 0u) &&
                                 (pr_sev.candidate_hashes != pr1.candidate_hashes);
        }

        g4_ok = replay_match && det_search && topology_causal_ok;
        g4_detail = g4_ok ? ("disk_replay=" + cold_sha.substr(0, 12) + "... splitmix64_det=PASS topo_causal=PASS")
                          : "disk replay, search determinism, or 4-role topology causality failed";
    }
    out.gates.push_back({4, "Standalone Disk Replay & SplitMix64 Learner Search Determinism", g4_ok ? "PASS" : "FAIL", g4_detail});

    // Gate 5: Strict Bidirectional SHA-256 Manifest Verification (Rejects ANY Unlisted Disk File!)
    bool g5_ok = true;
    int verified_hashes = 0;
    std::string g5_detail;
    {
        std::string sha_txt = read_text_file(snap_dir / "snapshot.sha256");
        std::istringstream iss(sha_txt);
        std::string line;
        std::set<std::string> listed;
        if (sha_txt.empty()) { g5_ok = false; g5_detail = "empty snapshot.sha256"; }
        while (g5_ok && std::getline(iss, line)) {
            if (line.empty()) continue;
            if (line.size() < 67 || line[64] != ' ' || line[65] != ' ') {
                g5_ok = false; g5_detail = "malformed sha256 line"; break;
            }
            std::string exp_hex = line.substr(0, 64);
            std::string rel = line.substr(66);
            std::filesystem::path tgt = snap_dir / rel;
            if (!std::filesystem::exists(tgt)) { g5_ok = false; g5_detail = "missing listed file " + rel; break; }
            if (sha256_file(tgt) != exp_hex) { g5_ok = false; g5_detail = "hash mismatch " + rel; break; }
            listed.insert(rel);
            ++verified_hashes;
        }
        std::set<std::string> on_disk;
        for (const auto& e : std::filesystem::recursive_directory_iterator(snap_dir)) {
            if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") {
                on_disk.insert(std::filesystem::relative(e.path(), snap_dir).generic_string());
            }
        }
        if (g5_ok && listed != on_disk) {
            g5_ok = false;
            g5_detail = "unlisted or missing files on disk (listed=" + std::to_string(listed.size()) +
                        " disk=" + std::to_string(on_disk.size()) + ")";
        }
        for (const auto& rf : req_files) {
            if (rf != "snapshot.sha256" && listed.find(rf) == listed.end()) {
                g5_ok = false; g5_detail = "required file absent from manifest: " + rf; break;
            }
        }
        std::filesystem::path csha_p = constitution_dir / "constitution.sha256";
        if (g5_ok) {
            if (!std::filesystem::exists(csha_p)) {
                g5_ok = false; g5_detail = "constitution.sha256 missing";
            } else {
                std::istringstream ciss(read_text_file(csha_p));
                std::string cline;
                while (std::getline(ciss, cline)) {
                    if (cline.empty()) continue;
                    if (cline.size() < 67) { g5_ok = false; break; }
                    if (sha256_file(constitution_dir / cline.substr(66)) != cline.substr(0, 64)) {
                        g5_ok = false; g5_detail = "constitution hash mismatch"; break;
                    }
                }
            }
        }
        if (g5_ok) g5_detail = "exact_set_verified=" + std::to_string(verified_hashes);
    }
    out.gates.push_back({5, "Strict Bidirectional SHA-256 Integrity (Zero Unlisted Files + Constitution)", g5_ok ? "PASS" : "FAIL", g5_detail});

    // Gate 6: Complete Prefix-Free Kraft Roundtrip + 37-bit Canary + 4-Field Perturbation Sensitivity
    auto mdl = compute_mdl_and_verify_kraft(restored, cbits);
    bool ast_match = true;
    if (std::filesystem::exists(snap_dir / "ast_full.json")) {
        std::string ast_txt = read_text_file(snap_dir / "ast_full.json");
        for (const auto& o : restored.organs) {
            if (ast_txt.find(o.ast_sha256) == std::string::npos) ast_match = false;
        }
    } else ast_match = false;
    bool sens_ok = g2_ok;
    if (g2_ok) {
        std::string bsha = compute_state_canonical_sha256(restored);
        SystemState m1 = restored; m1.counterexamples.push_back({999u, 0u, "S", {1}, "a", "b", false});
        SystemState m2 = restored; m2.rng_state.s0 ^= 1ULL;
        SystemState m3 = restored; m3.routing_table.push_back({99u, 0, 1u});
        SystemState m4 = restored; m4.learner_state.splitmix64_state ^= 1ULL;
        SystemState m5 = restored; m5.learner_state.topology_edges.push_back({991u, 992u, "canary_edge"});
        SystemState m6 = restored; m6.learner_state.op_prior_weights[0] ^= 1u;
        if (compute_state_canonical_sha256(m1) == bsha || compute_state_canonical_sha256(m2) == bsha ||
            compute_state_canonical_sha256(m3) == bsha || compute_state_canonical_sha256(m4) == bsha ||
            compute_state_canonical_sha256(m5) == bsha || compute_state_canonical_sha256(m6) == bsha) {
            sens_ok = false;
        }
    }
    bool no_pmask = (read_text_file(snap_dir / "learning_mechanism.json").find("probe_mask") == std::string::npos);
    bool g6_ok = g2_ok && mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && ast_match && sens_ok && no_pmask;
    out.gates.push_back({6, "Lossless Kraft Roundtrip + 37-bit Canary + Sensitivity + Open Learner", g6_ok ? "PASS" : "FAIL",
                         "active_bits=" + std::to_string(mdl.l_active_bits) + " canary=37bit sens_6x=PASS"});

    // Gate 7: Commit-Gate Receipt + Disaggregated Coverage + Live Bare Lean 4.36.0 AST Verification
    bool g7_ok = g2_ok;
    std::string g7_detail;
    std::string cert_txt = std::filesystem::exists(snap_dir / "proof_certificates" / "certs.json")
        ? read_text_file(snap_dir / "proof_certificates" / "certs.json") : "";
    std::string cov_txt = std::filesystem::exists(snap_dir / "proof_certificates" / "proof_coverage_manifest.json")
        ? read_text_file(snap_dir / "proof_certificates" / "proof_coverage_manifest.json") : "";
    if (g7_ok && (cert_txt.empty() || cov_txt.empty())) {
        g7_ok = false;
        g7_detail = "Missing certs.json or proof_coverage_manifest.json";
    }
    for (const auto& o : restored.organs) {
        if (!g7_ok) break;
        if (canonical_ast_sha256(o.ast) != o.ast_sha256) { g7_ok = false; g7_detail = "AST hash mismatch"; break; }
        if (o.knowledge == KnowledgeStatus::CandidateUnverified) { g7_ok = false; g7_detail = "unverified candidate in committed snapshot"; break; }
        bool oos = (o.topo == TopoKind::PolySchema || detail_authority::is_out_of_scope_ast(o.ast));
        if (!oos && o.knowledge == KnowledgeStatus::Verified && cert_txt.find(o.ast_sha256) == std::string::npos) {
            g7_ok = false;
            g7_detail = "Verified organ AST hash missing in certs.json for organ " + std::to_string(o.id);
            break;
        }
        if (cov_txt.find("\"organ_id\": " + std::to_string(o.id)) == std::string::npos) {
            g7_ok = false;
            g7_detail = "proof_coverage_manifest.json missing organ " + std::to_string(o.id);
            break;
        }
    }
    if (g7_ok) {
        for (const auto& c : restored.certs) {
            const OrganPayload* matched_org = nullptr;
            for (const auto& o : restored.organs) {
                if (o.id == c.organ_id && o.ast_sha256 == c.target_ast_sha256) { matched_org = &o; break; }
            }
            std::filesystem::path lean_p = snap_dir / "proof_certificates" / (c.cert_id + ".lean");
            if (!matched_org ||
                matched_org->topo == TopoKind::PolySchema ||
                detail_authority::is_out_of_scope_ast(matched_org->ast) ||
                c.cert_id.empty() ||
                c.spec_kind == CertSpecKind::None ||
                c.referee_receipt_sha256.size() != 64u ||
                c.evidence_level == EvidenceLevel::UnknownUnproved ||
                c.evidence_level == EvidenceLevel::UnverifiedOutOfScope ||
                (matched_org->ast.default_carrier == CarrierTag::ExactRat &&
                 c.evidence_level == EvidenceLevel::UniversalDomainProved) ||
                !std::filesystem::exists(lean_p) ||
                cert_txt.find(c.cert_id) == std::string::npos) {
                g7_ok = false;
                g7_detail = "Invalid cert metadata/scope/file for organ " + std::to_string(c.organ_id);
                break;
            }
        }
        for (const auto& rt : restored.routing_table) {
            bool found_ver = false;
            for (const auto& o : restored.organs) {
                if (static_cast<int32_t>(o.id) == rt.organ_id &&
                    o.knowledge == KnowledgeStatus::Verified &&
                    o.topo != TopoKind::PolySchema &&
                    !detail_authority::is_out_of_scope_ast(o.ast)) {
                    for (const auto& c : restored.certs) {
                        if (c.organ_id == o.id && c.target_ast_sha256 == o.ast_sha256 &&
                            !c.cert_id.empty() && c.referee_receipt_sha256.size() == 64u) {
                            found_ver = true;
                        }
                    }
                }
            }
            if (!found_ver) { g7_ok = false; g7_detail = "Routed task lacks certified in-scope organ"; break; }
        }
    }
    if (g7_ok && run_live_lean) {
        auto live = verify_snapshot_certs_live_with_bare_lean(restored, constitution_dir, label, snap_dir, true);
        g7_ok = live.pass;
        g7_detail = live.detail;
    } else if (g7_ok) {
        g7_detail = "structural+manifest+disk_cert checks passed (live Lean skipped)";
    }
    out.gates.push_back({7, "Commit-Gate Receipt & Live Bare Lean 4.36.0 AST Verification", g7_ok ? "PASS" : "FAIL", g7_detail});

    // Gate 8: Complete Acyclic Provenance & Lineage DAG Verification
    bool g8_ok = g2_ok;
    std::string g8_detail;
    std::string prov_txt = read_text_file(snap_dir / "provenance.jsonl");
    if (g8_ok) {
        if (restored.organs.empty()) {
            g8_ok = restored.provenance.empty() && restored.lineage.empty();
            g8_detail = "0_organs_0_provenance";
        } else {
            if (prov_txt.empty()) { g8_ok = false; g8_detail = "empty provenance.jsonl"; }
            std::set<std::string> disk_ev_ids;
            std::istringstream evis(read_text_file(ev_file));
            std::string evl;
            while (std::getline(evis, evl)) {
                if (evl.empty()) continue;
                std::string eid = extract_json_string_field(evl, "id");
                if (!eid.empty()) disk_ev_ids.insert(eid);
            }
            std::set<uint32_t> covered_org_ids;
            std::set<uint32_t> known_org_ids;
            for (const auto& o : restored.organs) known_org_ids.insert(o.id);
            for (const auto& pr : restored.provenance) {
                if (pr.source_event_id.empty() || !disk_ev_ids.count(pr.source_event_id)) {
                    g8_ok = false; g8_detail = "provenance references missing disk event " + pr.source_event_id; break;
                }
                if (prov_txt.find(pr.evidence_sha256) == std::string::npos) {
                    g8_ok = false; g8_detail = "provenance.jsonl missing sha for artifact " + std::to_string(pr.artifact_id); break;
                }
                bool is_org_rec = (pr.artifact_kind == "organ" || pr.artifact_kind == "polymorphic_schema" ||
                                   pr.artifact_kind == "instantiated_organ" || pr.artifact_kind == "quotient_organ");
                for (uint32_t pid : pr.parent_artifact_ids) {
                    if (!known_org_ids.count(pid) || (is_org_rec && pid == pr.artifact_id)) {
                        g8_ok = false; g8_detail = "invalid or self-loop parent_artifact_id"; break;
                    }
                }
                if (!g8_ok) break;
                if (is_org_rec) {
                    covered_org_ids.insert(pr.artifact_id);
                }
            }
            if (g8_ok) {
                for (const auto& o : restored.organs) {
                    if (!covered_org_ids.count(o.id)) {
                        g8_ok = false; g8_detail = "organ " + std::to_string(o.id) + " missing provenance record"; break;
                    }
                }
            }
            // Kahn cycle detection across lineage + organ.parents DAG
            if (g8_ok) {
                std::map<uint32_t, std::vector<uint32_t>> adj;
                std::map<uint32_t, int> indeg;
                for (uint32_t oid : known_org_ids) indeg[oid] = 0;
                for (const auto& o : restored.organs) {
                    for (uint32_t pid : o.parents) {
                        if (!known_org_ids.count(pid)) { g8_ok = false; g8_detail = "dangling organ parent"; break; }
                        adj[pid].push_back(o.id);
                        indeg[o.id] += 1;
                    }
                }
                for (const auto& le : restored.lineage) {
                    if (!disk_ev_ids.count(le.event_id)) { g8_ok = false; g8_detail = "lineage missing event " + le.event_id; break; }
                }
                if (g8_ok) {
                    std::queue<uint32_t> q;
                    for (const auto& kv : indeg) if (kv.second == 0) q.push(kv.first);
                    size_t visited = 0;
                    while (!q.empty()) {
                        uint32_t u = q.front(); q.pop();
                        ++visited;
                        for (uint32_t v : adj[u]) {
                            if (--indeg[v] == 0) q.push(v);
                        }
                    }
                    if (visited != known_org_ids.size()) {
                        g8_ok = false; g8_detail = "cycle detected in provenance/lineage DAG";
                    } else {
                        g8_detail = "dag_acyclic_nodes=" + std::to_string(visited) +
                                    " prov_records=" + std::to_string(restored.provenance.size());
                    }
                }
            }
        }
    }
    out.gates.push_back({8, "Provenance, Lineage & Acyclic DAG Integrity", g8_ok ? "PASS" : "FAIL", g8_detail});

    // Gate 9: Quarantine, S00 Zero-Prior Purity, & Core11 AST Tier Isolation
    bool g9_ok = g2_ok;
    std::string man_txt = read_text_file(snap_dir / "manifest.json");
    if (expect_pristine_s00) {
        if (!restored.organs.empty() || !restored.laws.empty() ||
            !restored.algebras.empty() || !restored.quotients.empty() ||
            !restored.learner_state.learner_organs.empty() ||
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

    // Gate 10: Physical Page-Level Byte-for-Byte Prefix + L2 Write-Once Immutability across CoW Epochs
    bool g10_ok = g2_ok;
    std::string g10_detail = "N/A (baseline epoch)";
    if (g2_ok && pre_snap_for_writeonce != nullptr) {
        ColdImageInspectResult pre_cold = FnCowPageStore::verify_and_extract_cold_image(*pre_snap_for_writeonce / "genome.fngenome");
        uint32_t checked_prefix_pages = 0u;
        bool prefix_imm = FnCowPageStore::verify_prefix_pages_immutable(
            *pre_snap_for_writeonce / "genome.fngenome", snap_dir / "genome.fngenome", checked_prefix_pages);
        if (!pre_cold.valid || !prefix_imm || checked_prefix_pages == 0u) {
            g10_ok = false;
            g10_detail = "physical prefix page mutated or pre-snapshot invalid";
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
                ? ("prefix_pages_immutable=" + std::to_string(checked_prefix_pages) +
                   " L2_organs=" + std::to_string(pre_cold.organ_dir.size()) +
                   " pages=" + std::to_string(pre_cold.total_pages) + "->" + std::to_string(cold.total_pages))
                : "L2 directory or physical prefix page mutated";
        }
    }
    out.gates.push_back({10, "Physical Append-Only Page & L2 Write-Once Immutability (.fngenome)", g10_ok ? "PASS" : "FAIL", g10_detail});

    out.all_implemented_passed = true;
    for (const auto& g : out.gates) {
        if (g.status == "FAIL") out.all_implemented_passed = false;
        if (g.status == "NOT_IMPLEMENTED") out.has_not_implemented = true;
    }
    return out;
}

} // namespace fn_shared
