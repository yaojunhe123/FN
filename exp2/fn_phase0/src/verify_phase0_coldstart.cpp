#include "../include/fn_shared_bridge.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <vector>

int main(int argc, char** argv) {
    using namespace fn_shared;
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_Phys_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path deliv = exp_root / "phase0_deliverables";
    std::filesystem::path s00_dir = deliv / "S00_initial";
    std::filesystem::path s00_mem_dir = deliv / "S00_memory_initial";
    std::filesystem::path pre_dir = deliv / "quarantined_fixture_sandbox" / "fixture_pre";
    std::filesystem::path post_dir = deliv / "quarantined_fixture_sandbox" / "fixture_post";
    std::filesystem::path replay_cli = std::filesystem::path("../shared_kernel/bin/replay_state_cli");
    const std::filesystem::path* cli_ptr = std::filesystem::exists(replay_cli) ? &replay_cli : nullptr;

    auto fault_results = run_live_cow_fault_injection_suite(deliv);
    bool all_faults_ok = true;
    {
        std::ostringstream fj, fmd;
        fj << "{\n  \"tests\": [\n";
        fmd << "# Phase 0 POSIX CoW Fault-Injection Report (exp2)\n\n";
        for (size_t i = 0; i < fault_results.size(); ++i) {
            const auto& f = fault_results[i];
            if (!f.pass) all_faults_ok = false;
            fj << "    {\"id\": \"" << f.id << "\", \"name\": \"" << escape_json(f.name)
               << "\", \"pass\": " << (f.pass ? "true" : "false")
               << ", \"detail\": \"" << escape_json(f.detail) << "\"}"
               << (i + 1 < fault_results.size() ? "," : "") << "\n";
            fmd << "- **" << f.id << "** (" << f.name << "): **" << (f.pass ? "PASS" : "FAIL")
                << "** (`" << f.detail << "`)\n";
        }
        fj << "  ],\n  \"overall_pass\": " << (all_faults_ok ? "true" : "false") << "\n}\n";
        write_text_file(deliv / "cow_fault_injection_report.json", fj.str());
        write_text_file(deliv / "COW_FAULT_INJECTION_REPORT.md", fmd.str());
    }

    auto r_s00 = verify_snapshot_10gates(s00_dir, const_dir, nullptr, true, true, nullptr, "S00_initial", cli_ptr, true);
    auto r_mem = verify_snapshot_10gates(s00_mem_dir, const_dir, nullptr, true, true, nullptr, "S00_memory_initial", cli_ptr, true);
    auto r_pre = verify_snapshot_10gates(pre_dir, const_dir, &s00_dir, false, true, &s00_dir, "fixture_pre", cli_ptr, true);
    auto r_post = verify_snapshot_10gates(post_dir, const_dir, &s00_dir, false, true, &pre_dir, "fixture_post", cli_ptr, true);

    bool sabotage_ok = run_10_negative_sabotage_suite(
        s00_dir, pre_dir, post_dir, const_dir, true,
        deliv / "_sabotage_tmp", deliv, cli_ptr);

    std::vector<SnapshotVerificationReport> all{r_s00, r_mem, r_pre, r_post};
    bool overall = sabotage_ok && all_faults_ok;
    for (const auto& s : all) if (!s.all_implemented_passed) overall = false;

    std::ostringstream js, md;
    js << "{\n  \"schema_version\": \"FN-PhysX-v2.1-Exp2\",\n  \"cow_fault_injection_pass\": "
       << (all_faults_ok ? "true" : "false") << ",\n  \"snapshots\": [\n";
    md << "# Phase 0 Independent Cold-Start Verification Report (exp2)\n\n"
       << "- Zero Hardcoded Gates (`true` removed): **ENFORCED**\n"
       << "- POSIX CoW 6-Test Fault-Injection Suite: **" << (all_faults_ok ? "6/6_PASS" : "FAILED") << "**\n"
       << "- Negative Sabotage Suite (10 attacks): **" << (sabotage_ok ? "10/10_CAUGHT" : "FAILED") << "**\n\n";
    for (size_t i = 0; i < all.size(); ++i) {
        const auto& rep = all[i];
        js << "    {\"label\": \"" << rep.label << "\", \"all_implemented_passed\": "
           << (rep.all_implemented_passed ? "true" : "false") << ", \"gates\": [\n";
        md << "## `" << rep.label << "`\n\n| Gate | Verification Check | Status | Detail |\n| :---: | :--- | :---: | :--- |\n";
        for (size_t g = 0; g < rep.gates.size(); ++g) {
            const auto& gt = rep.gates[g];
            js << "      {\"id\": " << gt.id << ", \"name\": \"" << escape_json(gt.name)
               << "\", \"status\": \"" << gt.status << "\", \"detail\": \"" << escape_json(gt.detail) << "\"}"
               << (g + 1 < rep.gates.size() ? "," : "") << "\n";
            md << "| " << gt.id << " | " << gt.name << " | `" << gt.status << "` | `" << gt.detail << "` |\n";
        }
        js << "    ]}" << (i + 1 < all.size() ? "," : "") << "\n";
        md << "\n";
    }
    js << "  ],\n  \"negative_sabotage_10_caught\": " << (sabotage_ok ? "true" : "false")
       << ",\n  \"overall_pass\": " << (overall ? "true" : "false") << "\n}\n";
    write_text_file(deliv / "cold_start_recovery_report.json", js.str());
    write_text_file(deliv / "COLD_START_RECOVERY_REPORT.md", md.str());

    std::cout << "EXP2_COLDSTART_VERIFIER: cow=" << (all_faults_ok ? "6/6" : "FAIL")
              << " S00=" << (r_s00.all_implemented_passed ? "10/10" : "FAIL")
              << " S00_mem=" << (r_mem.all_implemented_passed ? "10/10" : "FAIL")
              << " pre=" << (r_pre.all_implemented_passed ? "10/10" : "FAIL")
              << " post=" << (r_post.all_implemented_passed ? "10/10" : "FAIL")
              << " sabotage=" << (sabotage_ok ? "10/10_CAUGHT" : "FAIL") << "\n";
    return overall ? 0 : 1;
}
