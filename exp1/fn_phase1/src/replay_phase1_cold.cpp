// Independent Bit-Exact Event Replay Verifier for Phase I (P0-07)
#include "../include/phase1_cleanroom_search.hpp"
#include "../include/phase1_lean_proof_templates.hpp"
#include "../include/phase1_proof_authority.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace fn_exp;
namespace fs = std::filesystem;

namespace {

bool verify_bit_exact_replay_dir(
    const fs::path& s00_img,
    const fs::path& events_dir,
    const fs::path& deliv_root_opt,
    const fs::path& const_dir,
    const RefereeTaskSpecRegistry& spec_reg,
    std::string& detail_out) {
    try {
        OrganomeState s00;
        FnSuperblockPage sb{};
        std::vector<uint32_t> sw, rw;
        std::vector<OrganPageExtent> ex;
        if (!FnCowPageStore::verify_and_recover_raw(s00_img, s00, sb, sw, rw, ex)) {
            detail_out = "Cannot recover initial S00 image";
            return false;
        }

        const fs::path jsonl_p = events_dir / "event_stream.jsonl";
        const fs::path bin_p = events_dir / "event_stream.kraft.bin";
        if (!fs::exists(jsonl_p) || !fs::exists(bin_p)) {
            detail_out = "Missing event_stream.jsonl or event_stream.kraft.bin";
            return false;
        }

        std::vector<EvolutionEvent> ev_jsonl = load_events_from_jsonl_disk(jsonl_p);
        std::vector<EvolutionEvent> ev_bin = load_events_from_kraft_bin_disk(bin_p);
        if (ev_jsonl.size() != ev_bin.size()) {
            detail_out = "Event count mismatch jsonl=" + std::to_string(ev_jsonl.size()) +
                         " vs bin=" + std::to_string(ev_bin.size());
            return false;
        }

        // Per-event canonical bit-exact equality check between JSONL and Kraft binary!
        for (size_t i = 0; i < ev_jsonl.size(); ++i) {
            BitWriter w1, w2;
            encode_evolution_event(w1, ev_jsonl[i]);
            encode_evolution_event(w2, ev_bin[i]);
            if (w1.bits() != w2.bits()) {
                detail_out = "Bit-exact event mismatch at seq=" + std::to_string(i) +
                             " id=" + ev_jsonl[i].event_id;
                return false;
            }
        }

        Phase1ProofRegistry reg;
        reg.sync_from_spec_registry(spec_reg);

        // Cold process independent Bare Lean + native/VM verification of every ProofAccepted event
        // from standalone proof_certificates/<cert_id>.lean files on disk before populating cold reg.
        OrganomeState cold_cur = s00;
        for (const auto& ev : ev_bin) {
            if (ev.type == EvolutionEventType::ProofAccepted) {
                const OrganPayload* target_org = nullptr;
                for (const auto& o : cold_cur.organs) {
                    if (o.id == ev.payload_cert.subject_id) {
                        target_org = &o;
                        break;
                    }
                }
                if (!target_org) {
                    detail_out = "Cold replay missing target organ for ProofAccepted event " + ev.event_id;
                    return false;
                }
                fs::path pfile = events_dir.parent_path() / "proof_certificates" / (ev.payload_cert.cert_id + ".lean");
                if (!fs::exists(pfile) && !deliv_root_opt.empty() && !ev.stage_name.empty()) {
                    fs::path alt = deliv_root_opt / ev.stage_name / "proof_certificates" / (ev.payload_cert.cert_id + ".lean");
                    if (fs::exists(alt)) pfile = alt;
                }
                std::ifstream pifs(pfile, std::ios::binary);
                if (!pifs) {
                    detail_out = "Cold replay missing standalone Lean certificate file: " + pfile.string();
                    return false;
                }
                std::ostringstream pss;
                pss << pifs.rdbuf();

                CanonicalCertBinding bind;
                if (!parse_canonical_cert_domain_guard(ev.payload_cert.domain_guard, bind) ||
                    bind.resource_tick_bound != ev.payload_cert.resource_tick_bound) {
                    detail_out = "Cold replay unparseable domain_guard in event " + ev.event_id;
                    return false;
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
                std::string auth_err;
                if (!Phase1TrustedProofAuthority::verify_and_issue(
                        req, *target_org, cold_cur.organs, const_dir, spec_reg, reg, issued, auth_err) ||
                    issued.cert_sha256 != ev.payload_cert.cert_sha256 ||
                    issued.domain_guard != ev.payload_cert.domain_guard) {
                    detail_out = "Cold Bare Lean authority verification failed on " + ev.event_id + ": " +
                                 (auth_err.empty() ? "cert_sha256 or domain_guard receipt mismatch vs disk .lean" : auth_err);
                    return false;
                }
            }
            apply_phase1_evolution_event(cold_cur, ev, reg);
        }

        OrganomeState replayed;
        auto checks = verify_phase1_event_chain_replay(s00, ev_bin, reg, &replayed);
        for (const auto& ck : checks) {
            if (!ck.prev_hash_match || !ck.post_hash_match || !ck.kraft_ok) {
                detail_out = "Replay chain failure at seq=" + std::to_string(ck.seq_no) +
                             " (" + ck.event_id + ") pre=" + std::to_string(ck.prev_hash_match) +
                             " post=" + std::to_string(ck.post_hash_match) +
                             " kraft=" + std::to_string(ck.kraft_ok);
                return false;
            }
        }

        // Verify strict_equals against final or stage CoW snapshots if deliverables directory provided
        if (!deliv_root_opt.empty()) {
            for (const char* stg : {"S00B_warmup", "S01_empirical", "S02_abstract", "S03_reorganized", "S04_continual"}) {
                fs::path s_img = deliv_root_opt / stg / "genome.fngenome";
                if (!fs::exists(s_img)) continue;
                OrganomeState disk_st;
                FnSuperblockPage dsb{};
                std::vector<uint32_t> dsw, drw;
                std::vector<OrganPageExtent> dex;
                if (!FnCowPageStore::verify_and_recover_raw(s_img, disk_st, dsb, dsw, drw, dex)) {
                    detail_out = std::string("Stage image corrupt: ") + stg;
                    return false;
                }
                // Replay exact prefix up to stage's last matching event post_state_sha256
                const std::string disk_sha = compute_state_canonical_sha256(disk_st);
                bool matched = false;
                OrganomeState step_st = s00;
                if (compute_state_canonical_sha256(step_st) == disk_sha && strict_equals(step_st, disk_st)) matched = true;
                for (size_t i = 0; i < ev_bin.size() && !matched; ++i) {
                    apply_phase1_evolution_event(step_st, ev_bin[i], reg);
                    if (compute_state_canonical_sha256(step_st) == disk_sha) {
                        matched = strict_equals(step_st, disk_st);
                    }
                }
                if (!matched) {
                    detail_out = std::string("Stage strict_equals replay mismatch at ") + stg;
                    return false;
                }
            }
        }

        detail_out = "events=" + std::to_string(ev_bin.size()) + " bit_exact=true final_sha=" +
                     compute_state_canonical_sha256(replayed);
        return true;
    } catch (const std::exception& e) {
        detail_out = e.what();
        return false;
    }
}

int run_pre_run_selfcheck(const fs::path& exp_root, const fs::path& specs_path) {
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path const_dir = exp_root / "constitution";
    const fs::path s00_img = exp_root / "phase0_deliverables" / "S00_initial" / "genome.fngenome";
    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] cannot load specs: " << spec_err << "\n";
        return 1;
    }

