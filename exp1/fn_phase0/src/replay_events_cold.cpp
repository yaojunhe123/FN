// Independent Cold-Start Disk-Only Event Replay Verifier (ZERO in-memory event reuse)
#include "../include/event_log_and_replay.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace fn_exp;

int main(int argc, char** argv) {
    const std::filesystem::path exp_root = (argc > 1)
        ? std::filesystem::path(argv[1])
        : std::filesystem::path("FN_Experiment");
    const auto deliv_dir = exp_root / "phase0_deliverables";
    const auto s00_img = deliv_dir / "S00_initial" / "genome.fngenome";
    const auto fix_pre_img = deliv_dir / "quarantined_fixture_sandbox" / "fixture_pre" / "genome.fngenome";
    const auto fix_post_img = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "genome.fngenome";
    const auto jsonl_path = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "events" / "event_stream.jsonl";
    const auto bin_path = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "events" / "event_stream.kraft.bin";

    OrganomeState s00_disk, pre_disk, post_disk;
    FnSuperblockPage sb0{}, sb_pre{}, sb_post{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;

    if (!FnCowPageStore::verify_and_recover_raw(s00_img, s00_disk, sb0, sw, rw, ex) ||
        !FnCowPageStore::verify_and_recover_raw(fix_pre_img, pre_disk, sb_pre, sw, rw, ex) ||
        !FnCowPageStore::verify_and_recover_raw(fix_post_img, post_disk, sb_post, sw, rw, ex)) {
        std::cerr << "[FAIL] Failed cold recovery of .fngenome images from disk!\n";
        return 1;
    }

    auto disk_events = load_events_from_jsonl_disk(jsonl_path);
    auto bin_events = load_events_from_kraft_bin_disk(bin_path);
    if (disk_events.size() != bin_events.size() || disk_events.empty()) {
        std::cerr << "[FAIL] Event stream count mismatch between JSONL and Kraft binary!\n";
        return 1;
    }

    // Cross-verify exact bit-level equality between JSONL payloads and .kraft.bin records
    for (size_t i = 0; i < disk_events.size(); ++i) {
        BitWriter w1, w2;
        encode_evolution_event(w1, disk_events[i]);
        encode_evolution_event(w2, bin_events[i]);
        if (w1.bits() != w2.bits()) {
            std::cerr << "[FAIL] Event #" << i << " mismatch between JSONL hex payload and event_stream.kraft.bin\n";
            return 1;
        }
    }

    OrganomeState cur = s00_disk;
    TrustedProofRegistry cold_registry;
    const auto repo_exp1 = exp_root.parent_path().empty() ? std::filesystem::current_path() : exp_root.parent_path();
    const auto constitution_dir = exp_root / "constitution";
    const auto certs_dir = deliv_dir / "quarantined_fixture_sandbox" / "fixture_post" / "proof_certificates";

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Could not load held_out_referee/task_domain_specs.json: " << spec_err << "\n";
        return 1;
    }
    spec_reg.for_stage("fixture_pre").sync_to_proof_registry(cold_registry);

    std::vector<EventReplayCheck> checks;
    bool intermediate_pre_match = false;
    for (const auto& ev : disk_events) {
        if (ev.stage_name == "fixture_post") {
            spec_reg.for_stage("fixture_post").sync_to_proof_registry(cold_registry, true);
        }
        std::string pre_hash = compute_state_canonical_sha256(cur);
        bool pre_ok = (pre_hash == ev.prev_state_sha256);
        if (ev.type == EvolutionEventType::ProofAccepted) {
            const OrganPayload* target_org = nullptr;
            for (const auto& o : cur.organs) {
                if (o.id == ev.payload_cert.subject_id) { target_org = &o; break; }
            }
            std::filesystem::path pfile = certs_dir / (ev.payload_cert.cert_id + ".lean");
            std::ifstream pifs(pfile, std::ios::binary);
            if (!target_org || !pifs) {
                std::cerr << "[FAIL] Missing target organ or proof file " << pfile << " for " << ev.event_id << "\n";
                return 1;
            }
            std::ostringstream pss;
            pss << pifs.rdbuf();
            CanonicalCertBinding bind;
            if (!parse_canonical_cert_domain_guard(ev.payload_cert.domain_guard, bind) ||
                bind.resource_tick_bound != ev.payload_cert.resource_tick_bound) {
                std::cerr << "[FAIL] Unparseable canonical domain_guard in event " << ev.event_id << "\n";
                return 1;
            }
            ProofSubmissionRequest req;
            req.cert_id = ev.payload_cert.cert_id;
            req.subject_type = ev.payload_cert.subject_type;
            req.subject_id = ev.payload_cert.subject_id;
            req.task_spec_id = bind.task_spec_id;
            req.proved_domain_lo = bind.domain_lo;
            req.proved_domain_hi = bind.domain_hi;
            req.resource_tick_bound = ev.payload_cert.resource_tick_bound;
            req.lean_theorem = ev.payload_cert.lean_theorem;
            req.lean_proof_script = pss.str();
            req.issued_epoch = ev.payload_cert.issued_epoch;

            ProofCertRecord issued;
            std::string err;
            if (!TrustedProofAuthority::verify_and_issue(
                    req, *target_org, cur.organs, constitution_dir, spec_reg, cold_registry, issued, err) ||
                issued.cert_sha256 != ev.payload_cert.cert_sha256 ||
                issued.domain_guard != ev.payload_cert.domain_guard) {
                std::cerr << "[FAIL] Cold Bare Lean authority verification failed on " << ev.event_id << ": "
                          << (err.empty() ? "cert_sha256 or domain_guard receipt mismatch vs disk .lean script" : err) << "\n";
                return 1;
            }
        }
        apply_evolution_event(cur, ev, cold_registry);
        std::string post_hash = compute_state_canonical_sha256(cur);
        bool post_ok = (post_hash == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(cur);
        checks.push_back({
            ev.seq_no, ev.event_id, event_type_name(ev.type),
            pre_ok, post_ok,
            mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && mdl.full_state_lossless_eq_ok,
            post_hash
        });
        if (ev.event_id == "FIX_E01") {
            intermediate_pre_match = strict_equals(cur, pre_disk);
        }
    }

    bool final_post_match = strict_equals(cur, post_disk);
    bool all_steps_ok = intermediate_pre_match && final_post_match && (checks.size() == 11);
    for (const auto& rc : checks) {
        if (!rc.prev_hash_match || !rc.post_hash_match || !rc.kraft_ok) all_steps_ok = false;
    }

    std::ostringstream erj, ermd;
    erj << "{\n"
        << "  \"independent_cold_process_disk_only\": true,\n"
        << "  \"all_events_replayed\": " << (all_steps_ok ? "true" : "false") << ",\n"
        << "  \"intermediate_fixture_pre_strict_equals\": " << (intermediate_pre_match ? "true" : "false") << ",\n"
        << "  \"final_fixture_post_strict_equals\": " << (final_post_match ? "true" : "false") << ",\n"
        << "  \"event_count\": " << checks.size() << ",\n"
        << "  \"steps\": [\n";
    ermd << "# Phase 0 Independent Cold-Process Disk-Only Event Replay Report\n\n"
         << "- Executed in an **independent cold OS process (`replay_events_cold`)** reading ONLY disk `S00_initial/genome.fngenome` and disk `events/event_stream.jsonl` (+ cross-check vs `event_stream.kraft.bin`)\n"
         << "- Replayed events from clean `S00_initial`: **" << checks.size() << " / 11 events**\n"
         << "- Intermediate `FIX_E01` `strict_equals(replayed, disk_fixture_pre)`: **" << (intermediate_pre_match ? "PASS" : "FAIL") << "**\n"
         << "- Final `FIX_E10` `strict_equals(replayed, disk_fixture_post)`: **" << (final_post_match ? "PASS" : "FAIL") << "**\n\n"
         << "| Seq | Event ID | Type | Prev Hash Match | Post Hash Match | Lossless Kraft | Post State SHA-256 |\n"
         << "| :---: | :--- | :--- | :---: | :---: | :---: | :--- |\n";
    for (size_t i = 0; i < checks.size(); ++i) {
        const auto& rc = checks[i];
        erj << "    {\"seq\": " << rc.seq_no << ", \"id\": \"" << rc.event_id
            << "\", \"type\": \"" << rc.type_name << "\", \"prev_ok\": " << (rc.prev_hash_match ? "true" : "false")
            << ", \"post_ok\": " << (rc.post_hash_match ? "true" : "false")
            << ", \"kraft_ok\": " << (rc.kraft_ok ? "true" : "false")
            << ", \"post_sha256\": \"" << rc.actual_post_sha256 << "\"}"
            << (i + 1 < checks.size() ? "," : "") << "\n";
        ermd << "| " << rc.seq_no << " | `" << rc.event_id << "` | `" << rc.type_name << "` | "
             << (rc.prev_hash_match ? "PASS" : "FAIL") << " | "
             << (rc.post_hash_match ? "PASS" : "FAIL") << " | "
             << (rc.kraft_ok ? "PASS" : "FAIL") << " | `" << rc.actual_post_sha256.substr(0, 16) << "...` |\n";
    }
    erj << "  ]\n}\n";

    auto write_file = [](const std::filesystem::path& p, const std::string& s) {
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        ofs.write(s.data(), static_cast<std::streamsize>(s.size()));
    };
    write_file(deliv_dir / "event_replay_report.json", erj.str());
    write_file(deliv_dir / "EVENT_REPLAY_REPORT.md", ermd.str());

    std::cout << "COLD_DISK_EVENT_REPLAY: events=" << checks.size() << "/11"
              << " pre_strict_eq=" << (intermediate_pre_match ? "PASS" : "FAIL")
              << " post_strict_eq=" << (final_post_match ? "PASS" : "FAIL")
              << " status=" << (all_steps_ok ? "PASS" : "FAIL") << "\n";
    return all_steps_ok ? 0 : 1;
}
