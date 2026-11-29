// Independent Forensic Cold-Start 10-Gate + 7-Fault Verifier for Phase I (P0-07)
#include "../../fn_phase0/include/c0_kernel_jail.hpp"
#include "../include/phase1_cleanroom_search.hpp"
#include "../include/phase1_lean_proof_templates.hpp"
#include "../include/phase1_proof_authority.hpp"

#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <unistd.h>

using namespace fn_exp;
namespace fs = std::filesystem;

namespace {

bool write_raw_bytes(const fs::path& p, const std::vector<uint8_t>& buf) {
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    return static_cast<bool>(ofs);
}

std::vector<uint8_t> read_raw_bytes(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return {};
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
}

int run_7_cow_fault_tests(const fs::path& valid_img, const fs::path& scratch_dir) {
    std::vector<uint8_t> orig = read_raw_bytes(valid_img);
    if (orig.size() < 128) {
        std::cerr << "[FAIL] CoW image too small for 7 fault tests.\n";
        return 0;
    }

    auto expect_reject = [&](const std::string& name, const fs::path& test_p) -> bool {
        OrganomeState st;
        FnSuperblockPage sb{};
        std::vector<uint32_t> sw, rw;
        std::vector<OrganPageExtent> ex;
        bool ok = FnCowPageStore::verify_and_recover_raw(test_p, st, sb, sw, rw, ex);
        if (ok) {
            std::cerr << "[FAIL] CoW Fault " << name << " was NOT rejected!\n";
            return false;
        }
        return true;
    };

    int passed = 0;

    // F1: Magic corruption on both superblock slots (A & B)
    const size_t sb_stride = sizeof(FnSuperblockPage);
    {
        auto b = orig;
        b[0] ^= 0xFFu; b[1] ^= 0x5Au;
        if (sb_stride + 2 < b.size()) { b[sb_stride] ^= 0xFFu; b[sb_stride + 1] ^= 0x5Au; }
        fs::path fp = scratch_dir / "fault1_magic.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F1_superblock_magic", fp)) ++passed;
    }
    // F2: Superblock CRC32C/header bitflip on both superblock slots (A & B)
    {
        auto b = orig;
        b[12] ^= 0x01u;
        if (sb_stride + 12 < b.size()) b[sb_stride + 12] ^= 0x01u;
        fs::path fp = scratch_dir / "fault2_sb_crc.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F2_superblock_crc32c", fp)) ++passed;
    }
    // F3: Tail Kraft payload bitflip
    {
        auto b = orig;
        b[b.size() - 17] ^= 0x80u;
        fs::path fp = scratch_dir / "fault3_payload_flip.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F3_kraft_payload_flip", fp)) ++passed;
    }
    // F4: Mid-file extent / directory bitflip
    {
        auto b = orig;
        b[b.size() / 2] ^= 0x42u;
        fs::path fp = scratch_dir / "fault4_mid_flip.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F4_mid_extent_flip", fp)) ++passed;
    }
    // F5: Truncated transaction image
    {
        auto b = orig;
        b.resize(orig.size() - 32);
        fs::path fp = scratch_dir / "fault5_truncated.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F5_truncated_image", fp)) ++passed;
    }
    // F6: All-zero corrupted store
    {
        std::vector<uint8_t> b(orig.size(), 0u);
        fs::path fp = scratch_dir / "fault6_zeroed.fngenome";
        if (write_raw_bytes(fp, b) && expect_reject("F6_zeroed_image", fp)) ++passed;
    }
    // F7: Missing non-existent file
    {
        fs::path fp = scratch_dir / "fault7_nonexistent.fngenome";
        fs::remove(fp);
        if (expect_reject("F7_missing_image", fp)) ++passed;
    }

    return passed;
}

bool check_elf_no_pt_interp(const fs::path& worker_elf) {
    std::ifstream ifs(worker_elf, std::ios::binary);
    if (!ifs) return false;
    std::string bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (bytes.size() < 64 || bytes.compare(0, 4, "\x7f""ELF") != 0) return false;
    return bytes.find("/ld-linux") == std::string::npos && bytes.find("/lib64/ld") == std::string::npos;
}