    OrganomeState s00;
    FnSuperblockPage sb{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    if (!FnCowPageStore::verify_and_recover_raw(s00_img, s00, sb, sw, rw, ex)) {
        std::cerr << "[FAIL] cannot load S00 image.\n";
        return 1;
    }

    const fs::path tmp_root = fs::temp_directory_path() / ("fn_p1_replay_sc_" + std::to_string(::getpid()));
    fs::remove_all(tmp_root);
    fs::create_directories(tmp_root / "S01_sc" / "events");

    OrganomeState cur = s00;
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_reg);
    std::vector<EvolutionEvent> evs;

    // Synthesize W01 & emit 2-event chain (OrganCommitted + ProofAccepted) into /tmp
    {
        std::vector<int64_t> xs, ys;
        for (int64_t k = 0; k <= 12; ++k) { xs.push_back(k); ys.push_back(std::min<int64_t>(k, 10)); }
        ObsQuotientBank qb;
        SearchBudgetMeter m;
        LearnerMechanismState search_lr = cur.learner;
        auto sr = CleanroomLearnerEngine::synthesize_from_samples(search_lr, {}, {}, xs, ys, {}, qb, m, false);
        if (!sr.found) { fs::remove_all(tmp_root); return 1; }

        uint32_t oid = 0;
        for (const auto& o : cur.organs) oid = std::max(oid, o.id + 1);
        OrganPayload op;
        op.id = oid; op.name = "P1_W01_CLAMP10"; op.ast = sr.ast; op.birth_epoch = 1; op.birth_stage = "S01_sc";
        EvolutionEvent e1;
        e1.seq_no = 0; e1.event_id = "SC_E1"; e1.type = EvolutionEventType::OrganCommitted;
        e1.epoch = 1; e1.stage_name = "S01_sc"; e1.description = "Commit W01"; e1.payload_organ = op;
        e1.prev_state_sha256 = compute_state_canonical_sha256(cur);
        apply_phase1_evolution_event(cur, e1, reg);
        e1.post_state_sha256 = compute_state_canonical_sha256(cur);
        evs.push_back(e1);

        const RefereeTaskSpec* sp = spec_reg.find_spec("P1_W01_CLAMP10");
        std::string thm;
        const OrganPayload& stored = cur.organs.back();
        std::string lsc = synthesize_bare_lean_proof_for_task(*sp, stored, {}, sp->required_domain_hi, sp->max_resource_ticks, thm);
        ProofSubmissionRequest req;
        req.cert_id = "SC_CERT_W01"; req.subject_id = oid; req.task_spec_id = "P1_W01_CLAMP10";
        req.proved_domain_lo = 0; req.proved_domain_hi = sp->required_domain_hi;
        req.resource_tick_bound = sp->max_resource_ticks;
        req.lean_theorem = thm; req.lean_proof_script = lsc; req.issued_epoch = 1;
        ProofCertRecord cert;
        std::string aerr;
        if (!Phase1TrustedProofAuthority::verify_and_issue(req, stored, {}, const_dir, spec_reg, reg, cert, aerr)) {
            fs::remove_all(tmp_root);
            return 1;
        }
        EvolutionEvent e2;
        e2.seq_no = 1; e2.event_id = "SC_E2"; e2.type = EvolutionEventType::ProofAccepted;
        e2.epoch = 1; e2.stage_name = "S01_sc"; e2.description = "Accept W01"; e2.payload_cert = cert;
        e2.target_task_idx = 0; e2.target_task_name = sp->task_name; e2.has_route_update = true;
        e2.prev_state_sha256 = compute_state_canonical_sha256(cur);
        apply_phase1_evolution_event(cur, e2, reg);
        e2.post_state_sha256 = compute_state_canonical_sha256(cur);
        evs.push_back(e2);
    }

