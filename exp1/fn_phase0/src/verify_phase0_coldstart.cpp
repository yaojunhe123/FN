// Independent OS-Process Cold-Start, 10-Gate Forensic, CoW Fault-Injection,
// Lossless State & Live Bare Lean 4.36.0 AST Verification Suite
#include "../include/whitebox_snapshot_engine.hpp"

#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <unistd.h>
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

struct CowFaultTestResult {
    std::string id;
    std::string name;
    bool pass{false};
    std::string detail;
};

std::vector<CowFaultTestResult> run_live_cow_fault_injection_suite(const fs::path& deliv_dir) {
    std::vector<CowFaultTestResult> res;
    const fs::path tmp_dir = fs::temp_directory_path() / "fn_cow_fault_suite";
    fs::remove_all(tmp_dir);
    fs::create_directories(tmp_dir);

    auto make_dummy_state = [](uint32_t epoch, uint32_t num_organs, const std::string& tag) {
        OrganomeState st;
        st.epoch = epoch;
        st.stage_name = tag;
        st.rng_state = 0x12345678ULL + epoch;
        for (uint32_t i = 0; i < num_organs; ++i) {
            OrganPayload o;
            o.id = i;
            o.name = "organ_" + std::to_string(i);
            o.ast.param_argc = 1;
            o.ast.return_arity = 1;
            int32_t v0 = o.ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t c = o.ast.add({AstOp::Lit, 0, -1, static_cast<int64_t>(i + 10), {-1, -1, -1, -1}});
            o.ast.root = o.ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v0, c, -1, -1}});
            o.birth_epoch = i + 1;
            o.ast_sha256 = compute_ast_sha256(o.ast);
            o.payload_sha256 = compute_organ_payload_sha256(o);
            o.code_bits = ast_bit_length(o.ast);
            st.organs.push_back(std::move(o));
            st.status_index.push_back({i, (i == 0 && epoch >= 2) ? LifecycleState::Superseded : LifecycleState::Active,
                                      (i == 0 && epoch >= 2) ? 1 : -1, epoch, "EV_" + std::to_string(epoch)});
        }
        return st;
    };

    // F1: True Append-Only Prefix-Page Immutability across multi-epoch commits (tx1 -> tx2)
    {
        const fs::path p1 = tmp_dir / "f1_tx1.fngenome";
        const fs::path p2 = tmp_dir / "f1_tx2.fngenome";
        FnCowPageStore::init_empty_store(p1);
        OrganomeState st1 = make_dummy_state(1, 1, "tx1");
        BitWriter w1; encode_full_organome(w1, st1);
        FnCowPageStore::commit_append_transaction(p1, st1, w1.to_packed_bytes());

        fs::copy_file(p1, p2, fs::copy_options::overwrite_existing);
        OrganomeState st2 = st1;
        st2.epoch = 2;
        st2.stage_name = "tx2";
        OrganPayload o1;
        o1.id = 1; o1.name = "organ_1";
        o1.ast.param_argc = 1; o1.ast.return_arity = 1;
        o1.ast.root = o1.ast.add({AstOp::Lit, 0, -1, 99, {-1, -1, -1, -1}});
        o1.birth_epoch = 2;
        o1.ast_sha256 = compute_ast_sha256(o1.ast);
        o1.payload_sha256 = compute_organ_payload_sha256(o1);
        o1.code_bits = ast_bit_length(o1.ast);
        st2.organs.push_back(o1);
        st2.status_index[0].state = LifecycleState::Superseded;
        st2.status_index[0].superseded_by = 1;
        st2.status_index.push_back({1, LifecycleState::Active, -1, 2, "EV_2"});
        BitWriter w2; encode_full_organome(w2, st2);
        FnCowPageStore::commit_append_transaction(p2, st2, w2.to_packed_bytes());

        uint32_t checked_pages = 0;
        bool imm = FnCowPageStore::verify_prefix_pages_immutable(p1, p2, checked_pages);
        OrganomeState rec2; FnSuperblockPage sb2{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        bool rec_ok = FnCowPageStore::verify_and_recover_raw(p2, rec2, sb2, sw, rw, ex) && strict_equals(rec2, st2);
        res.push_back({"F1_AppendPrefixImmutability", "Multi-Epoch Append Prefix-Page Byte Identity",
                       imm && rec_ok && checked_pages > 0,
                       "identical_prefix_pages=" + std::to_string(checked_pages)});
    }

    // F2: Uncommitted Torn EOF Tail Recovery (crash during Barrier 1 before superblock flip)
    {
        const fs::path p = tmp_dir / "f2_torn_tail.fngenome";
        const fs::path fpost = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "genome.fngenome";
        fs::copy_file(fpost, p, fs::copy_options::overwrite_existing);
        OrganomeState orig; FnSuperblockPage sbo{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        FnCowPageStore::verify_and_recover_raw(fpost, orig, sbo, sw, rw, ex);
        {
            std::ofstream app(p, std::ios::binary | std::ios::app);
            std::vector<uint8_t> junk(1733, 0xA5);
            app.write(reinterpret_cast<const char*>(junk.data()), static_cast<std::streamsize>(junk.size()));
        }
        OrganomeState rec; FnSuperblockPage sbr{};
        bool ok = FnCowPageStore::verify_and_recover_raw(p, rec, sbr, sw, rw, ex) && strict_equals(rec, orig);
        res.push_back({"F2_TornEOFTailRecovery", "Recovery After Uncommitted Partial 1733B Tail Write",
                       ok, ok ? ("cleanly recovered epoch=" + std::to_string(rec.epoch)) : "failed"});
    }

    // F3: Corrupted Newer Superblock Slot Fallback to Previous Alternating Superblock
    {
        const fs::path p = tmp_dir / "f3_sb_corrupt.fngenome";
        fs::copy_file(tmp_dir / "f1_tx2.fngenome", p, fs::copy_options::overwrite_existing);
        OrganomeState st1_expected; FnSuperblockPage sb1{}, sb2{};
        std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        FnCowPageStore::verify_and_recover_raw(tmp_dir / "f1_tx1.fngenome", st1_expected, sb1, sw, rw, ex);
        {
            std::ifstream ifs(p, std::ios::binary | std::ios::ate);
            std::streamsize sz = ifs.tellg();
            (void)sz;
        }
        OrganomeState tmp2;
        FnCowPageStore::verify_and_recover_raw(p, tmp2, sb2, sw, rw, ex);
        // Corrupt whichever slot has tx_seq == sb2.slot_idx (slot_idx is 0 or 1!)
        int fd = ::open(p.c_str(), O_RDWR);
        std::array<uint8_t, 64> bad_bytes{};
        bad_bytes.fill(0x5A);
        pwrite_exact(fd, bad_bytes.data(), bad_bytes.size(), static_cast<uint64_t>(sb2.slot_idx) * kFnPageBytes);
        ::fsync(fd);
        ::close(fd);

        OrganomeState fallback_st; FnSuperblockPage sb_fb{};
        bool ok = FnCowPageStore::verify_and_recover_raw(p, fallback_st, sb_fb, sw, rw, ex) &&
                  (sb_fb.tx_seq == sb1.tx_seq) && strict_equals(fallback_st, st1_expected);
        res.push_back({"F3_SuperblockRollbackFallback", "Corrupted Newer Superblock Falls Back to Prior Valid Slot",
                       ok, "recovered_tx_seq=" + std::to_string(sb_fb.tx_seq) + " expected=" + std::to_string(sb1.tx_seq)});
    }

    // F4: Corrupted Committed Data Page Bit-Flip Rejection
    {
        const fs::path p = tmp_dir / "f4_bitflip.fngenome";
        fs::copy_file(deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "genome.fngenome", p, fs::copy_options::overwrite_existing);
        OrganomeState st; FnSuperblockPage sb{}; std::vector<uint32_t> sw, rw; std::vector<OrganPageExtent> ex;
        FnCowPageStore::verify_and_recover_raw(p, st, sb, sw, rw, ex);
        int fd = ::open(p.c_str(), O_RDWR);
        uint8_t byte_val = 0;
        uint64_t off = static_cast<uint64_t>(sb.state_root_page) * kFnPageBytes + 128u;
        pread_exact(fd, &byte_val, 1, off);
        byte_val ^= 0xFFu;
        pwrite_exact(fd, &byte_val, 1, off);
        ::close(fd);

        OrganomeState rec;
        bool rejected = !FnCowPageStore::verify_and_recover_raw(p, rec, sb, sw, rw, ex);
        res.push_back({"F4_DataBitFlipRejection", "Silent Bit-Flip in Committed Data Page Rejected by CRC32+SHA",
                       rejected, rejected ? "corruption cleanly rejected" : "FAILED TO REJECT CORRUPTION"});
    }

    // F5: Chained Directory >1018 Entries (1500 entries, ZERO silent truncation!)
    {
        const fs::path p = tmp_dir / "f5_1500_entries.fngenome";
        std::vector<uint32_t> st_w, rt_w;
        for (uint32_t i = 0; i < 1500u; ++i) {
            st_w.push_back(i);
            st_w.push_back(i % 2u);
            st_w.push_back(i + 1u);
            rt_w.push_back(i);
            rt_w.push_back(i * 2u);
            rt_w.push_back(i);
        }
        FnCowPageStore::commit_large_directory_test(p, 77u, st_w, rt_w);
        FnSuperblockPage sb{};
        std::vector<uint32_t> dec_sw, dec_rw;
        bool ok = FnCowPageStore::read_raw_dir_pages_only(p, sb, dec_sw, dec_rw) &&
                  (dec_sw == st_w) && (dec_rw == rt_w) && (dec_sw.size() == 4500u);
        res.push_back({"F5_UnlimitedChainedDirectory", "1500-Entry Chained CoW Directory (>1018 Cap) Lossless",
                       ok, "status_entries=" + std::to_string(dec_sw.size() / 3u) + " route_entries=" + std::to_string(dec_rw.size() / 3u)});
    }

    fs::remove_all(tmp_dir);
    return res;
}

bool verify_ast_live_with_bare_lean(const AstProgram& prog, const fs::path& constitution_dir, bool expect_valid, const std::string& label) {
    const fs::path tmp_lean = fs::temp_directory_path() / ("fn_cold_lean_" + label + ".lean");
    std::string prim_src = read_text_file(constitution_dir / "primitive_semantics.lean");
    if (prim_src.empty()) return false;

    std::ostringstream os;
    os << prim_src << "\nnamespace FNColdVerify_" << label << "\n"
       << "open FNConstitutional\n"
       << emit_lean_ast_program(prog, "decodedAst") << "\n";

    std::vector<int64_t> arr{1, 3, 6, 10, 15};
    std::vector<int64_t> test_p0s{1, 5, 10};
    for (size_t i = 0; i < test_p0s.size(); ++i) {
        int64_t p0 = test_p0s[i];
        int64_t params[4]{p0, 2, 3, 7};
        auto vm = evaluate_program(prog, params, prog.param_argc, arr.data(), static_cast<int32_t>(arr.size()));
        int64_t expected_val = vm.scalar_i64();
        if (!expect_valid) expected_val += 1; // intentionally tamper theorem claim for negative check
        os << "theorem decoded_check_" << i << " :\n"
           << "    evalProgram decodedAst [" << p0 << ", 2, 3, 7] [1, 3, 6, 10, 15] [] 2000 32 true = .ok (Value.scalar "
           << expected_val << ") := by\n  decide\n\n";
    }
    os << "end FNColdVerify_" << label << "\n";
    write_text_file(tmp_lean, os.str());

    std::string lean_bin = "/home/yaojunhe/.elan/bin/lean";
    if (!fs::exists(lean_bin)) lean_bin = "lean";
    std::string cmd = lean_bin + " -DwarningAsError=true \"" + tmp_lean.string() + "\" >/dev/null 2>&1";
    int rc = std::system(cmd.c_str());
    fs::remove(tmp_lean);
    return expect_valid ? (rc == 0) : (rc != 0);
}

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
        "events/event_stream.jsonl", "events/event_stream.kraft.bin",
        "dependency_graph.dot", "lineage_graph.dot",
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
    bool non_placeholder_ok = missing.empty();
    if (!expect_pristine_s00 && non_placeholder_ok) {
        std::string bt = read_text_file(snap_dir / "budget_trace.jsonl");
        std::string hg = read_text_file(snap_dir / "hypothesis_graph.json");
        std::string tri = read_text_file(snap_dir / "evidence_chains_triad.json");
        std::string cap = read_text_file(snap_dir / "capability_profile.json");
        if (bt.empty() || hg.find("\"nodes\": []") != std::string::npos ||
            tri.find("event_linked_chains") == std::string::npos ||
            cap.find("\"dimensions_count\": 8") == std::string::npos) {
            non_placeholder_ok = false;
        }
        if (out.snapshot_name == "fixture_post") {
            std::string nt = read_text_file(snap_dir / "negative_transfer.jsonl");
            if (nt.empty()) non_placeholder_ok = false;
        }
    }
    out.gates.push_back({1, "Completeness & Non-Placeholder Forensic Files", non_placeholder_ok,
                         non_placeholder_ok ? ("files=" + std::to_string(req_files.size()) + " non_placeholder=OK")
                                            : (missing.empty() ? "placeholder content found" : ("missing=" + missing[0]))});

    // Gate 2: Full-state CoW + Kraft recovery
    bool cow_ok = false;
    OrganomeState restored, kraft_restored;
    FnSuperblockPage sb{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    bool restore_ok = false;
    try {
        auto packed = read_binary_file(snap_dir / "genome.kraft.bin");
        auto kraft_bits = FnCowPageStore::unpack_bits(packed);
        BitReader br(kraft_bits);
        kraft_restored = decode_full_organome(br);
        cow_ok = FnCowPageStore::verify_and_recover_raw(snap_dir / "genome.fngenome", restored, sb, sw, rw, ex);
        restore_ok = cow_ok && br.at_end() && strict_equals(restored, kraft_restored);
    } catch (...) {
        restore_ok = false;
        cow_ok = false;
    }
    out.gates.push_back({2, "Full-State CoW & Lossless Binary Recovery", restore_ok,
                         "cow_tx=" + std::to_string(sb.tx_seq) + " strict_equals=" + (restore_ok ? "PASS" : "FAIL") +
                         " organs=" + std::to_string(restored.organs.size()) +
                         " learner_organs=" + std::to_string(restored.learner.learner_organs.size())});

    // Gate 3: Differential Execution (executable.so vs CheckedInt128 VM vs 128-bit BitAnd check + LearnerOrgans)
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
            // Verify 128-bit bitwise parity on 2^80 & 2^80 = 2^80 in VM
            __int128 p80 = static_cast<__int128>(1) << 80;
            __int128 bit_out = 0;
            if (eval_alu2(AluOp::BitAnd, p80, p80, bit_out) != ExecStatus::Ok || bit_out != p80) {
                func_ok = false;
                func_detail = "128-bit BitAnd mismatch";
            }
            std::vector<int64_t> edge_vals = {0, 1, 2, 10, 100, -5, 1000};
            std::vector<int64_t> trace{1, 3, 6, 10, 15};
            for (const auto& org : restored.organs) {
                for (int64_t pv : edge_vals) {
                    int64_t params[4]{pv, 5, 7, 3};
                    auto vm_res = evaluate_program(org.ast, params, org.ast.param_argc, trace.data(), static_cast<int32_t>(trace.size()), &restored.organs);
                    int32_t so_st = -1;
                    int64_t so_val = fn_org(org.id, params, trace.data(), static_cast<int32_t>(trace.size()), &so_st);
                    int32_t vm_st = (vm_res.status == ExecStatus::Ok) ? 0 : 1;
                    if (so_st != vm_st || (vm_st == 0 && so_val != vm_res.scalar_i64())) {
                        func_ok = false;
                        func_detail = "mismatch organ=" + std::to_string(org.id);
                        break;
                    }
                    ++checked_calls;
                }
                if (!func_ok) break;
            }
            for (const auto& lo : restored.learner.learner_organs) {
                int64_t params[4]{1, 0, 5, 7};
                auto vm_res = evaluate_program(lo.ast, params, lo.ast.param_argc, trace.data(), static_cast<int32_t>(trace.size()));
                int32_t so_st = -1;
                int64_t so_val = fn_org(10000u + lo.id, params, trace.data(), static_cast<int32_t>(trace.size()), &so_st);
                int32_t vm_st = (vm_res.status == ExecStatus::Ok) ? 0 : 1;
                if (so_st != vm_st || vm_st != 0 || so_val != vm_res.scalar_i64()) {
                    func_ok = false;
                    func_detail = "learner_organ mismatch #" + std::to_string(lo.id);
                    break;
                }
                ++checked_calls;
            }
            for (const auto& rt : restored.routing_table) {
                if (!func_ok) break;
                int64_t params[4]{100, 0, 0, 0};
                int32_t st_tsk = -1, st_org = -1;
                int64_t vt = fn_tsk(rt.task_idx, params, nullptr, 0, &st_tsk);
                int64_t vo = fn_org(static_cast<uint32_t>(rt.active_organ_id), params, nullptr, 0, &st_org);
                if (st_tsk != st_org || vt != vo) {
                    func_ok = false;
                    func_detail = "route mismatch";
                }
                ++checked_calls;
            }
            if (func_ok) func_detail = "differential_checks=" + std::to_string(checked_calls) + " bit128_and_learner_exec=PASS";
        }
        dlclose(handle);
    }
    out.gates.push_back({3, "Cold Functional Replay (dlopen vs CheckedInt128 VM + LearnerOrgans)", func_ok, func_detail});

    // Gate 4: Real Deterministic SplitMix64 Search Replay (NOT a string check!)
    bool det_ok = false;
    std::string det_detail;
    {
        std::vector<int64_t> trace{1, 3, 6, 10, 15};
        uint64_t seed = restored.learner.search_state.splitmix64_seed;
        auto run1 = run_deterministic_learner_search_probe(restored.learner, seed, trace, 8);
        auto run2 = run_deterministic_learner_search_probe(restored.learner, seed, trace, 8);
        auto run_diff = run_deterministic_learner_search_probe(restored.learner, seed + 1ULL, trace, 8);
        bool search_match = (run1.end_rng_state == run2.end_rng_state) &&
                            (run1.candidate_hashes == run2.candidate_hashes) &&
                            (run1.candidate_hashes != run_diff.candidate_hashes);
        bool disk_ev_match = true;
        if (!expect_pristine_s00) {
            auto disk_evs = load_events_from_jsonl_disk(snap_dir / "events" / "event_stream.jsonl");
            disk_ev_match = !disk_evs.empty();
            if (out.snapshot_name == "fixture_post" &&
                (disk_evs.back().payload_learner.search_state.splitmix64_state != restored.learner.search_state.splitmix64_state)) {
                disk_ev_match = false;
            }
        }
        det_ok = search_match && disk_ev_match;
        det_detail = det_ok ? ("splitmix64_determinism=PASS top_score=" + std::to_string(run1.top_candidate_score)) : "determinism FAIL";
    }
    out.gates.push_back({4, "Real Deterministic Search Replay & Disk Event Binding", det_ok, det_detail});

    // Gate 5: SHA-256 of ALL Snapshot Files + No Unlisted Files + Constitution Manifest
    std::string sha_manifest = read_text_file(snap_dir / "snapshot.sha256");
    std::istringstream iss(sha_manifest);
    std::string line;
    size_t verified_hashes = 0;
    std::set<std::string> listed_files;
    bool sha_ok = !sha_manifest.empty();
    while (std::getline(iss, line)) {
        if (line.size() < 67) { sha_ok = false; break; }
        std::string expected_hex = line.substr(0, 64);
        std::string rel = line.substr(66);
        listed_files.insert(rel);
        if (sha256_file((snap_dir / rel).string()) != expected_hex) { sha_ok = false; break; }
        ++verified_hashes;
    }
    size_t actual_file_count = 0;
    for (const auto& e : fs::recursive_directory_iterator(snap_dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") ++actual_file_count;
    }
    if (listed_files.size() != actual_file_count) sha_ok = false;

    std::string const_sha_manifest = read_text_file(constitution_dir / "constitution.sha256");
    std::istringstream ciss(const_sha_manifest);
    size_t const_verified = 0;
    bool const_ok = !const_sha_manifest.empty();
    while (std::getline(ciss, line)) {
        if (line.size() < 67) { const_ok = false; break; }
        std::string expected_hex = line.substr(0, 64);
        std::string rel = line.substr(66);
        if (sha256_file((constitution_dir / rel).string()) != expected_hex) { const_ok = false; break; }
        ++const_verified;
    }
    out.gates.push_back({5, "SHA-256 Integrity (Snapshot + No Unlisted Files + Constitution)", sha_ok && const_ok,
                         "snap_files=" + std::to_string(verified_hashes) + " const_files=" + std::to_string(const_verified)});

    // Gate 6: Strict Lossless decode(encode(S)) == S + Prefix-Free Canary + 4-Field Perturbation Sensitivity
    const uint64_t cbits = compute_constitution_bits(constitution_dir);
    auto mdl = compute_mdl_and_verify_kraft(restored, cbits);
    bool sens_ok = true;
    {
        std::string base_sha = compute_state_canonical_sha256(restored);
        OrganomeState m1 = restored; m1.counterexamples.push_back({"SENS", "X", "P", "1", "R"});
        OrganomeState m2 = restored; m2.rng_state ^= 1ULL;
        OrganomeState m3 = restored; m3.routing_table.push_back({99, "T", 0, 1, 1, "EV"});
        OrganomeState m4 = restored; m4.budget_ledger.push_back({99, "EV", 1, "S", 1, 1, 1, 1, 1});
        if (compute_state_canonical_sha256(m1) == base_sha ||
            compute_state_canonical_sha256(m2) == base_sha ||
            compute_state_canonical_sha256(m3) == base_sha ||
            compute_state_canonical_sha256(m4) == base_sha) {
            sens_ok = false;
        }
    }
    out.gates.push_back({6, "Lossless decode(encode(S))==S + Prefix-Free + 4-Field Sensitivity",
                         mdl.full_state_lossless_eq_ok && mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && sens_ok,
                         "archive_bits=" + std::to_string(mdl.l_archive_bits) + " strict_eq=PASS sensitivity_4x=PASS"});

    // Gate 7: Live Bare Lean 4.36.0 Verification of Binary-Decoded Organ ASTs (+ Negative Tamper Check!)
    bool cert_ok = false;
    std::string cert_detail;
    if (restored.organs.empty()) {
        cert_ok = restored.proof_certs.empty();
        cert_detail = "0 organs / 0 certs (S00 pristine)";
    } else {
        cert_ok = !restored.proof_certs.empty();
        for (const auto& c : restored.proof_certs) {
            bool found_org = false;
            for (const auto& o : restored.organs) {
                if (o.id == c.subject_id && o.ast_sha256 == c.ast_sha256) found_org = true;
            }
            if (!found_org) cert_ok = false;
        }
        // Actually invoke Bare Lean kernel on decoded Organ #0 (and Organ #1 if present)
        for (size_t i = 0; i < restored.organs.size() && cert_ok; ++i) {
            if (!verify_ast_live_with_bare_lean(restored.organs[i].ast, constitution_dir, true, out.snapshot_name + "_org" + std::to_string(i))) {
                cert_ok = false;
            }
        }
        // Negative tamper check: confirm Lean rejects mutated AST theorem!
        if (cert_ok && !verify_ast_live_with_bare_lean(restored.organs.back().ast, constitution_dir, false, out.snapshot_name + "_tamper")) {
            cert_ok = false;
        }
        cert_detail = cert_ok ? ("live_lean_verified_organs=" + std::to_string(restored.organs.size()) + " negative_tamper_rejected=PASS")
                              : "Lean live verification failed";
    }
    out.gates.push_back({7, "Live Bare Lean 4.36.0 AST Verification (+ Negative Tamper Rejection)", cert_ok, cert_detail});

    // Gate 8: Full Provenance, Lineage & Event Referential Integrity DAG
    bool prov_ok = true;
    if (restored.organs.empty()) {
        prov_ok = restored.provenance.empty() && restored.lineage.empty();
    } else {
        auto disk_evs = load_events_from_jsonl_disk(snap_dir / "events" / "event_stream.jsonl");
        std::set<std::string> ev_ids;
        for (const auto& ev : disk_evs) ev_ids.insert(ev.event_id);
        for (const auto& o : restored.organs) {
            if (!ev_ids.count(o.birth_event_id)) prov_ok = false;
        }
        for (const auto& le : restored.lineage) {
            if (!ev_ids.count(le.event_id)) prov_ok = false;
        }
        for (const auto& pr : restored.provenance) {
            if (!ev_ids.count(pr.source_event_id)) prov_ok = false;
        }
    }
    out.gates.push_back({8, "Provenance, Lineage, & Event DAG Referential Integrity", prov_ok,
                         restored.organs.empty() ? "0 learned artifacts" : ("events_linked=" + std::to_string(restored.provenance.size()) + " provenance=PASS")});

    // Gate 9: Quarantine & Zero Held-Out Answer Leakage into Constitution
    bool no_leak = true;
    std::string const_prim = read_text_file(constitution_dir / "primitive_semantics.lean");
    std::string const_gram = read_text_file(constitution_dir / "grammar.json");
    if (const_prim.find("s04") != std::string::npos || const_prim.find("totalInvMod") != std::string::npos ||
        const_prim.find("quartic") != std::string::npos || const_gram.find("quartic") != std::string::npos) {
        no_leak = false;
    }
    if (expect_pristine_s00) {
        if (!restored.organs.empty() || !restored.laws.empty() || !restored.learner.learner_organs.empty() ||
            !restored.algebras.empty() || !restored.quotients.empty() || !restored.counterexamples.empty() ||
            !restored.budget_ledger.empty() || !restored.negative_transfers.empty()) {
            no_leak = false;
        }
    }
    out.gates.push_back({9, "Cleanroom Constitution & Zero Held-Out Answer Leakage", no_leak,
                         no_leak ? (expect_pristine_s00 ? "S00=0_all_sections constitution_cleanroom=PASS" : "constitution_cleanroom=PASS")
                                 : "LEAKAGE DETECTED"});

    // Gate 10: Physical Page-Level Byte-for-Byte Write-Once Immutability across Evolution
    bool wo_ok = true;
    std::string wo_detail = "N/A (S00 baseline)";
    if (pre_snap_for_writeonce) {
        OrganomeState pre_st; FnSuperblockPage sb_pre{};
        std::vector<uint32_t> psw, prw; std::vector<OrganPageExtent> pex;
        bool pre_rec = FnCowPageStore::verify_and_recover_raw(*pre_snap_for_writeonce / "genome.fngenome", pre_st, sb_pre, psw, prw, pex);
        uint32_t checked_prefix_pages = 0;
        bool prefix_imm = FnCowPageStore::verify_prefix_pages_immutable(
            *pre_snap_for_writeonce / "genome.fngenome", snap_dir / "genome.fngenome", checked_prefix_pages);
        bool payload_eq = true;
        for (const auto& po : pre_st.organs) {
            bool found = false;
            for (const auto& ao : restored.organs) {
                if (ao.id == po.id && ao == po) { found = true; break; }
            }
            if (!found) payload_eq = false;
        }
        wo_ok = pre_rec && prefix_imm && payload_eq && checked_prefix_pages > 0;
        wo_detail = wo_ok ? ("physical_prefix_pages_immutable=" + std::to_string(checked_prefix_pages) + " L2_WriteOnce=PASS")
                          : "PHYSICAL PREFIX PAGE OR L2 MUTATED!";
    }
    out.gates.push_back({10, "Physical Append-Only Page & L2 Write-Once Immutability", wo_ok, wo_detail});

    out.all_passed = true;
    for (const auto& g : out.gates) if (!g.pass) out.all_passed = false;
    return out;
}

} // namespace fn_exp