struct TenGateReport {
    bool g1_cow_crc{false};
    bool g2_kraft_lossless{false};
    bool g3_bare_lean_auth{false};
    bool g4_native_so_parity{false};
    bool g5_zero_unproved{false};
    bool g6_transitive_deps{false};
    bool g7_budget_ledger{false};
    bool g8_learner_determinism{false};
    bool g9_neg_transfer{false};
    bool g10_c0_jail{false};
    int count_passed() const noexcept {
        return (g1_cow_crc ? 1 : 0) + (g2_kraft_lossless ? 1 : 0) + (g3_bare_lean_auth ? 1 : 0) +
               (g4_native_so_parity ? 1 : 0) + (g5_zero_unproved ? 1 : 0) + (g6_transitive_deps ? 1 : 0) +
               (g7_budget_ledger ? 1 : 0) + (g8_learner_determinism ? 1 : 0) +
               (g9_neg_transfer ? 1 : 0) + (g10_c0_jail ? 1 : 0);
    }
    bool all_pass() const noexcept { return count_passed() == 10; }
};

TenGateReport verify_snapshot_10_gates(
    const fs::path& snap_dir,
    const RefereeTaskSpecRegistry& spec_reg,
    const fs::path& const_dir,
    const fs::path& worker_elf,
    OrganomeState& recovered_out,
    std::string& detail_out) {
    TenGateReport r;
    const fs::path img_path = snap_dir / "genome.fngenome";
    FnSuperblockPage sb{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;

    // Gate 1: Cold CoW CRC32C & extent recovery
    r.g1_cow_crc = FnCowPageStore::verify_and_recover_raw(img_path, recovered_out, sb, sw, rw, ex);
    if (!r.g1_cow_crc) {
        detail_out = "G1 failed: CoW verify_and_recover_raw failed";
        return r;
    }

    // Gate 2: Full 1-to-1 Prefix-Free Kraft lossless decode & MDL self-consistency
    try {
        BitWriter bw;
        encode_full_organome(bw, recovered_out);
        BitReader br(bw.bits());
        OrganomeState dec = decode_full_organome(br);
        auto mdl = compute_mdl_and_verify_kraft(recovered_out);
        r.g2_kraft_lossless = strict_equals(recovered_out, dec) && br.at_end() &&
                              mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && mdl.full_state_lossless_eq_ok;
    } catch (...) {
        r.g2_kraft_lossless = false;
    }
    if (!r.g2_kraft_lossless) {
        detail_out = "G2 failed: Kraft lossless roundtrip mismatch";
        return r;
    }

    // Gate 3 & Gate 5: Cold Bare Lean 4.36.0 + authority cert_sha256 check across ALL active/routed organs
    auto auth_rep = verify_all_phase1_organs_via_authority(recovered_out, snap_dir, const_dir, spec_reg);
    r.g3_bare_lean_auth = (auth_rep.proved_count == auth_rep.per_organ.size() || auth_rep.all_active_or_routed_proved) &&
                          auth_rep.all_active_or_routed_proved;
    r.g5_zero_unproved = auth_rep.all_active_or_routed_proved && (auth_rep.unknown_unproved_count == 0);
    if (!r.g3_bare_lean_auth || !r.g5_zero_unproved) {
        detail_out = "G3/G5 failed: " + auth_rep.detail;
        return r;
    }

    // Gate 4: Native executable.so multi-input, multi-arity, exact VM ticks differential parity
    const fs::path so_path = snap_dir / "executable.so";
    void* handle = ::dlopen(so_path.c_str(), RTLD_NOW);
    if (handle) {
        using FnEval128 = int32_t (*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t,
                                      uint64_t, __int128*, uint8_t*, uint64_t*, int32_t*);
        FnEval128 fn_eval = reinterpret_cast<FnEval128>(::dlsym(handle, "fn_eval_organ_i128"));
        if (fn_eval) {
            bool all_ok = true;
            std::vector<OrganPayload> callable = build_active_callable_organs(recovered_out);
            const std::vector<int64_t> probes{0LL, 1LL, 4LL, 7LL, 12LL, 22LL};
            for (const auto& o : recovered_out.organs) {
                const auto* se = recovered_out.find_status(o.id);
                if (!se || se->state != LifecycleState::Active || o.ast.param_argc != 1) continue;
                for (int64_t k : probes) {
                    auto vm_er = evaluate_program(o.ast, &k, 1, nullptr, 0, &callable, 200000ULL, true);
                    __int128 lanes[4]{};
                    uint8_t arity = 0;
                    uint64_t so_ticks = 0;
                    int32_t so_status = -1;
                    fn_eval(o.id, &k, 1, nullptr, 0, 200000ULL, lanes, &arity, &so_ticks, &so_status);
                    if (vm_er.status == ExecStatus::Ok) {
                        if (so_status != 0 || arity != vm_er.val.arity || so_ticks != vm_er.vm_ticks) {
                            all_ok = false;
                            detail_out = "G4 failed parity metadata organ#" + std::to_string(o.id) +
                                         " k=" + std::to_string(k) + " vm_ticks=" + std::to_string(vm_er.vm_ticks) +
                                         " so_ticks=" + std::to_string(so_ticks);
                            break;
                        }
                        for (uint8_t li = 0; li < arity && li < 4; ++li) {
                            if (lanes[li] != vm_er.val.lanes[li]) {
                                all_ok = false;
                                detail_out = "G4 failed lane value organ#" + std::to_string(o.id);
                                break;
                            }
                        }
                    } else if (so_status == 0) {
                        all_ok = false;
                        detail_out = "G4 failed trap parity organ#" + std::to_string(o.id);
                    }
                    if (!all_ok) break;
                }
                if (!all_ok) break;
            }
            r.g4_native_so_parity = all_ok;
        }
        ::dlclose(handle);
    }
    if (!r.g4_native_so_parity) {
        if (detail_out.empty()) detail_out = "G4 failed: missing or invalid executable.so";
        return r;
    }

    // Gate 6: Transitive CallOrgan Dependency Closure check
    std::string dep_err;
    r.g6_transitive_deps = true;
    for (const auto& rt : recovered_out.routing_table) {
        if (rt.active_organ_id >= 0 &&
            has_knocked_out_or_unverified_transitive_dependency(
                recovered_out, static_cast<uint32_t>(rt.active_organ_id), dep_err)) {
            r.g6_transitive_deps = false;
            break;
        }
    }
    if (!r.g6_transitive_deps) {
        detail_out = "G6 failed: " + dep_err;
        return r;
    }

    // Gate 7: Budget Ledger monotonic conservation check
    {
        bool ok7 = true;
        uint32_t prev_seq = 0;
        for (size_t i = 0; i < recovered_out.budget_ledger.size(); ++i) {
            const auto& b = recovered_out.budget_ledger[i];
            if (b.event_id.empty() || (i > 0 && b.seq_no < prev_seq) ||
                (b.candidates_evaluated == 0 && b.vm_ticks_spent == 0)) {
                ok7 = false;
                break;
            }
            prev_seq = b.seq_no;
        }
        r.g7_budget_ledger = ok7;
    }
    if (!r.g7_budget_ledger) {
        detail_out = "G7 failed: budget ledger monotonic/conservation violation";
        return r;
    }

    // Gate 8: Learner 4-role execution determinism & hex codec roundtrip
    {
        std::vector<int64_t> ftrace{4, 12, 64};
        auto p1 = run_deterministic_learner_search_probe(recovered_out.learner, 0x12345678ULL, ftrace, 4);
        auto p2 = run_deterministic_learner_search_probe(recovered_out.learner, 0x12345678ULL, ftrace, 4);
        LearnerMechanismState dec_lr;
        bool hex_ok = decode_learner_state_hex(encode_learner_state_hex(recovered_out.learner), dec_lr) &&
                      (dec_lr == recovered_out.learner);
        bool stage2_wired_ok = true;
        if (recovered_out.learner.stage_id >= 2 && recovered_out.learner.bottleneck_guidance_enabled &&
            !recovered_out.learner.learner_organs.empty()) {
            stage2_wired_ok = (p1.wired_edges_traversed > 0);
        }
        r.g8_learner_determinism = (p1.top_candidate_ast_sha256 == p2.top_candidate_ast_sha256) &&
                                   (p1.top_candidate_score == p2.top_candidate_score) &&
                                   (p1.total_vm_ticks == p2.total_vm_ticks) &&
                                   (p1.end_rng_state == p2.end_rng_state) &&
                                   hex_ok && stage2_wired_ok;
    }
    if (!r.g8_learner_determinism) {
        detail_out = "G8 failed: learner determinism or hex roundtrip failed";
        return r;
    }

    // Gate 9: Negative Transfer witness integrity
    {
        bool ok9 = true;
        for (const auto& nt : recovered_out.negative_transfers) {
            if (nt.event_id.empty() || nt.probe_id.empty() || nt.action_taken.empty() ||
                nt.expected_value == nt.observed_value) {
                ok9 = false;
                break;
            }
        }
        r.g9_neg_transfer = ok9;
    }
    if (!r.g9_neg_transfer) {
        detail_out = "G9 failed: invalid negative transfer record";
        return r;
    }

    // Gate 10: Static C0 Worker Jail verification (ELF no PT_INTERP + jailed discovery check)
    if (worker_elf.empty() || !check_elf_no_pt_interp(worker_elf)) {
        detail_out = "G10 failed: missing or dynamically-linked worker ELF";
        return r;
    }
    {
        KernelJailConfig jcfg;
        jcfg.constitution_dir = fs::weakly_canonical(const_dir);
        jcfg.allowed_constitution_files = {
            "grammar.json", "primitive_semantics.lean", "kraft_prefix_free_proof.lean", "protocol_v2_3_final.json"
        };
        jcfg.observation_filename = "session_observations.json";
        jcfg.observation_payload =
            "{\"operator_mode\": \"COLD_G10\", \"candidate_budget\": 500, "
            "\"learner_state_hex\": \"" + encode_learner_state_hex(recovered_out.learner) + "\", "
            "\"inputs\": [0, 1, 2, 3, 4], \"outputs\": [0, 1, 4, 9, 16], \"callable_organs_hex\": []}\n";
        bool got_disc = false;
        auto pref = [&](int rfd, int wfd) -> bool {
            std::string frame;
            while (ipc_read_frame(rfd, frame)) {
                auto nl = frame.find('\n');
                std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
                std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);
                if (cmd.rfind("EVAL_AST|", 0) == 0) {
                    AstProgram ca = parse_ipc_ast(body);
                    int64_t k = 5;
                    auto er = evaluate_program(ca, &k, 1, nullptr, 0);
                    if (!ipc_write_frame(wfd, (er.status == ExecStatus::Ok && er.scalar_i64() == 25) ? "PASS" : "FAIL")) return false;
                } else if (cmd.rfind("DISCOVERED|", 0) == 0) {
                    AstProgram ca = parse_ipc_ast(body);
                    int64_t k = 7;
                    auto er = evaluate_program(ca, &k, 1, nullptr, 0);
                    got_disc = (er.status == ExecStatus::Ok && er.scalar_i64() == 49);
                    if (!ipc_write_frame(wfd, "ACK")) return false;
                } else {
                    if (!ipc_write_frame(wfd, "ERR")) return false;
                }
            }
            return got_disc;
        };
        KernelJailOutcome jo = run_execve_worker_in_c0_jail(jcfg, worker_elf, pref);
        r.g10_c0_jail = jo.passed;
        if (!r.g10_c0_jail) detail_out = "G10 failed: C0 jail test: " + jo.detail;
    }
    return r;
}

