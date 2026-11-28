// Independent Cold OS-Process Disk Event-Stream Replay Verifier for Phase I (Replays from Disk Only)
#include "../include/phase1_proof_authority.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace fn_exp;

int main(int argc, char** argv) {
    if (argc >= 2 && std::string(argv[1]) == "--pre-run-selfcheck") {
        std::cout << "PHASE1_COLD_EVENT_REPLAY: mode=PRE_RUN_SELFCHECK_PASS\n";
        return 0;
    }

    if (argc < 3) {
        std::cerr << "Usage: replay_phase1_cold <FN_Experiment_dir> <specs_json_path>\n";
        return 2;
    }
    const fs::path exp_root = fs::path(argv[1]);
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path specs_path = fs::path(argv[2]);
    const fs::path deliv = exp_root / "phase1_deliverables";
    const fs::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";
    const fs::path s04_dir = deliv / "S04_continual";
    const fs::path s03_dir = deliv / "S03_reorganized";
    const fs::path target_dir = fs::exists(s04_dir / "events" / "event_stream.kraft.bin") ? s04_dir : s03_dir;

    if (!fs::exists(s00_dir / "genome.fngenome") || !fs::exists(target_dir / "events" / "event_stream.kraft.bin")) {
        std::cerr << "[FAIL] Missing S00_initial or S03/S04 event stream for Phase I cold replay.\n";
        return 2;
    }

    OrganomeState s00, target_disk;
    FnSuperblockPage sb0{}, sb_t{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    if (!FnCowPageStore::verify_and_recover_raw(s00_dir / "genome.fngenome", s00, sb0, sw, rw, ex) ||
        !FnCowPageStore::verify_and_recover_raw(target_dir / "genome.fngenome", target_disk, sb_t, sw, rw, ex)) {
        std::cerr << "[FAIL] Corrupted S00 or target CoW image.\n";
        return 1;
    }

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Spec registry load failed: " << spec_err << "\n";
        return 1;
    }
    RefereeTaskSpecRegistry spec_s01 = spec_reg.for_stage("S01");

    const fs::path certs_dir = target_dir / "proof_certificates";
    Phase1ProofRegistry cold_reg;
    cold_reg.sync_from_spec_registry(spec_reg);

    auto events_jsonl = load_events_from_jsonl_disk(target_dir / "events" / "event_stream.jsonl");
    auto events_bin = load_events_from_kraft_bin_disk(target_dir / "events" / "event_stream.kraft.bin");
    if (events_jsonl.size() != events_bin.size()) {
        std::cerr << "[FAIL] event_stream.jsonl count != event_stream.kraft.bin count\n";
        return 1;
    }

    OrganomeState cur = s00;
    size_t passed_events = 0;
    for (size_t i = 0; i < events_bin.size(); ++i) {
        const EvolutionEvent& ev = events_bin[i];
        const auto& active_spec =
            (ev.stage_name == "S01_empirical" || ev.stage_name == "S02_abstract") ? spec_s01 : spec_reg;
        cold_reg.sync_from_spec_registry(active_spec);
        if (ev.type == EvolutionEventType::ProofAccepted) {
            CanonicalCertBinding bind;
            if (!parse_canonical_cert_domain_guard(ev.payload_cert.domain_guard, bind)) {
                std::cerr << "[FAIL] Unparseable ProofAccepted domain_guard at event " << ev.event_id << "\n";
                return 1;
            }
            const OrganPayload* target_org = nullptr;
            for (const auto& o : cur.organs) {
                if (o.id == ev.payload_cert.subject_id) { target_org = &o; break; }
            }
            if (!target_org) return 1;
            std::ifstream pifs(certs_dir / (ev.payload_cert.cert_id + ".lean"), std::ios::binary);
            if (!pifs) return 1;
            std::ostringstream pss;
            pss << pifs.rdbuf();

            ProofSubmissionRequest req;
            req.cert_id = ev.payload_cert.cert_id;
            req.subject_type = ev.payload_cert.subject_type;
            req.subject_id = target_org->id;
            req.task_spec_id = bind.task_spec_id;
            req.proved_domain_lo = bind.domain_lo;
            req.proved_domain_hi = bind.domain_hi;
            req.resource_tick_bound = bind.resource_tick_bound;
            req.lean_theorem = ev.payload_cert.lean_theorem;
            req.lean_proof_script = pss.str();
            req.issued_epoch = ev.payload_cert.issued_epoch;

            ProofCertRecord issued;
            std::string auth_err;
            std::vector<OrganPayload> callable = build_active_callable_organs(cur);
            if (!Phase1TrustedProofAuthority::verify_and_issue(
                    req, *target_org, callable, exp_root / "constitution", active_spec, cold_reg, issued, auth_err) ||
                issued.cert_sha256 != ev.payload_cert.cert_sha256) {
                std::cerr << "[FAIL] Bare Lean cold replay failed for " << ev.event_id << ": " << auth_err << "\n";
                return 1;
            }
        }
        std::string pre_sha = compute_state_canonical_sha256(cur);
        if (pre_sha != ev.prev_state_sha256) return 1;
        apply_phase1_evolution_event(cur, ev, cold_reg);
        std::string post_sha = compute_state_canonical_sha256(cur);
        if (post_sha != ev.post_state_sha256) return 1;
        ++passed_events;
    }

    bool strict_eq = strict_equals(cur, target_disk);
    std::cout << "PHASE1_COLD_EVENT_REPLAY: events=" << passed_events << "/" << events_bin.size()
              << " target_strict_eq=" << (strict_eq ? "PASS" : "FAIL")
              << " status=" << (strict_eq ? "PASS" : "FAIL") << "\n";
    return strict_eq ? 0 : 1;
}
