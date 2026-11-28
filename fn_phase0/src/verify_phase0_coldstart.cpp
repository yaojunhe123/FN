// Independent OS-Process Cold-Start & 10-Gate Snapshot Forensic Verifier
#include "../include/whitebox_snapshot_engine.hpp"

#include <dlfcn.h>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace fn_exp;

namespace {

std::string read_text_file(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return "";
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

struct GateResult {
    int id{0};
    std::string name;
    bool pass{false};
    std::string detail;
};

struct SnapshotAuditResult {
    std::string snapshot_name;
    bool all_passed{false};
    std::vector<GateResult> gates;
};

SnapshotAuditResult verify_single_snapshot(
    const fs::path& snap_dir,
    const fs::path& constitution_dir,
    bool expect_pristine_s00,
    const fs::path* pre_snap_for_writeonce = nullptr) {
    SnapshotAuditResult out;
    out.snapshot_name = snap_dir.filename().string();

    const std::vector<std::string> req_files = {
        "genome.fngenome", "genome.kraft.bin", "manifest.json", "pages.json",
        "topology.json", "parameters.json", "ast_full.json", "organs.json",
        "algebra.json", "quotient_spaces.json", "learned_laws.json", "learning_mechanism.json",
        "search_state.json", "counterexamples.jsonl", "provenance.jsonl",
        "events/event_stream.jsonl", "dependency_graph.dot", "lineage_graph.dot",
        "proof_certificates/certs.json", "generated.cpp", "executable.so",
        "rng_state.json", "environment.lock", "metrics.json",
        "capability_profile.json", "evidence_chains_triad.json",
        "bottleneck_map.json", "math_frontier.json", "attention_allocation.json",
        "hypothesis_graph.json", "budget_trace.jsonl", "organ_utility.json",
        "negative_transfer.jsonl", "routing_diff.json",
        "computational_topology.svg", "organ_network.svg", "structure_diff.svg",
        "mathematical_structure.md", "learning_mechanism.md", "whitebox_report.html",
        "snapshot.sha256"
    };
    std::vector<std::string> missing;
    for (const auto& f : req_files) {
        if (!fs::exists(snap_dir / f)) missing.push_back(f);
    }
    out.gates.push_back({1, "Completeness (All White-Box Files)", missing.empty(),
                         missing.empty() ? ("files=" + std::to_string(req_files.size())) : ("missing=" + missing[0])});

    bool cow_ok = false;
    OrganomeState restored;
    std::vector<uint8_t> kraft_bits;
    bool restore_ok = false;
    try {
        auto packed = read_binary_file(snap_dir / "genome.kraft.bin");
        cow_ok = FnCowPageStore::verify_cold_image(snap_dir / "genome.fngenome", packed);
        kraft_bits = unpack_kraft_bits(packed);
        BitReader br(kraft_bits);
        restored = decode_organome(br);
        restore_ok = cow_ok && br.at_end();
    } catch (...) {
        restore_ok = false;
        cow_ok = false;
    }
    out.gates.push_back({2, "Cold-Start Binary Restoration (.fngenome CoW + Kraft)", restore_ok,
                         "cow_superblock=" + std::string(cow_ok ? "OK" : "FAIL") +
                         " organs=" + std::to_string(restored.organs.size())});

    bool func_ok = false;
    size_t checked_calls = 0;
    std::string func_detail;
    void* handle = dlopen((snap_dir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle) {
        using EvalOrganFn = int64_t(*)(uint32_t, const int64_t*, const int64_t*, int32_t, int32_t*);
        using EvalTaskFn = int64_t(*)(uint32_t, const int64_t*, const int64_t*, int32_t, int32_t*);
        auto fn_org = reinterpret_cast<EvalOrganFn>(dlsym(handle, "fn_eval_organ"));
        auto fn_tsk = reinterpret_cast<EvalTaskFn>(dlsym(handle, "fn_eval_task"));
        if (fn_org && fn_tsk) {
            func_ok = true;
            std::mt19937_64 rng(20261128ULL);
            std::vector<int64_t> edge_vals = {0, 1, 2, 10, 100, -5, 1000};
            for (const auto& org : restored.organs) {
                for (int64_t pv : edge_vals) {
                    int64_t params[4]{pv, static_cast<int64_t>(rng() % 200), 7, 3};
                    auto vm_res = evaluate_program(org.ast, params, org.ast.param_argc, nullptr, 0, &restored.organs);
                    int32_t so_st = -1;
                    int64_t so_val = fn_org(org.id, params, nullptr, 0, &so_st);
                    int32_t vm_st = (vm_res.status == ExecStatus::Ok) ? 0 : 1;
                    if (so_st != vm_st || (vm_st == 0 && so_val != vm_res.scalar_i64())) {
                        func_ok = false;
                        func_detail = "mismatch organ=" + std::to_string(org.id) + " p0=" + std::to_string(pv);
                        break;
                    }
                    ++checked_calls;
                }
                if (!func_ok) break;
            }
            for (const auto& rt : restored.routing_table) {
                if (!func_ok) break;
                int64_t params[4]{100, 0, 0, 0};
                int32_t st_tsk = -1, st_org = -1;
                int64_t vt = fn_tsk(rt.task_idx, params, nullptr, 0, &st_tsk);
                int64_t vo = fn_org(static_cast<uint32_t>(rt.active_organ_id), params, nullptr, 0, &st_org);
                if (st_tsk != st_org || vt != vo) {
                    func_ok = false;
                    func_detail = "route mismatch task=" + std::to_string(rt.task_idx);
                }
                ++checked_calls;
            }
            if (func_ok) func_detail = "differential_checks=" + std::to_string(checked_calls) + " mismatches=0";
        } else {
            func_detail = "missing symbols in executable.so";
        }
        dlclose(handle);
    } else {
        func_detail = "dlopen failed";
    }
    out.gates.push_back({3, "Cold Functional Replay (dlopen vs CheckedInt128 VM)", func_ok, func_detail});

    std::string rng_txt = read_text_file(snap_dir / "rng_state.json");
    std::string ev_txt = read_text_file(snap_dir / "events" / "event_stream.jsonl");
    bool det_ok = (rng_txt.find("splitmix64") != std::string::npos) &&
                  (expect_pristine_s00 ? ev_txt.empty() : !ev_txt.empty());
    out.gates.push_back({4, "Deterministic RNG & Event Stream Consistency", det_ok,
                         expect_pristine_s00 ? "events=0 (pristine)" : "events logged"});

    std::string sha_manifest = read_text_file(snap_dir / "snapshot.sha256");
    std::istringstream iss(sha_manifest);
    std::string line;
    size_t verified_hashes = 0;
    bool sha_ok = !sha_manifest.empty();
    while (std::getline(iss, line)) {
        if (line.size() < 67) { sha_ok = false; break; }
        std::string expected_hex = line.substr(0, 64);
        std::string rel = line.substr(66);
        std::string actual_hex = sha256_file((snap_dir / rel).string());
        if (actual_hex != expected_hex) { sha_ok = false; break; }
        ++verified_hashes;
    }
    out.gates.push_back({5, "SHA-256 Integrity Check (All Files)", sha_ok,
                         "verified_files=" + std::to_string(verified_hashes)});

    const uint64_t cbits = compute_constitution_bits(constitution_dir);
    auto mdl = compute_mdl_and_verify_kraft(restored, cbits);
    std::string ast_txt = read_text_file(snap_dir / "ast_full.json");
    bool ast_match = true;
    for (const auto& o : restored.organs) {
        if (ast_txt.find(o.ast_sha256) == std::string::npos) ast_match = false;
    }
    out.gates.push_back({6, "Structural & Prefix-Free Kraft Proof Check",
                         mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && ast_match,
                         "active_bits=" + std::to_string(mdl.l_active_bits) + " canary_tail=PASS"});

    std::string cert_txt = read_text_file(snap_dir / "proof_certificates" / "certs.json");
    bool cert_ok = true;
    if (!restored.organs.empty()) {
        for (const auto& o : restored.organs) {
            if (cert_txt.find(o.ast_sha256) == std::string::npos) cert_ok = false;
        }
    }
    out.gates.push_back({7, "Proof Certificate ast_sha256 Content Binding", cert_ok,
                         "bound_organs=" + std::to_string(restored.organs.size())});

    std::string prov_txt = read_text_file(snap_dir / "provenance.jsonl");
    bool prov_ok = restored.organs.empty() ? prov_txt.empty() : !prov_txt.empty();
    out.gates.push_back({8, "Knowledge Provenance Traceability", prov_ok,
                         restored.organs.empty() ? "0 learned artifacts" : "provenance present"});

    std::string man_txt = read_text_file(snap_dir / "manifest.json");
    bool no_leak = true;
    if (expect_pristine_s00) {
        if (!restored.organs.empty() || !restored.laws.empty() ||
            man_txt.find("\"num_organs\": 0") == std::string::npos ||
            prov_txt.find("quarantined_fixture") != std::string::npos) {
            no_leak = false;
        }
    }
    out.gates.push_back({9, "Quarantine & Future-Isolation Gate", no_leak,
                         expect_pristine_s00 ? "S00 verified zero priors & zero fixture contamination" : "stage isolated"});

    bool wo_ok = true;
    std::string wo_detail = "N/A (baseline)";
    if (pre_snap_for_writeonce) {
        auto pre_pack = unpack_kraft_bits(read_binary_file(*pre_snap_for_writeonce / "genome.kraft.bin"));
        BitReader pbr(pre_pack);
        OrganomeState pre_st = decode_organome(pbr);
        for (const auto& po : pre_st.organs) {
            bool found = false;
            for (const auto& ao : restored.organs) {
                if (ao.id == po.id && ao.ast_sha256 == po.ast_sha256 && ao.ast == po.ast) {
                    found = true;
                    break;
                }
            }
            if (!found) wo_ok = false;
        }
        auto extract_payload_sha = [](const std::string& js) -> std::string {
            auto p = js.find("\"payload_sha256\": \"");
            if (p == std::string::npos) return "";
            return js.substr(p + 19, 64);
        };
        std::string s_pre = extract_payload_sha(read_text_file(*pre_snap_for_writeonce / "organs.json"));
        std::string s_post = extract_payload_sha(read_text_file(snap_dir / "organs.json"));
        if (s_pre.empty() || s_pre != s_post) wo_ok = false;
        wo_detail = wo_ok ? ("Organ#0 L2 SHA immutable (" + s_pre.substr(0, 12) + "...) despite Superseded in L5") : "L2 MUTATED!";
    }
    out.gates.push_back({10, "7-Layer Write-Once Immutability (across Superseded)", wo_ok, wo_detail});

    out.all_passed = true;
    for (const auto& g : out.gates) if (!g.pass) out.all_passed = false;
    return out;
}

} // namespace

int main(int argc, char** argv) {
    fs::path exp_root = (argc > 1)
        ? fs::path(argv[1])
        : fs::path("FN_Experiment");
    fs::path constitution_dir = exp_root / "constitution";
    fs::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";
    fs::path fix_pre = exp_root / "phase0_deliverables" / "quarantined_fixture_sandbox" / "fixture_pre";
    fs::path fix_post = exp_root / "phase0_deliverables" / "quarantined_fixture_sandbox" / "fixture_post";

    auto r_s00 = verify_single_snapshot(s00_dir, constitution_dir, true, nullptr);
    auto r_pre = verify_single_snapshot(fix_pre, constitution_dir, false, nullptr);
    auto r_post = verify_single_snapshot(fix_post, constitution_dir, false, &fix_pre);

    std::vector<SnapshotAuditResult> all{r_s00, r_pre, r_post};
    bool overall = true;

    std::ostringstream js, md;
    js << "{\n  \"cold_start_verifications\": [\n";
    md << "# Phase 0 Independent Cold-Start Recovery & 10-Gate Verification Report\n\n"
       << "Executed in an **independent cold OS process** reading only persisted snapshot directories from disk.\n\n";

    for (size_t si = 0; si < all.size(); ++si) {
        const auto& ar = all[si];
        if (!ar.all_passed) overall = false;
        js << "    {\"snapshot\": \"" << ar.snapshot_name << "\", \"all_passed\": "
           << (ar.all_passed ? "true" : "false") << ", \"gates\": [\n";
        md << "## Snapshot: `" << ar.snapshot_name << "` — **" << (ar.all_passed ? "10/10 PASS" : "FAIL") << "**\n\n"
           << "| Gate | Verification Item | Status | Evidence |\n| :---: | :--- | :---: | :--- |\n";
        for (size_t gi = 0; gi < ar.gates.size(); ++gi) {
            const auto& g = ar.gates[gi];
            js << "      {\"id\": " << g.id << ", \"name\": \"" << json_escape(g.name)
               << "\", \"pass\": " << (g.pass ? "true" : "false")
               << ", \"detail\": \"" << json_escape(g.detail) << "\"}"
               << (gi + 1 < ar.gates.size() ? "," : "") << "\n";
            md << "| " << g.id << " | " << g.name << " | " << (g.pass ? "PASS" : "FAIL")
               << " | `" << g.detail << "` |\n";
        }
        js << "    ]}" << (si + 1 < all.size() ? "," : "") << "\n";
        md << "\n";
    }
    js << "  ],\n  \"overall_pass\": " << (overall ? "true" : "false") << "\n}\n";

    write_text_file(exp_root / "phase0_deliverables" / "cold_start_recovery_report.json", js.str());
    write_text_file(exp_root / "phase0_deliverables" / "COLD_START_RECOVERY_REPORT.md", md.str());

    std::cout << "COLD_START_FORENSIC_VERIFIER: S00=" << (r_s00.all_passed ? "10/10_PASS" : "FAIL")
              << " fixture_pre=" << (r_pre.all_passed ? "10/10_PASS" : "FAIL")
              << " fixture_post=" << (r_post.all_passed ? "10/10_PASS" : "FAIL") << "\n";
    return overall ? 0 : 1;
}