int run_pre_run_selfcheck(
    const fs::path& exp_root,
    const fs::path& specs_path,
    const fs::path& worker_elf) {
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path const_dir = exp_root / "constitution";
    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] cannot load specs: " << spec_err << "\n";
        return 1;
    }

    const fs::path tmp_root = fs::temp_directory_path() / ("fn_p1_coldstart_sc_" + std::to_string(::getpid()));
    fs::remove_all(tmp_root);
    fs::create_directories(tmp_root);
    const fs::path snap_dir = tmp_root / "snap_valid";
    const fs::path fault_scratch = tmp_root / "faults";
    fs::create_directories(fault_scratch);

    // Construct multi-organ fixture: W02_INV11 (id=1) + S04A CallOrgan (id=5) + wired 4-role learner + budget + neg_transfer
    OrganomeState st;
    st.constitution_sha256 = compute_constitution_aggregate_sha256(const_dir);
    st.stage_name = "S01_selfcheck";
    st.epoch = 3;
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_reg);
    std::vector<EvolutionEvent> events;

    auto commit_and_cert = [&](uint32_t oid, uint32_t tidx, const std::string& sp_id,
                               const std::vector<int64_t>& xs, const std::vector<OrganPayload>& callable) -> bool {
        const RefereeTaskSpec* sp = spec_reg.find_spec(sp_id);
        if (!sp) return false;
        std::vector<int64_t> ys;
        for (int64_t x : xs) {
            if (tidx == 1) {
                static constexpr int64_t kInv[11]{0, 1, 6, 4, 3, 9, 2, 8, 7, 5, 10};
                ys.push_back(kInv[((x % 11) + 11) % 11]);
            } else {
                static constexpr int64_t kInv[11]{0, 1, 6, 4, 3, 9, 2, 8, 7, 5, 10};
                int64_t cap = std::min<int64_t>(x, 8);
                int64_t s = 0;
                for (int64_t i = 1; i <= cap; ++i) s = (s + kInv[((i + 1) * (i + 2)) % 11]) % 11;
                ys.push_back(s);
            }
        }
        ObsQuotientBank qb;
        SearchBudgetMeter m;
        auto sr = CleanroomLearnerEngine::synthesize_from_samples(st.learner, {}, {}, xs, ys, callable, qb, m, false);
        if (!sr.found) return false;

        OrganPayload op;
        op.id = oid;
        op.name = sp_id;
        op.ast = sr.ast;
        op.birth_epoch = 3;
        op.birth_stage = "S01_selfcheck";

        EvolutionEvent ev_com;
        ev_com.seq_no = static_cast<uint32_t>(events.size());
        ev_com.event_id = "SC_COM_" + sp_id;
        ev_com.type = EvolutionEventType::OrganCommitted;
        ev_com.epoch = 3;
        ev_com.stage_name = "S01_selfcheck";
        ev_com.description = "Selfcheck organ";
        ev_com.payload_organ = op;
        ev_com.has_budget_entry = true;
        ev_com.payload_budget_entry = BudgetLedgerEntry{
            ev_com.seq_no, ev_com.event_id, 3, "S01_selfcheck", m.candidates_evaluated + m.quotient_probes,
            std::max<uint64_t>(1ULL, m.vm_ticks_spent), 1u, 100ULL, 200ULL
        };
        ev_com.prev_state_sha256 = compute_state_canonical_sha256(st);
        apply_phase1_evolution_event(st, ev_com, reg);
        ev_com.post_state_sha256 = compute_state_canonical_sha256(st);
        events.push_back(ev_com);

        std::string thm;
        const OrganPayload& stored = st.organs.back();
        std::string lsc = synthesize_bare_lean_proof_for_task(
            *sp, stored, callable, sp->required_domain_hi, sp->max_resource_ticks, thm);
        ProofSubmissionRequest req;
        req.cert_id = "CERT_SC_" + sp_id;
        req.subject_id = oid;
        req.task_spec_id = sp_id;
        req.proved_domain_lo = 0;
        req.proved_domain_hi = sp->required_domain_hi;
        req.resource_tick_bound = sp->max_resource_ticks;
        req.lean_theorem = thm;
        req.lean_proof_script = lsc;
        req.issued_epoch = 3;
        ProofCertRecord cert;
        std::string aerr;
        if (!Phase1TrustedProofAuthority::verify_and_issue(req, stored, callable, const_dir, spec_reg, reg, cert, aerr)) {
            std::cerr << "[FAIL] sc auth fail: " << aerr << "\n";
            return false;
        }
        EvolutionEvent ev_c;
        ev_c.seq_no = static_cast<uint32_t>(events.size());
        ev_c.event_id = "SC_CERT_" + sp_id;
        ev_c.type = EvolutionEventType::ProofAccepted;
        ev_c.epoch = 3;
        ev_c.stage_name = "S01_selfcheck";
        ev_c.description = "Selfcheck cert";
        ev_c.payload_cert = cert;
        ev_c.target_task_idx = tidx;
        ev_c.target_task_name = sp->task_name;
        ev_c.has_route_update = true;
        ev_c.prev_state_sha256 = compute_state_canonical_sha256(st);
        apply_phase1_evolution_event(st, ev_c, reg);
        ev_c.post_state_sha256 = compute_state_canonical_sha256(st);
        events.push_back(ev_c);
        return true;
    };

    std::vector<int64_t> xs_w02;
    for (int64_t k = 0; k <= 22; ++k) xs_w02.push_back(k);
    if (!commit_and_cert(1u, 1u, "P1_W02_INV11", xs_w02, {})) { fs::remove_all(tmp_root); return 1; }
    std::vector<int64_t> xs_s04a;
    for (int64_t k = 0; k <= 12; ++k) xs_s04a.push_back(k);
    if (!commit_and_cert(5u, 5u, "P1_S04A_POLE_FREE_OPT", xs_s04a, {st.organs[0]})) { fs::remove_all(tmp_root); return 1; }

    {
        EvolutionEvent ev_lr;
        ev_lr.seq_no = static_cast<uint32_t>(events.size());
        ev_lr.event_id = "SC_WIRE_LR";
        ev_lr.type = EvolutionEventType::LearningPolicyChanged;
        ev_lr.epoch = 3;
        ev_lr.stage_name = "S01_selfcheck";
        ev_lr.description = "Wire 4-role learner";
        wire_stage2_learner_mechanism(ev_lr.payload_learner, 3, "SC_WIRE_LR", true, true, true);
        ev_lr.prev_state_sha256 = compute_state_canonical_sha256(st);
        apply_phase1_evolution_event(st, ev_lr, reg);
        ev_lr.post_state_sha256 = compute_state_canonical_sha256(st);
        events.push_back(ev_lr);
    }

    write_phase1_snapshot(snap_dir, st, events, const_dir, {}, true, nullptr, &reg);

    OrganomeState rec;
    std::string g_detail;
    TenGateReport rep = verify_snapshot_10_gates(snap_dir, spec_reg, const_dir, worker_elf, rec, g_detail);
    int faults_passed = run_7_cow_fault_tests(snap_dir / "genome.fngenome", fault_scratch);

    // Negative gate test: tampered uncertified active organ MUST fail Gate 3 / Gate 5!
    bool tamper_rejected = false;
    {
        OrganomeState st_bad = st;
        st_bad.routing_table[0].active_organ_id = 9999;
        std::string berr;
        if (!verify_all_phase1_organs_via_authority(st_bad, snap_dir, const_dir, spec_reg).all_active_or_routed_proved) {
            tamper_rejected = true;
        }
        (void)berr;
    }

    fs::remove_all(tmp_root);

    if (!rep.all_pass() || faults_passed != 7 || !tamper_rejected) {
        std::cerr << "[FAIL] coldstart pre-run selfcheck failed: gates=" << rep.count_passed() << "/10 ("
                  << g_detail << ") faults=" << faults_passed << "/7 tamper_rejected=" << tamper_rejected << "\n";
        return 1;
    }
    std::cout << "PHASE1_COLDSTART_PRE_RUN_SELFCHECK: 10/10_PASS 7/7_PASS tamper_rejected=true\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool pre_run_sc = false;
    std::vector<std::string> pos;
    fs::path exp_root, specs_path, worker_elf;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--pre-run-selfcheck") pre_run_sc = true;
        else if (a == "--exp-root" && i + 1 < argc) exp_root = argv[++i];
        else if (a == "--specs" && i + 1 < argc) specs_path = argv[++i];
        else if (a == "--worker-elf" && i + 1 < argc) worker_elf = argv[++i];
        else pos.push_back(a);
    }

    if (pre_run_sc) {
        if (exp_root.empty() && pos.size() >= 1) exp_root = pos[0];
        if (specs_path.empty() && pos.size() >= 2) specs_path = pos[1];
        if (worker_elf.empty() && pos.size() >= 3) worker_elf = pos[2];
        if (exp_root.empty() || specs_path.empty() || worker_elf.empty()) {
            std::cerr << "Usage: verify_phase1_coldstart --pre-run-selfcheck <exp_root> <specs_path> <worker_elf>\n";
            return 2;
        }
        return run_pre_run_selfcheck(exp_root, specs_path, worker_elf);
    }

    if (pos.size() < 3) {
        std::cerr << "Usage: verify_phase1_coldstart <snapshot_dir> <specs_path> <const_dir> [worker_elf]\n";
        return 2;
    }
    const fs::path snap_dir = pos[0];
    const fs::path sp_path = pos[1];
    const fs::path const_dir = pos[2];
    const fs::path w_elf = (pos.size() >= 4) ? fs::path(pos[3]) : worker_elf;

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(sp_path, sp_path.parent_path().parent_path(), spec_err)) {
        std::cerr << "[FAIL] load specs: " << spec_err << "\n";
        return 1;
    }

    OrganomeState rec;
    std::string detail;
    TenGateReport rep = verify_snapshot_10_gates(snap_dir, spec_reg, const_dir, w_elf, rec, detail);
    const fs::path scratch = fs::temp_directory_path() / ("fn_p1_faults_" + std::to_string(::getpid()));
    fs::create_directories(scratch);
    int f_ok = run_7_cow_fault_tests(snap_dir / "genome.fngenome", scratch);
    fs::remove_all(scratch);

    if (!rep.all_pass() || f_ok != 7) {
        std::cerr << "PHASE1_COLDSTART_FAIL: gates=" << rep.count_passed() << "/10 (" << detail
                  << ") faults=" << f_ok << "/7\n";
        return 1;
    }
    std::cout << "PHASE1_COLDSTART_VERIFY: 10/10_PASS 7/7_PASS\n";
    return 0;
}