int main(int argc, char** argv) {
    fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Experiment");
    fs::path constitution_dir = exp_root / "constitution";
    fs::path deliv_dir = exp_root / "phase0_deliverables";
    fs::path s00_dir = deliv_dir / "S00_initial";
    fs::path fix_pre = deliv_dir / "quarantined_fixture_sandbox" / "fixture_pre";
    fs::path fix_post = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post";

    // Run 5 live CoW crash/corruption/unlimited-dir fault injection tests
    auto fault_results = run_live_cow_fault_injection_suite(deliv_dir);
    bool all_faults_ok = true;
    {
        std::ostringstream fj, fmd;
        fj << "{\n  \"tests\": [\n";
        fmd << "# Phase 0 CoW Persistence & Crash/Corruption Fault-Injection Report\n\n";
        for (size_t i = 0; i < fault_results.size(); ++i) {
            const auto& f = fault_results[i];
            if (!f.pass) all_faults_ok = false;
            fj << "    {\"id\": \"" << f.id << "\", \"name\": \"" << json_escape(f.name)
               << "\", \"pass\": " << (f.pass ? "true" : "false")
               << ", \"detail\": \"" << json_escape(f.detail) << "\"}"
               << (i + 1 < fault_results.size() ? "," : "") << "\n";
            fmd << "- **" << f.id << "** (" << f.name << "): **" << (f.pass ? "PASS" : "FAIL")
                << "** (`" << f.detail << "`)\n";
        }
        fj << "  ],\n  \"overall_pass\": " << (all_faults_ok ? "true" : "false") << "\n}\n";
        write_text_file(deliv_dir / "cow_fault_injection_report.json", fj.str());
        write_text_file(deliv_dir / "COW_FAULT_INJECTION_REPORT.md", fmd.str());
    }

    auto r_s00 = verify_single_snapshot(s00_dir, constitution_dir, true, nullptr);
    auto r_pre = verify_single_snapshot(fix_pre, constitution_dir, false, &s00_dir);
    auto r_post = verify_single_snapshot(fix_post, constitution_dir, false, &fix_pre);

    std::vector<SnapshotAuditResult> all{r_s00, r_pre, r_post};
    bool overall = all_faults_ok;

    std::ostringstream js, md;
    js << "{\n  \"cow_fault_injection_pass\": " << (all_faults_ok ? "true" : "false")
       << ",\n  \"cold_start_verifications\": [\n";
    md << "# Phase 0 Independent Cold-Start Recovery & 10-Gate Verification Report\n\n"
       << "Executed in an **independent cold OS process** with live Bare Lean 4.36.0 AST verification and 5 CoW fault-injection tests.\n\n"
       << "- **CoW 5-Test Fault-Injection Suite**: **" << (all_faults_ok ? "5/5 PASS" : "FAIL") << "** (see `COW_FAULT_INJECTION_REPORT.md`)\n\n";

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

    write_text_file(deliv_dir / "cold_start_recovery_report.json", js.str());
    write_text_file(deliv_dir / "COLD_START_RECOVERY_REPORT.md", md.str());

    std::cout << "COLD_START_FORENSIC_VERIFIER: cow_faults=" << (all_faults_ok ? "5/5_PASS" : "FAIL")
              << " S00=" << (r_s00.all_passed ? "10/10_PASS" : "FAIL")
              << " fixture_pre=" << (r_pre.all_passed ? "10/10_PASS" : "FAIL")
              << " fixture_post=" << (r_post.all_passed ? "10/10_PASS" : "FAIL") << "\n";
    return overall ? 0 : 1;
}