    write_phase1_snapshot(tmp_root / "S01_sc", cur, evs, const_dir, {}, true, &s00_img, &reg);

    std::string detail;
    bool clean_ok = verify_bit_exact_replay_dir(s00_img, tmp_root / "S01_sc" / "events", tmp_root, const_dir, spec_reg, detail);

    // Negative check 1: corrupt JSONL/bin divergence MUST fail closed!
    bool tamper_rejected = false;
    {
        fs::path bad_events = tmp_root / "S01_sc" / "events_bad";
        fs::create_directories(bad_events);
        fs::copy_file(tmp_root / "S01_sc" / "events" / "event_stream.jsonl", bad_events / "event_stream.jsonl");
        std::ifstream ifs(tmp_root / "S01_sc" / "events" / "event_stream.kraft.bin", std::ios::binary);
        std::vector<uint8_t> bin((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        if (bin.size() > 12) bin[bin.size() - 5] ^= 0x3Cu;
        write_binary_file(bad_events / "event_stream.kraft.bin", bin);
        std::string td;
        tamper_rejected = !verify_bit_exact_replay_dir(s00_img, bad_events, fs::path{}, const_dir, spec_reg, td);
    }

    // Negative check 2: forged/missing .lean cert MUST fail closed!
    bool cert_tamper_rejected = false;
    {
        fs::path bad_snap = tmp_root / "S01_badcert";
        fs::create_directories(bad_snap / "events");
        fs::create_directories(bad_snap / "proof_certificates");
        fs::copy_file(tmp_root / "S01_sc" / "events" / "event_stream.jsonl", bad_snap / "events" / "event_stream.jsonl");
        fs::copy_file(tmp_root / "S01_sc" / "events" / "event_stream.kraft.bin", bad_snap / "events" / "event_stream.kraft.bin");
        write_text_file(bad_snap / "proof_certificates" / "SC_CERT_W01.lean", "-- forged\n");
        std::string cd;
        cert_tamper_rejected = !verify_bit_exact_replay_dir(s00_img, bad_snap / "events", fs::path{}, const_dir, spec_reg, cd);
    }

    fs::remove_all(tmp_root);

    if (!clean_ok || !tamper_rejected || !cert_tamper_rejected) {
        std::cerr << "[FAIL] replay pre-run selfcheck failed: clean_ok=" << clean_ok
                  << " (" << detail << ") tamper_rejected=" << tamper_rejected
                  << " cert_tamper_rejected=" << cert_tamper_rejected << "\n";
        return 1;
    }
    std::cout << "PHASE1_REPLAY_PRE_RUN_SELFCHECK: PASS (" << detail << " tamper_rejected=true)\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool pre_run_sc = false;
    std::vector<std::string> pos;
    fs::path exp_root, specs_path, const_dir;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--pre-run-selfcheck") pre_run_sc = true;
        else if (a == "--exp-root" && i + 1 < argc) exp_root = argv[++i];
        else if (a == "--specs" && i + 1 < argc) specs_path = argv[++i];
        else if (a == "--const-dir" && i + 1 < argc) const_dir = argv[++i];
        else pos.push_back(a);
    }

    if (pre_run_sc) {
        if (exp_root.empty() && pos.size() >= 1) exp_root = pos[0];
        if (specs_path.empty() && pos.size() >= 2) specs_path = pos[1];
        if (exp_root.empty() || specs_path.empty()) {
            std::cerr << "Usage: replay_phase1_cold --pre-run-selfcheck <exp_root> <specs_path>\n";
            return 2;
        }
        return run_pre_run_selfcheck(exp_root, specs_path);
    }

    if (pos.size() < 3) {
        std::cerr << "Usage: replay_phase1_cold <s00_img> <events_dir> <specs_path> [deliverables_dir]\n";
        return 2;
    }
    const fs::path s00_img = pos[0];
    const fs::path events_dir = pos[1];
    const fs::path sp_path = pos[2];
    const fs::path deliv_dir = (pos.size() >= 4) ? fs::path(pos[3]) : fs::path{};
    if (const_dir.empty()) {
        const_dir = fs::weakly_canonical(sp_path).parent_path().parent_path() / "FN_Experiment" / "constitution";
    }

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(sp_path, sp_path.parent_path().parent_path(), spec_err)) {
        std::cerr << "[FAIL] specs: " << spec_err << "\n";
        return 1;
    }
    std::string detail;
    if (!verify_bit_exact_replay_dir(s00_img, events_dir, deliv_dir, const_dir, spec_reg, detail)) {
        std::cerr << "PHASE1_COLD_REPLAY_FAIL: " << detail << "\n";
        return 1;
    }
    std::cout << "PHASE1_COLD_REPLAY: PASS (" << detail << ")\n";
    return 0;
}
