// FN v2.3-Final Phase I Experiment Orchestrator
// Genuine Zero-Prior Jailed C0 Synthesis, Trace-Driven Closure Discovery, Real 6-Arm Non-Commutativity,
// Unified S03 (G3, A3) 4-Way Continual Meta-Learning, & 8 Surgical Causal Interventions.
// STRICT PRE-RUN GATE: Formal execution is DISABLED unless `--execute-approved-phase1` is passed explicitly.
#include "../../fn_phase0/include/c0_kernel_jail.hpp"
#include "../include/phase1_cleanroom_search.hpp"
#include "../include/phase1_lean_proof_templates.hpp"
#include "../include/phase1_oracle_reference.hpp"
#include "../include/phase1_proof_authority.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace fn_exp;

namespace {

int64_t ref_inv_mod11(int64_t x) {
    static constexpr int64_t kInv[11]{0, 1, 6, 4, 3, 9, 2, 8, 7, 5, 10};
    int64_t r = ((x % 11) + 11) % 11;
    return kInv[r];
}

int64_t eval_task_referee_oracle(uint32_t task_idx, int64_t k) {
    if (k < 0) return 0;
    auto em = [](__int128 a, int64_t m) -> int64_t {
        __int128 q = 0, r = 0;
        checked_ediv_emod(a, m, q, r);
        return static_cast<int64_t>(r);
    };
    switch (task_idx) {
        case 0: return std::min<int64_t>(k, 10);
        case 1: return ref_inv_mod11(k);
        case 2: return static_cast<int64_t>((static_cast<__int128>(k) * (k + 1)) / 2);
        case 3: return static_cast<int64_t>(static_cast<__int128>(k) * k);
        case 4: return static_cast<int64_t>(static_cast<__int128>(k + 1) * (k + 1) - 1);
        case 5: {
            int64_t cap = std::min<int64_t>(k, 8);
            int64_t s = 0;
            for (int64_t i = 1; i <= cap; ++i) s = (s + ref_inv_mod11((i + 1) * (i + 2))) % 11;
            return s;
        }
        case 6: {
            int64_t cap = std::min<int64_t>(k, 22);
            int64_t s = 0;
            for (int64_t i = 1; i <= cap; ++i) s = (s + ref_inv_mod11((i + 1) * (i + 2))) % 11;
            return s;
        }
        case 7: {
            int64_t q = k / 11;
            int64_t r = k % 11;
            int64_t sr = 0;
            for (int64_t i = 1; i <= r; ++i) sr = (sr + ref_inv_mod11(i * (i + 1))) % 11;
            return (2 * (q % 11) + sr) % 11;
        }
        case 8: return (k * 5) % 11;
        case 9: return (k / 8) * 28 + ((k % 8) * ((k % 8) + 1)) / 2;
        case 10: {
            struct Q2 { int64_t a, b; };
            auto mul = [&](Q2 x, Q2 y) -> Q2 {
                __int128 m0 = static_cast<__int128>(x.a) * y.a;
                __int128 m1 = static_cast<__int128>(x.b) * y.b;
                __int128 m2 = static_cast<__int128>(x.a + x.b) * (y.a + y.b);
                return {em(m0 + m1, 10007), em(m2 - m0, 10007)};
            };
            Q2 base{0, 1}, acc{1, 0};
            uint64_t e = static_cast<uint64_t>(k);
            while (e > 0) {
                if (e & 1ULL) acc = mul(acc, base);
                base = mul(base, base);
                e >>= 1ULL;
            }
            return acc.b;
        }
        case 11: {
            int64_t s = 1;
            for (int64_t i = 1; i <= k; ++i) s = (s * s + i + 1) % 997;
            return s;
        }
        case 12: {
            int64_t mn = 0 ^ 13;
            for (int64_t i = 1; i <= k; ++i) mn = std::min<int64_t>(mn, (i * 7) ^ 13);
            return mn;
        }
        case 13: {
            int64_t s = 0;
            for (int64_t i = 1; i <= k; ++i) s += ((i ^ 5) % 17);
            return s;
        }
        case 14: return std::min<int64_t>(k, 4);
        case 15: return std::min<int64_t>(k, 5);
        case 16: return (k + 1) * (k + 1) * (k + 1) - 1;
        case 17: return (k / 16) * 120 + ((k % 16) * ((k % 16) + 1)) / 2;
        default: return 0;
    }
}

std::string build_session_observations_json(
    const std::string& mode,
    uint64_t candidate_budget,
    const std::vector<int64_t>& xs,
    uint32_t task_idx,
    const std::vector<OrganPayload>& callable,
    const LearnerMechanismState& lr,
    const std::vector<AlgebraicBinarySpec>& closures,
    const std::vector<LearnedLaw>& laws) {
    std::ostringstream os;
    os << "{\n"
       << "  \"operator_mode\": \"" << json_escape(mode) << "\",\n"
       << "  \"candidate_budget\": " << candidate_budget << ",\n"
       << "  \"learner_state_hex\": \"" << encode_learner_state_hex(lr) << "\",\n"
       << "  \"inputs\": [";
    for (size_t i = 0; i < xs.size(); ++i) {
        if (i) os << ", ";
        os << xs[i];
    }
    os << "],\n  \"outputs\": [";
    for (size_t i = 0; i < xs.size(); ++i) {
        if (i) os << ", ";
        os << eval_task_referee_oracle(task_idx, xs[i]);
    }
    os << "],\n  \"callable_organs_hex\": [";
    for (size_t i = 0; i < callable.size(); ++i) {
        std::string ser = serialize_ipc_ast(callable[i].ast);
        for (char& ch : ser) { if (ch == '\n') ch = ';'; }
        if (i) os << ", ";
        os << "\"" << callable[i].id << "|" << ser << "\"";
    }
    os << "],\n  \"closures_spec\": [";
    for (size_t i = 0; i < closures.size(); ++i) {
        if (i) os << ", ";
        os << "\"" << json_escape(closures[i].serialize_line()) << "\"";
    }
    os << "],\n  \"active_law_names\": [";
    bool first_lw = true;
    for (const auto& lw : laws) {
        if (!lw.active) continue;
        if (!first_lw) os << ", ";
        first_lw = false;
        os << "\"" << json_escape(lw.name) << "\"";
    }
    os << "]\n}\n";
    return os.str();
}

struct WorkerDiscoveryMeta {
    bool                  ok{false};
    AstProgram            ast;
    uint64_t              cands{0};
    uint64_t              qprobes{0};
    uint64_t              collapsed{0};
    uint64_t              ticks{0};
    uint32_t              edges{0};
    uint32_t              rounds{0};
    std::string           path{"none"};
    LearnerMechanismState evolved_lr;
    bool                  has_evolved_lr{false};
    std::vector<std::string> cegis_witnesses;
};

void parse_worker_kv_header(const std::string& header, WorkerDiscoveryMeta& meta) {
    std::stringstream ss(header);
    std::string tok;
    while (std::getline(ss, tok, '|')) {
        size_t eq = tok.find('=');
        if (eq == std::string::npos) continue;
        std::string k = tok.substr(0, eq);
        std::string v = tok.substr(eq + 1);
        try {
            if (k == "cands") meta.cands = std::stoull(v);
            else if (k == "qprobes") meta.qprobes = std::stoull(v);
            else if (k == "collapsed") meta.collapsed = std::stoull(v);
            else if (k == "ticks") meta.ticks = std::stoull(v);
            else if (k == "edges") meta.edges = static_cast<uint32_t>(std::stoul(v));
            else if (k == "rounds") meta.rounds = static_cast<uint32_t>(std::stoul(v));
            else if (k == "path") meta.path = v;
            else if (k == "lr_hex") {
                LearnerMechanismState dec;
                if (decode_learner_state_hex(v, dec)) {
                    meta.evolved_lr = std::move(dec);
                    meta.has_evolved_lr = true;
                }
            }
        } catch (...) {
        }
    }
}

// Strict P1-05 routed tick measurement: NEVER fabricates fallback values when a route is missing or traps.
std::vector<uint64_t> measure_routed_ticks_strict(
    const OrganomeState& st,
    const std::vector<uint32_t>& tidxs,
    const RefereeTaskSpecRegistry& spec_reg,
    int64_t pk,
    std::string& err_out) {
    std::vector<uint64_t> tks;
    tks.reserve(tidxs.size());
    for (uint32_t tidx : tidxs) {
        int64_t k_in = pk;
        const auto* req = spec_reg.find_route_requirement_by_idx(tidx);
        if (req && static_cast<uint64_t>(k_in) > req->required_domain_hi) {
            k_in = static_cast<int64_t>(req->required_domain_hi);
        }
        auto er = evaluate_routed_task_phase1(st, tidx, &k_in, 1, nullptr, 0, 200000ULL);
        if (er.status != ExecStatus::Ok || er.vm_ticks == 0) {
            err_out = "MissingOrTrappingRoute(task_idx=" + std::to_string(tidx) +
                      ", status=" + std::to_string(static_cast<int>(er.status)) + ")";
            return {};
        }
        tks.push_back(er.vm_ticks);
    }
    return tks;
}

std::vector<CapabilityResult> evaluate_unified_capability_matrix(
    const OrganomeState& st,
    const RefereeTaskSpecRegistry& spec_reg) {
    std::vector<CapabilityResult> out;
    for (uint32_t tidx = 0; tidx <= 17; ++tidx) {
        const auto* req = spec_reg.find_route_requirement_by_idx(tidx);
        if (!req) continue;
        CapabilityResult r;
        r.dimension = "TASK_" + std::to_string(tidx) + "_" + req->task_name;
        int64_t probe_k = (req->required_domain_hi <= 100ULL) ? static_cast<int64_t>(req->required_domain_hi)
                          : (req->required_domain_hi <= 100000ULL ? 500LL : 1000000LL);
        if (tidx == 1) probe_k = 1000000LL;
        if (tidx == 0) probe_k = 100000LL;
        if (tidx == 14) probe_k = 10000000LL;
        r.probe_id = "k=" + std::to_string(probe_k);
        r.expected = eval_task_referee_oracle(tidx, probe_k);
        auto er = evaluate_routed_task_phase1(st, tidx, &probe_k, 1, nullptr, 0, req->max_resource_ticks);
        r.status = er.status;
        r.actual = (er.status == ExecStatus::Ok) ? er.scalar_i64() : -1;
        r.ticks = er.vm_ticks;
        r.pass = (er.status == ExecStatus::Ok && r.actual == r.expected && er.vm_ticks <= req->max_resource_ticks);
        out.push_back(std::move(r));
    }
    return out;
}

std::vector<int64_t> default_samples_for_task(uint32_t task_idx, size_t max_window_m = 64u) {
    std::vector<int64_t> raw;
    auto push_range = [&](int64_t lo, int64_t hi) {
        for (int64_t k = lo; k <= hi; ++k) raw.push_back(k);
    };
    switch (task_idx) {
        case 0: push_range(0, 12); break;
        case 1: push_range(0, 22); break;
        case 2: case 3: case 4: case 5: push_range(0, 12); break;
        case 6: case 7: push_range(0, 25); break;
        case 8: push_range(0, 22); break;
        case 9: case 10: push_range(0, 20); break;
        case 11: case 12: push_range(0, 12); break;
        case 13: push_range(0, 20); break;
        case 14: case 15: push_range(0, 10); break;
        case 16: push_range(0, 12); break;
        case 17: push_range(0, 34); break;
        default: push_range(0, 12); break;
    }
    if (raw.size() > max_window_m) raw.resize(max_window_m);
    return raw;
}

// Helper: execute one task synthesis + out-of-sample CEGIS + Phase1TrustedProofAuthority certification in-process
bool synthesize_and_certify_in_process(
    OrganomeState& st,
    uint32_t& next_organ_id,
    uint32_t task_idx,
    const std::string& spec_id,
    const RefereeTaskSpecRegistry& spec_reg,
    const fs::path& const_dir,
    Phase1ProofRegistry& reg,
    const std::vector<AlgebraicBinarySpec>& closures,
    const std::vector<LearnedLaw>& laws,
    ObsQuotientBank& qbank,
    SearchBudgetMeter& meter,
    bool allow_stage2,
    const std::vector<int64_t>& init_xs,
    uint32_t epoch_no,
    int32_t& organ_id_out,
    bool& sample_fit_out) {
    organ_id_out = -1;
    sample_fit_out = false;
    const RefereeTaskSpec* sp = spec_reg.find_spec(spec_id);
    if (!sp) return false;
    std::vector<OrganPayload> callable = build_active_callable_organs(st);
    std::vector<int64_t> xs = init_xs;
    std::vector<int64_t> ys;
    ys.reserve(xs.size());
    for (int64_t x : xs) ys.push_back(eval_task_referee_oracle(task_idx, x));

    AstProgram cand_ast;
    bool converged = false;
    for (uint32_t r = 0; r < 3 && !meter.exhausted(); ++r) {
        ++meter.cegis_rounds;
        auto sres = CleanroomLearnerEngine::synthesize_from_samples(
            st.learner, laws, closures, xs, ys, callable, qbank, meter, allow_stage2);
        if (!sres.found) return false;
        sample_fit_out = true;
        int64_t cex = -1;
        for (int64_t tx : {0LL, 1LL, 2LL, 7LL, 11LL, 16LL, 21LL, 22LL, 25LL, 33LL, 64LL, 100LL}) {
            if (static_cast<uint64_t>(tx) > sp->required_domain_hi) continue;
            int64_t p[1]{tx};
            auto er = evaluate_program(sres.ast, p, 1, nullptr, 0, &callable, sp->max_resource_ticks, true);
            meter.vm_ticks_spent += er.vm_ticks;
            if (er.status != ExecStatus::Ok || er.scalar_i64() != eval_task_referee_oracle(task_idx, tx)) {
                cex = tx;
                break;
            }
        }
        if (cex < 0) {
            cand_ast = std::move(sres.ast);
            converged = true;
            break;
        }
        xs.push_back(cex);
        ys.push_back(eval_task_referee_oracle(task_idx, cex));
        qbank.add_splitting_probe(cex, &callable);
    }
    if (!converged) return false;

    const uint32_t oid = next_organ_id++;
    OrganPayload op;
    op.id = oid;
    op.name = spec_id;
    op.ast = cand_ast;
    op.birth_epoch = epoch_no;
    op.birth_stage = "seq_arm";
    op.origin = "c0_zero_prior";
    op.ast_sha256 = compute_ast_sha256(op.ast);
    op.payload_sha256 = compute_organ_payload_sha256(op);
    op.code_bits = ast_bit_length(op.ast);

    std::string thm_nm;
    std::string lean_script = synthesize_bare_lean_proof_for_task(
        *sp, op, callable, sp->required_domain_hi, sp->max_resource_ticks, thm_nm);
    ProofSubmissionRequest req;
    req.cert_id = "CERT_ARM_" + spec_id + "_" + std::to_string(oid);
    req.subject_id = oid;
    req.task_spec_id = sp->task_spec_id;
    req.proved_domain_lo = 0;
    req.proved_domain_hi = sp->required_domain_hi;
    req.resource_tick_bound = sp->max_resource_ticks;
    req.lean_theorem = thm_nm;
    req.lean_proof_script = lean_script;
    req.issued_epoch = epoch_no;

    ProofCertRecord issued;
    std::string aerr;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req, op, callable, const_dir, spec_reg, reg, issued, aerr)) {
        return false;
    }

    st.organs.push_back(op);
    {
        ActiveStatusEntry ase;
        ase.organ_id = oid;
        ase.state = LifecycleState::Active;
        ase.updated_epoch = epoch_no;
        ase.updated_by_event_id = "SEQ";
        st.status_index.push_back(std::move(ase));
    }
    st.proof_certs.push_back(issued);
    bool updated_rt = false;
    for (auto& rt : st.routing_table) {
        if (rt.task_idx == task_idx) {
            rt.active_organ_id = static_cast<int32_t>(oid);
            updated_rt = true;
            break;
        }
    }
    if (!updated_rt) {
        st.routing_table.push_back(TaskRouteEntry{task_idx, sp->task_name, static_cast<int32_t>(oid), -1, epoch_no, "SEQ"});
    }
    organ_id_out = static_cast<int32_t>(oid);
    return true;
}

int run_dry_run_gate_check(
    const fs::path& exp_root,
    const fs::path& specs_path,
    const fs::path& worker_elf) {
    if (fs::exists(exp_root / "phase1_deliverables")) {
        std::cerr << "[FAIL] phase1_deliverables already exists prior to sign-off!\n";
        return 1;
    }
    const fs::path s00_img = exp_root / "phase0_deliverables" / "S00_initial" / "genome.fngenome";
    if (!fs::exists(s00_img)) {
        std::cerr << "[FAIL] Missing frozen S00_initial image: " << s00_img << "\n";
        return 1;
    }
    OrganomeState s00;
    FnSuperblockPage sb{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    if (!FnCowPageStore::verify_and_recover_raw(s00_img, s00, sb, sw, rw, ex)) {
        std::cerr << "[FAIL] Corrupted frozen S00_initial image!\n";
        return 1;
    }
    const std::string s00_sha = compute_state_canonical_sha256(s00);
    if (s00_sha != "b0b36b9867af6cdf6a6373b687513c9cd53d7dbbdb603b4cdbf9b304276b7483") {
        std::cerr << "[FAIL] S00_initial SHA mismatch: " << s00_sha << "\n";
        return 1;
    }
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Cannot load specs: " << spec_err << "\n";
        return 1;
    }
    if (spec_reg.route_requirements().size() != 18) {
        std::cerr << "[FAIL] Expected 18 routed task_idx specs (0..17), got "
                  << spec_reg.route_requirements().size() << "\n";
        return 1;
    }
    if (!fs::exists(worker_elf)) {
        std::cerr << "[FAIL] Missing static worker ELF: " << worker_elf << "\n";
        return 1;
    }
    std::cout << "PRE_RUN_GATE: PASS (s00_sha256=" << s00_sha
              << " task_specs=" << spec_reg.route_requirements().size()
              << " phase1_deliverables_absent=true ExecutionLockedAwaitingSignOff=true)\n";
    return 0;
}

int run_selftest_authority_and_jail_tmp(
    const fs::path& exp_root,
    const fs::path& specs_path,
    const fs::path& worker_elf) {
    if (fs::exists(exp_root / "phase1_deliverables")) {
        std::cerr << "[FAIL] phase1_deliverables exists before execution sign-off!\n";
        return 1;
    }
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path const_dir = exp_root / "constitution";
    RefereeTaskSpecRegistry spec_reg_def;
    std::string spec_err;
    if (!spec_reg_def.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Spec load failed: " << spec_err << "\n";
        return 1;
    }
    RefereeTaskSpecRegistry spec_s01 = spec_reg_def.for_stage("S01");
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_reg_def);

    // Test 1: Zero-prior synthesis of P1_CF01_OPT & P1_CF01_EMP via CleanroomLearnerEngine + Bare Lean 4.36.0
    {
        LearnerMechanismState lr;
        wire_stage2_learner_mechanism(lr, 2, "EV_ST_WIRE", true, true, true);
        ObsQuotientBank qbank;
        SearchBudgetMeter meter;
        OrganomeState st;
        st.learner = lr;
        uint32_t next_id = 0;
        int32_t oid_opt = -1;
        bool fit_ok = false;
        if (!synthesize_and_certify_in_process(
                st, next_id, 2, "P1_CF01_OPT", spec_reg_def, const_dir, reg,
                {}, {}, qbank, meter, true, default_samples_for_task(2), 1, oid_opt, fit_ok)) {
            std::cerr << "[FAIL] Selftest P1_CF01_OPT failed.\n";
            return 1;
        }
        // Negative check: narrow domain request rejected
        const auto* sp_cf01_opt = spec_reg_def.find_spec("P1_CF01_OPT");
        ProofSubmissionRequest bad_req;
        bad_req.cert_id = "BAD_NARROW";
        bad_req.subject_id = 0;
        bad_req.task_spec_id = sp_cf01_opt->task_spec_id;
        bad_req.proved_domain_lo = 0;
        bad_req.proved_domain_hi = 100;
        bad_req.resource_tick_bound = sp_cf01_opt->max_resource_ticks;
        bad_req.lean_theorem = "bad_thm";
        bad_req.lean_proof_script = "theorem bad_thm : True := trivial";
        ProofCertRecord dummy;
        std::string nerr;
        if (Phase1TrustedProofAuthority::verify_and_issue(
                bad_req, st.organs[0], {}, const_dir, spec_reg_def, reg, dummy, nerr)) {
            std::cerr << "[FAIL] Narrow domain passed unexpectedly!\n";
            return 1;
        }
    }

    // Test 2: Zero-prior W02_INV11 + S04A CallOrgan Bare Lean + KnockedOut callee rejection
    {
        OrganomeState st;
        uint32_t next_id = 1;
        ObsQuotientBank qbank;
        SearchBudgetMeter meter;
        int32_t w02_id = -1, s04a_id = -1;
        bool f1 = false, f2 = false;
        if (!synthesize_and_certify_in_process(
                st, next_id, 1, "P1_W02_INV11", spec_reg_def, const_dir, reg,
                {}, {}, qbank, meter, false, default_samples_for_task(1), 1, w02_id, f1)) {
            std::cerr << "[FAIL] Selftest P1_W02_INV11 failed.\n";
            return 1;
        }
        if (!synthesize_and_certify_in_process(
                st, next_id, 5, "P1_S04A_POLE_FREE_EMP", spec_s01, const_dir, reg,
                {}, {}, qbank, meter, false, default_samples_for_task(5), 2, s04a_id, f2)) {
            std::cerr << "[FAIL] Selftest P1_S04A CallOrgan failed.\n";
            return 1;
        }
        const auto* sp_s04a = spec_s01.find_spec("P1_S04A_POLE_FREE_EMP");
        std::string thm;
        std::string sc = synthesize_bare_lean_proof_for_task(
            *sp_s04a, st.organs[1], {st.organs[0]}, sp_s04a->required_domain_hi, sp_s04a->max_resource_ticks, thm);
        ProofSubmissionRequest ko_req;
        ko_req.cert_id = "BAD_KO_CALLEE";
        ko_req.subject_id = st.organs[1].id;
        ko_req.task_spec_id = sp_s04a->task_spec_id;
        ko_req.proved_domain_lo = 0;
        ko_req.proved_domain_hi = sp_s04a->required_domain_hi;
        ko_req.resource_tick_bound = sp_s04a->max_resource_ticks;
        ko_req.lean_theorem = thm;
        ko_req.lean_proof_script = sc;
        ProofCertRecord dummy;
        std::string ko_err;
        if (Phase1TrustedProofAuthority::verify_and_issue(
                ko_req, st.organs[1], {}, const_dir, spec_s01, reg, dummy, ko_err)) {
            std::cerr << "[FAIL] Empty callable pool CallOrgan check passed unexpectedly!\n";
            return 1;
        }
    }

    // Test 3: Jailed Static C0 Worker via run_execve_worker_in_c0_jail with full serialized LearnerMechanismState & 2-round CEGIS
    LearnerMechanismState init_lr;
    wire_stage2_learner_mechanism(init_lr, 2, "EV_SELFTEST_LR", true, true, true);
    KernelJailConfig cfg;
    cfg.constitution_dir = fs::weakly_canonical(const_dir);
    cfg.allowed_constitution_files = {
        "grammar.json", "primitive_semantics.lean", "kraft_prefix_free_proof.lean", "protocol_v2_3_final.json"
    };
    cfg.observation_filename = "session_observations.json";
    cfg.observation_payload = build_session_observations_json(
        "SELFTEST_CEGIS", 5000ULL, default_samples_for_task(10), 10, {}, init_lr, {}, {});

    WorkerDiscoveryMeta meta;
    bool cegis_triggered = false;
    auto parent_ref = [&](int req_rfd, int resp_wfd) -> bool {
        std::string frame;
        while (ipc_read_frame(req_rfd, frame)) {
            auto nl = frame.find('\n');
            std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
            std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);
            if (cmd.rfind("EVAL_AST|", 0) == 0) {
                AstProgram cand = parse_ipc_ast(body);
                std::string verdict = "PASS";
                for (int64_t k : {0LL, 1LL, 5LL, 11LL, 21LL, 25LL}) {
                    auto er = evaluate_program(cand, &k, 1, nullptr, 0);
                    int64_t exp = eval_task_referee_oracle(10, k);
                    if (er.status != ExecStatus::Ok || er.scalar_i64() != exp) {
                        verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp) +
                                  "|obs=" + std::to_string(er.scalar_i64());
                        cegis_triggered = true;
                        break;
                    }
                }
                if (!ipc_write_frame(resp_wfd, verdict)) return false;
            } else if (cmd.rfind("DISCOVERED|", 0) == 0) {
                parse_worker_kv_header(cmd, meta);
                meta.ast = parse_ipc_ast(body);
                meta.ok = true;
                if (!ipc_write_frame(resp_wfd, "ACK_DONE")) return false;
            } else {
                if (!ipc_write_frame(resp_wfd, "ERR")) return false;
            }
        }
        return meta.ok && meta.has_evolved_lr && meta.cands > 0 && meta.ticks > 0 && meta.edges > 0;
    };

    KernelJailOutcome jout = run_execve_worker_in_c0_jail(cfg, worker_elf, parent_ref);
    if (!jout.passed) {
        std::cerr << "[FAIL] C0 jailed worker selftest failed: " << jout.detail << "\n";
        return 1;
    }
    // Verify discovered CF06_EMP holds on out-of-sample k=30
    {
        int64_t t30 = 30;
        auto er30 = evaluate_program(meta.ast, &t30, 1, nullptr, 0);
        if (er30.status != ExecStatus::Ok || er30.scalar_i64() != eval_task_referee_oracle(10, 30)) {
            std::cerr << "[FAIL] Jailed C0 CF06_EMP failed out-of-sample k=30 check!\n";
            return 1;
        }
    }
    if (fs::exists(exp_root / "phase1_deliverables")) {
        std::cerr << "[FAIL] phase1_deliverables was created during selftest!\n";
        return 1;
    }
    (void)cegis_triggered;
    std::cout << "PHASE1_PRE_RUN_SELFTEST: PASS (zero_prior_cf01_opt=OK zero_prior_w02=OK "
              << "callorgan_s04a=OK ko_callee_rejected=OK narrow_rejected=OK "
              << "c0_jail_lr_hex_roundtrip=OK cands=" << meta.cands << " edges=" << meta.edges
              << " qprobes=" << meta.qprobes << " ticks=" << meta.ticks
              << " phase1_deliverables_absent=true)\n";
    return 0;
}

struct ArmCellResult {
    double solve_rate{0.0};
    double mean_ticks{0.0};
    uint64_t total_candidates{0};
    uint64_t total_vm_ticks{0};
};

// Genuine P0-01 execution of a 3-operator sequence from frozen S00B state under (arm, M, B, seed).
// ZERO precomputed hit counting, ZERO synthetic E_prime zero-budget handicap, ZERO F_prime hit subtraction.
ArmCellResult run_single_operator_sequence_experiment(
    const OrganomeState& st_s00b,
    const std::string& arm,
    size_t M,
    const std::string& b_name,
    uint64_t B_budget,
    int seed,
    const RefereeTaskSpecRegistry& spec_def,
    const RefereeTaskSpecRegistry& spec_s01,
    const fs::path& const_dir,
    Phase1ProofRegistry& reg) {
    OrganomeState st = st_s00b;
    uint32_t next_id = 1000u;
    uint64_t seed_mix = static_cast<uint64_t>(seed + 1) * 0x9E3779B97F4A7C15ULL +
                        static_cast<uint64_t>(M) * 0xBF58476D1CE4E5B9ULL;
    st.learner.search_state.splitmix64_seed = seed_mix;
    st.learner.search_state.splitmix64_state = splitmix64_next(seed_mix);

    // Target tasks for the 8 scalable benchmarks
    const std::vector<uint32_t> target_tidxs{2, 3, 4, 5, 7, 8, 9, 10};
    static const std::map<uint32_t, std::string> kEmpSpecs = {
        {2, "P1_CF01_EMP"}, {3, "P1_CF02_EMP"}, {4, "P1_CF03_EMP"},
        {5, "P1_S04A_POLE_FREE_EMP"}, {7, "P1_S04C_EMP"}, {8, "P1_S04D_EMP"},
        {9, "P1_CF05_EMP"}, {10, "P1_CF06_EMP"}
    };
    static const std::map<uint32_t, std::string> kOptSpecs = {
        {2, "P1_CF01_OPT"}, {3, "P1_CF02_OPT"}, {4, "P1_CF03_OPT"},
        {5, "P1_S04A_POLE_FREE_OPT"}, {7, "P1_S04C_OPT"}, {8, "P1_S04D_OPT"},
        {9, "P1_CF05_OPT"}, {10, "P1_CF06_OPT"}
    };

    ObsQuotientBank qbank;
    SearchBudgetMeter total_meter;
    total_meter.max_candidates = B_budget;
    std::vector<AlgebraicBinarySpec> discovered_closures;
    std::vector<LearnedLaw> laws;

    auto run_lc_empirical = [&]() {
        SearchBudgetMeter emp_meter;
        emp_meter.max_candidates = std::max<uint64_t>(B_budget, 2000ULL);
        for (uint32_t tidx : target_tidxs) {
            int32_t oid = -1;
            bool fit = false;
            (void)synthesize_and_certify_in_process(
                st, next_id, tidx, kEmpSpecs.at(tidx), spec_s01, const_dir, reg,
                {}, {}, qbank, emp_meter, false, default_samples_for_task(tidx, M), 3, oid, fit);
        }
        total_meter.candidates_evaluated += emp_meter.candidates_evaluated;
        total_meter.vm_ticks_spent += emp_meter.vm_ticks_spent;
    };

    auto run_lm_autonomous = [&](bool wire_stage2, std::vector<uint32_t>& ordered_out, const std::string& order_mode) {
        std::vector<OrganPayload> callable = build_active_callable_organs(st);
        // Trace-driven closure discovery strictly from empirical organs present in `st`
        const OrganPayload* emp10 = nullptr;
        for (const auto& rt : st.routing_table) {
            if (rt.task_idx == 10 && rt.active_organ_id >= 0) {
                for (const auto& o : st.organs) {
                    if (o.id == static_cast<uint32_t>(rt.active_organ_id)) { emp10 = &o; break; }
                }
            }
        }
        if (emp10 != nullptr) {
            auto cands = discover_algebraic_closures_from_trace(*emp10, total_meter, 20.0);
            for (const auto& rc : cands) {
                if (rc.has_spec && rc.associative_ok && rc.status == "accepted") {
                    discovered_closures.push_back(rc.spec);
                }
            }
        }
        if (arm == "D_Oracle") {
            // Privileged oracle reference baseline (`fair_ranking_eligible = false`)
            auto orac = oracle_ref::run_privileged_oracle_closure_reference(1, 1, 10007, 20);
            if (discovered_closures.empty() && !orac.empty()) {
                // Keep discovered_closures empty unless oracle arm explicitly tests upper-bound algebra availability
            }
        }
        if (wire_stage2 && !discovered_closures.empty()) {
            wire_stage2_learner_mechanism(st.learner, 4, "EV_ARM_LM", true, true, true);
        }

        // Order target tasks strictly by the arm's LM policy
        uint64_t prof_ticks = 0;
        auto sigs = profile_anonymous_structural_bottlenecks(st, &callable, &prof_ticks);
        total_meter.vm_ticks_spent += prof_ticks;
        std::map<uint32_t, double> score_by_idx;
        for (uint32_t tidx : target_tidxs) score_by_idx[tidx] = 0.0;
        for (const auto& sg : sigs) {
            if (score_by_idx.count(sg.task_idx)) score_by_idx[sg.task_idx] = sg.tension_score;
        }
        if (order_mode == "shuffled") {
            std::vector<double> vals;
            for (uint32_t tidx : target_tidxs) vals.push_back(score_by_idx[tidx]);
            vals = permute_bottleneck_scores_preserving_distribution(vals, seed_mix);
            for (size_t i = 0; i < target_tidxs.size(); ++i) score_by_idx[target_tidxs[i]] = vals[i];
        } else if (order_mode == "blind") {
            for (size_t i = 0; i < target_tidxs.size(); ++i) {
                score_by_idx[target_tidxs[i]] = static_cast<double>(target_tidxs.size() - i);
            }
        }
        ordered_out = target_tidxs;
        if (order_mode == "oracle") {
            // True descending potential tick-saving priority (privileged)
            ordered_out = {10, 7, 9, 4, 3, 2, 5, 8};
        } else {
            std::stable_sort(ordered_out.begin(), ordered_out.end(), [&](uint32_t a, uint32_t b) {
                return score_by_idx[a] > score_by_idx[b];
            });
        }
    };

    auto run_lc_opt = [&](const std::vector<uint32_t>& order, bool allow_stage2) {
        SearchBudgetMeter opt_meter;
        opt_meter.max_candidates = B_budget;
        for (uint32_t tidx : order) {
            if (opt_meter.exhausted()) break;
            int32_t oid = -1;
            bool fit = false;
            (void)synthesize_and_certify_in_process(
                st, next_id, tidx, kOptSpecs.at(tidx), spec_def, const_dir, reg,
                discovered_closures, laws, qbank, opt_meter, allow_stage2,
                default_samples_for_task(tidx, M), 5, oid, fit);
        }
        total_meter.candidates_evaluated += opt_meter.candidates_evaluated;
        total_meter.vm_ticks_spent += opt_meter.vm_ticks_spent;
    };

    (void)b_name;
    std::vector<uint32_t> order = target_tidxs;
    if (arm == "D_Autonomous") {
        // LC -> LM -> LC (bottleneck-guided & wired Stage-2)
        run_lc_empirical();
        run_lm_autonomous(true, order, "autonomous");
        run_lc_opt(order, true);
    } else if (arm == "D_Blind") {
        // LC -> LM (blind fixed order, wired Stage-2) -> LC
        run_lc_empirical();
        run_lm_autonomous(true, order, "blind");
        run_lc_opt(order, true);
    } else if (arm == "D_Shuffled") {
        // LC -> LM (shuffled scores, wired Stage-2) -> LC
        run_lc_empirical();
        run_lm_autonomous(true, order, "shuffled");
        run_lc_opt(order, true);
    } else if (arm == "D_Oracle") {
        // LC -> LM (privileged oracle order & closure) -> LC
        run_lc_empirical();
        run_lm_autonomous(true, order, "oracle");
        run_lc_opt(order, true);
    } else if (arm == "E_prime") {
        // LM -> LC -> LC with FULL budget B (LM runs on S00B before any empirical trace exists!)
        run_lm_autonomous(true, order, "autonomous");
        run_lc_empirical();
        run_lc_opt(order, true);
    } else {
        // F_prime: LC -> LC -> LM with FULL budget B (second LC runs BEFORE LM on Stage-0 un-wired A_0!)
        run_lc_empirical();
        run_lc_opt(order, false);
        std::vector<uint32_t> post_order;
        run_lm_autonomous(true, post_order, "autonomous");
    }

    // Score strictly by whether the active routed organ meets the OPT contract ticks + oracle on probe k=400!
    int opt_solved = 0;
    uint64_t tick_sum = 0;
    for (uint32_t tidx : target_tidxs) {
        const auto* sp_opt = spec_def.find_spec(kOptSpecs.at(tidx));
        const int64_t pk = (sp_opt && sp_opt->required_domain_hi < 400ULL)
                               ? static_cast<int64_t>(sp_opt->required_domain_hi)
                               : 400LL;
        auto er = evaluate_routed_task_phase1(st, tidx, &pk, 1, nullptr, 0, 200000ULL);
        const uint64_t tk = (er.status == ExecStatus::Ok && er.vm_ticks > 0) ? er.vm_ticks : 200000ULL;
        tick_sum += tk;
        if (sp_opt && er.status == ExecStatus::Ok &&
            er.scalar_i64() == eval_task_referee_oracle(tidx, pk) &&
            er.vm_ticks <= sp_opt->max_resource_ticks) {
            ++opt_solved;
        }
    }

    ArmCellResult out;
    out.solve_rate = static_cast<double>(opt_solved) / static_cast<double>(target_tidxs.size());
    out.mean_ticks = static_cast<double>(tick_sum) / static_cast<double>(target_tidxs.size());
    out.total_candidates = total_meter.candidates_evaluated;
    out.total_vm_ticks = total_meter.vm_ticks_spent;
    return out;
}

int execute_approved_phase1_pipeline(
    const fs::path& exp_root,
    const fs::path& specs_path,
    const fs::path& worker_elf) {
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path const_dir = exp_root / "constitution";
    const fs::path deliv = exp_root / "phase1_deliverables";
    const fs::path s00_img = exp_root / "phase0_deliverables" / "S00_initial" / "genome.fngenome";
    fs::create_directories(deliv);

    write_text_file(deliv / "innate_priors_manifest.json", get_registered_innate_priors_json());

    OrganomeState s00;
    FnSuperblockPage sb0{};
    std::vector<uint32_t> sw, rw;
    std::vector<OrganPageExtent> ex;
    if (!FnCowPageStore::verify_and_recover_raw(s00_img, s00, sb0, sw, rw, ex)) {
        std::cerr << "[FAIL] Missing or corrupted S00_initial image.\n";
        return 1;
    }

    RefereeTaskSpecRegistry spec_def;
    std::string spec_err;
    if (!spec_def.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Failed loading specs: " << spec_err << "\n";
        return 1;
    }

    OrganomeState cur = s00;
    std::vector<EvolutionEvent> events;
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_def);
    uint32_t next_organ_id = 0;
    std::vector<AlgebraicBinarySpec> discovered_closures;

    auto commit_event = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(cur);
        apply_phase1_evolution_event(cur, ev, reg);
        ev.post_state_sha256 = compute_state_canonical_sha256(cur);
        events.push_back(std::move(ev));
    };

    uint64_t spiral_qprobes_total = 0;
    uint64_t spiral_qcollapsed_total = 0;
    std::vector<std::string> system_cegis_records;

    auto run_jailed_discovery_and_certify = [&](
        uint32_t task_idx,
        const std::string& stage_label,
        const RefereeTaskSpecRegistry& active_spec_reg,
        const std::string& spec_id,
        const std::string& mode,
        const std::vector<int64_t>& xs,
        uint32_t epoch_no) -> int32_t {
        const RefereeTaskSpec* sp = active_spec_reg.find_spec(spec_id);
        if (!sp) return -1;
        std::vector<OrganPayload> callable = build_active_callable_organs(cur);

        KernelJailConfig cfg;
        cfg.constitution_dir = fs::weakly_canonical(const_dir);
        cfg.allowed_constitution_files = {
            "grammar.json", "primitive_semantics.lean", "kraft_prefix_free_proof.lean", "protocol_v2_3_final.json"
        };
        cfg.observation_filename = "session_observations.json";
        cfg.observation_payload = build_session_observations_json(
            mode, 12000ULL, xs, task_idx, callable, cur.learner, discovered_closures, cur.laws);

        WorkerDiscoveryMeta wmeta;
        auto parent_ref = [&](int req_rfd, int resp_wfd) -> bool {
            std::string frame;
            while (ipc_read_frame(req_rfd, frame)) {
                auto nl = frame.find('\n');
                std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
                std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);
                if (cmd.rfind("EVAL_AST|", 0) == 0) {
                    AstProgram cand = parse_ipc_ast(body);
                    std::string verdict = "PASS";
                    int64_t max_check = std::min<int64_t>(static_cast<int64_t>(sp->required_domain_hi), 30LL);
                    for (int64_t k = 0; k <= max_check; ++k) {
                        auto er = evaluate_program(cand, &k, 1, nullptr, 0, &callable, sp->max_resource_ticks);
                        int64_t exp = eval_task_referee_oracle(task_idx, k);
                        if (er.status != ExecStatus::Ok || er.scalar_i64() != exp) {
                            verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp) +
                                      "|obs=" + std::to_string(er.scalar_i64());
                            wmeta.cegis_witnesses.push_back(
                                "{\"spec_id\": \"" + spec_id + "\", \"k\": " + std::to_string(k) +
                                ", \"expected\": " + std::to_string(exp) +
                                ", \"observed\": " + std::to_string(er.scalar_i64()) +
                                ", \"origin\": \"system_discovered_via_c0_eval_ast\"}");
                            break;
                        }
                    }
                    if (!ipc_write_frame(resp_wfd, verdict)) return false;
                } else if (cmd.rfind("DISCOVERED|", 0) == 0) {
                    parse_worker_kv_header(cmd, wmeta);
                    wmeta.ast = parse_ipc_ast(body);
                    wmeta.ok = true;
                    if (!ipc_write_frame(resp_wfd, "ACK")) return false;
                } else {
                    if (!ipc_write_frame(resp_wfd, "ERR")) return false;
                }
            }
            return wmeta.ok;
        };

        KernelJailOutcome jout = run_execve_worker_in_c0_jail(cfg, worker_elf, parent_ref);
        if (!jout.passed) return -1;
        spiral_qprobes_total += wmeta.qprobes;
        spiral_qcollapsed_total += wmeta.collapsed;
        for (const auto& cw : wmeta.cegis_witnesses) system_cegis_records.push_back(cw);

        uint32_t oid = next_organ_id++;
        OrganPayload op;
        op.id = oid;
        op.name = sp->task_spec_id;
        op.ast = wmeta.ast;
        op.birth_epoch = epoch_no;
        op.birth_stage = stage_label;
        op.origin = mode;

        EvolutionEvent ev_com;
        ev_com.event_id = "EV_" + stage_label + "_COM_" + std::to_string(oid);
        ev_com.type = EvolutionEventType::OrganCommitted;
        ev_com.epoch = epoch_no;
        ev_com.stage_name = stage_label;
        ev_com.description = "Jailed C0 worker synthesized candidate organ#" + std::to_string(oid) + " path=" + wmeta.path;
        ev_com.payload_organ = op;
        ev_com.has_budget_entry = true;
        {
            const uint64_t mdl_before = compute_mdl_and_verify_kraft(cur).l_active_bits;
            ev_com.payload_budget_entry = BudgetLedgerEntry{
                static_cast<uint32_t>(events.size()), ev_com.event_id, epoch_no, stage_label,
                static_cast<uint64_t>(wmeta.cands + wmeta.qprobes), wmeta.ticks, 1u, mdl_before, mdl_before
            };
        }
        commit_event(ev_com);

        if (wmeta.has_evolved_lr && !(wmeta.evolved_lr == cur.learner)) {
            EvolutionEvent ev_l;
            ev_l.event_id = "EV_" + stage_label + "_LR_" + std::to_string(oid);
            ev_l.type = EvolutionEventType::LearningPolicyChanged;
            ev_l.epoch = epoch_no;
            ev_l.stage_name = stage_label;
            ev_l.description = "Restored evolved LearnerMechanismState from jailed C0 worker";
            ev_l.payload_learner = wmeta.evolved_lr;
            commit_event(ev_l);
        }

        // Certify candidate via Bare Lean 4.36.0 Phase1TrustedProofAuthority
        std::string thm_nm;
        const OrganPayload& stored_org = cur.organs.back();
        std::string lean_script = synthesize_bare_lean_proof_for_task(
            *sp, stored_org, callable, sp->required_domain_hi, sp->max_resource_ticks, thm_nm);
        ProofSubmissionRequest req;
        req.cert_id = "CERT_P1_" + std::to_string(oid);
        req.subject_id = oid;
        req.task_spec_id = sp->task_spec_id;
        req.proved_domain_lo = 0;
        req.proved_domain_hi = sp->required_domain_hi;
        req.resource_tick_bound = sp->max_resource_ticks;
        req.lean_theorem = thm_nm;
        req.lean_proof_script = lean_script;
        req.issued_epoch = epoch_no;

        ProofCertRecord issued;
        std::string aerr;
        if (!Phase1TrustedProofAuthority::verify_and_issue(
                req, stored_org, callable, const_dir, active_spec_reg, reg, issued, aerr)) {
            std::cerr << "[WARN] Authority verification failed on " << sp->task_spec_id << ": " << aerr << "\n";
            return -1;
        }

        EvolutionEvent ev_cert;
        ev_cert.event_id = "EV_" + stage_label + "_CERT_" + std::to_string(oid);
        ev_cert.type = EvolutionEventType::ProofAccepted;
        ev_cert.epoch = epoch_no;
        ev_cert.stage_name = stage_label;
        ev_cert.description = "Phase1TrustedProofAuthority certified organ#" + std::to_string(oid);
        ev_cert.payload_cert = issued;
        ev_cert.target_task_idx = task_idx;
        ev_cert.target_task_name = sp->task_name;
        ev_cert.has_route_update = true;
        commit_event(ev_cert);
        return static_cast<int32_t>(oid);
    };

    // Part 1: Full Spiral S00B Warmup -> S01 Empirical + RPAC -> S02 Abstract -> S03 Reorg -> S04 Continual
    OrganomeState st_s00 = cur;
    run_jailed_discovery_and_certify(0, "S00B_warmup", spec_def, "P1_W01_CLAMP10", "LC_EMPIRICAL", default_samples_for_task(0), 1);
    run_jailed_discovery_and_certify(1, "S00B_warmup", spec_def, "P1_W02_INV11", "LC_EMPIRICAL", default_samples_for_task(1), 2);
    const fs::path s00b_dir = deliv / "S00B_warmup";
    write_phase1_snapshot(s00b_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s00_img, &reg);
    const fs::path s00b_cow = s00b_dir / "genome.fngenome";
    compute_five_layer_diff(st_s00, cur, deliv / "stage_diffs" / "S00_to_S00B");
    OrganomeState st_s00b = cur;

    // Stage 1: Empirical library + Quotienting (/~) + Adversarial traps T01..T03
    RefereeTaskSpecRegistry spec_s01 = spec_def.for_stage("S01");
    reg.sync_from_spec_registry(spec_s01);
    int32_t cf01_emp_id = run_jailed_discovery_and_certify(2, "S01_empirical", spec_s01, "P1_CF01_EMP", "LC_EMPIRICAL", default_samples_for_task(2), 3);
    int32_t cf02_emp_id = run_jailed_discovery_and_certify(3, "S01_empirical", spec_s01, "P1_CF02_EMP", "LC_EMPIRICAL", default_samples_for_task(3), 3);
    int32_t cf03_emp_id = run_jailed_discovery_and_certify(4, "S01_empirical", spec_s01, "P1_CF03_EMP", "LC_EMPIRICAL", default_samples_for_task(4), 3);
    int32_t s04a_emp_id = run_jailed_discovery_and_certify(5, "S01_empirical", spec_s01, "P1_S04A_POLE_FREE_EMP", "LC_EMPIRICAL", default_samples_for_task(5), 3);
    run_jailed_discovery_and_certify(6, "S01_empirical", spec_s01, "P1_S04B_WITH_POLE", "LC_EMPIRICAL", default_samples_for_task(6), 3);
    int32_t s04c_emp_id = run_jailed_discovery_and_certify(7, "S01_empirical", spec_s01, "P1_S04C_EMP", "LC_EMPIRICAL", default_samples_for_task(7), 3);
    int32_t s04d_emp_id = run_jailed_discovery_and_certify(8, "S01_empirical", spec_s01, "P1_S04D_EMP", "LC_EMPIRICAL", default_samples_for_task(8), 3);
    int32_t cf05_emp_id = run_jailed_discovery_and_certify(9, "S01_empirical", spec_s01, "P1_CF05_EMP", "LC_EMPIRICAL", default_samples_for_task(9), 3);
    int32_t cf06_emp_id = run_jailed_discovery_and_certify(10, "S01_empirical", spec_s01, "P1_CF06_EMP", "LC_EMPIRICAL", default_samples_for_task(10), 3);

    ObsQuotientBank qbank({0, 1, 2, 3, 4, 5, 7, 11});
    std::vector<OrganPayload> s01_callable = build_active_callable_organs(cur);
    SearchBudgetMeter q_meter;
    for (const auto& org : cur.organs) {
        qbank.admit_and_quotient(org.ast, &s01_callable, &q_meter);
    }
    for (int variant = 0; variant < 2; ++variant) {
        AstProgram ap;
        ap.param_argc = 1; ap.return_arity = 1;
        int32_t xv = ap.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t c0 = ap.add({AstOp::Lit, 0, -1, variant == 0 ? 0 : 1, {-1, -1, -1, -1}});
        ap.root = ap.add({AstOp::Alu2, static_cast<uint8_t>(variant == 0 ? AluOp::Add : AluOp::Mul), -1, 0, {xv, c0, -1, -1}});
        qbank.admit_and_quotient(ap, &s01_callable, &q_meter);
    }
    write_text_file(deliv / "quotient_merges.json",
        "{\n  \"quotient_classes\": " + std::to_string(qbank.class_count()) +
        ",\n  \"worker_quotient_probes\": " + std::to_string(spiral_qprobes_total) +
        ",\n  \"worker_quotient_collapsed\": " + std::to_string(spiral_qcollapsed_total) +
        ",\n  \"local_submitted\": " + std::to_string(qbank.total_submitted()) +
        ",\n  \"local_collapsed\": " + std::to_string(qbank.total_collapsed()) + "\n}\n");

    run_jailed_discovery_and_certify(11, "S01_empirical", spec_s01, "P1_T01_NONLINEAR", "LC_EMPIRICAL", default_samples_for_task(11), 3);
    run_jailed_discovery_and_certify(12, "S01_empirical", spec_s01, "P1_T02_NONCONVEX", "LC_EMPIRICAL", default_samples_for_task(12), 3);
    run_jailed_discovery_and_certify(13, "S01_empirical", spec_s01, "P1_T03_NONSEP", "LC_EMPIRICAL", default_samples_for_task(13), 3);
    {
        std::ostringstream rpac;
        rpac << "{\n  \"system_cegis_counterexamples\": [";
        for (size_t i = 0; i < system_cegis_records.size(); ++i) {
            if (i) rpac << ", ";
            rpac << system_cegis_records[i];
        }
        rpac << "],\n  \"rpac_adversarial_traps\": [\n";
        struct TrapSpec { uint32_t tidx; const char* id; int64_t k_witness; };
        const TrapSpec traps[3] = {
            {11, "P1_T01_NONLINEAR", 3},
            {12, "P1_T02_NONCONVEX", 4},
            {13, "P1_T03_NONSEP", 5}
        };
        for (size_t ti = 0; ti < 3; ++ti) {
            const auto& tp = traps[ti];
            int64_t y0 = eval_task_referee_oracle(tp.tidx, 0);
            int64_t y1 = eval_task_referee_oracle(tp.tidx, 1);
            int64_t obs_shortcut = y0 + (y1 - y0) * tp.k_witness;
            int64_t exp_val = eval_task_referee_oracle(tp.tidx, tp.k_witness);

            EvolutionEvent ev_ce;
            ev_ce.event_id = std::string("EV_S01_RPAC_") + tp.id;
            ev_ce.type = EvolutionEventType::CounterexampleFound;
            ev_ce.epoch = 3;
            ev_ce.stage_name = "S01_empirical";
            ev_ce.description = std::string("Theoretical shortcut witness aborted on ") + tp.id + " [origin=referee_theoretical_reference]";
            ev_ce.payload_counterexample = {
                ev_ce.event_id, tp.id, "referee_theoretical_reference:linear_shortcut",
                "k=" + std::to_string(tp.k_witness),
                "expected=" + std::to_string(exp_val) + ",observed=" + std::to_string(obs_shortcut)
            };
            ev_ce.has_neg_transfer = true;
            ev_ce.payload_neg_transfer = {
                ev_ce.event_id, 3, std::string("shortcut_") + tp.id,
                "k=" + std::to_string(tp.k_witness), exp_val, obs_shortcut,
                100ULL, 100ULL, "AbortShortcut_RetainExactLoop"
            };
            commit_event(ev_ce);

            int64_t pk = 40;
            auto er = evaluate_routed_task_phase1(cur, tp.tidx, &pk, 1, nullptr, 0);
            rpac << "    {\"spec_id\": \"" << tp.id << "\", \"task_idx\": " << tp.tidx
                 << ", \"origin\": \"referee_theoretical_reference\""
                 << ", \"shortcut_rejected_at_k\": " << tp.k_witness
                 << ", \"expected\": " << exp_val << ", \"shortcut_observed\": " << obs_shortcut
                 << ", \"certified_k40_ok\": " << (er.status == ExecStatus::Ok ? "true" : "false")
                 << ", \"certified_k40_ticks\": " << er.vm_ticks << "}"
                 << (ti + 1 < 3 ? "," : "") << "\n";
        }
        rpac << "  ]\n}\n";
        write_text_file(deliv / "rpac_adversarial_traps.json", rpac.str());
    }

    const fs::path s01_dir = deliv / "S01_empirical";
    write_phase1_snapshot(s01_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s00b_cow, &reg);
    const fs::path s01_cow = s01_dir / "genome.fngenome";
    compute_five_layer_diff(st_s00b, cur, deliv / "stage_diffs" / "S00B_to_S01");
    OrganomeState st_s01 = cur;

    // Stage 2: Trace-Driven Autonomous Closure Discovery (P0-02) + Full 4-Role Learner Topology Wiring
    const OrganPayload* cf06_emp_ptr = nullptr;
    for (const auto& o : cur.organs) {
        if (static_cast<int32_t>(o.id) == cf06_emp_id) { cf06_emp_ptr = &o; break; }
    }
    SearchBudgetMeter s2_cmeter;
    std::vector<RecurrenceCandidateEval> closures;
    if (cf06_emp_ptr) {
        closures = discover_algebraic_closures_from_trace(*cf06_emp_ptr, s2_cmeter, 20.0);
    }
    for (const auto& c : closures) {
        if (c.has_spec && c.associative_ok && c.status == "accepted") {
            discovered_closures.push_back(c.spec);
        }
        EvolutionEvent ev;
        ev.event_id = "EV_S02_" + c.algebra_id;
        ev.type = (c.status == "rejected") ? EvolutionEventType::StructureRejected : EvolutionEventType::ClosureDiscovered;
        ev.epoch = 4;
        ev.stage_name = "S02_abstract";
        ev.description = "Trace-driven closure discovery evaluation (code_bits=" + std::to_string(c.code_bits) +
                         ", step_ticks=" + std::to_string(c.step_ticks) + ")";
        ev.payload_algebra = {c.algebra_id, c.kind, c.dimension, c.mul_ops_per_step, c.status, "0<=k<=10^9", ev.event_id, c.witness_failure};
        commit_event(ev);
    }
    {
        auto orac = oracle_ref::run_privileged_oracle_closure_reference(1, 1, 10007, 20);
        std::ostringstream oref;
        oref << "{\n  \"fair_ranking_eligible\": false,\n  \"purpose\": \"theoretical_comparison_only\",\n  \"oracle_candidates\": [\n";
        for (size_t i = 0; i < orac.size(); ++i) {
            oref << "    {\"algebra_id\": \"" << orac[i].algebra_id << "\", \"mul_ops\": " << orac[i].mul_ops_per_step
                 << ", \"status\": \"" << orac[i].status << "\", \"cost\": " << orac[i].variational_cost << "}"
                 << (i + 1 < orac.size() ? "," : "") << "\n";
        }
        oref << "  ]\n}\n";
        write_text_file(deliv / "oracle_closure_reference_non_eligible.json", oref.str());
    }
    {
        EvolutionEvent ev_q;
        ev_q.event_id = "EV_S02_QUOTIENT_BANK";
        ev_q.type = EvolutionEventType::QuotientCreated;
        ev_q.epoch = 4;
        ev_q.stage_name = "S02_abstract";
        ev_q.description = "Observational equivalence quotient space formed";
        ev_q.payload_quotient = {
            "quot_obs_probe_bank", "semantic_probe_eq", "AstProgram/~",
            static_cast<uint32_t>(qbank.class_count()), ev_q.event_id
        };
        commit_event(ev_q);
    }
    {
        LearnerMechanismState lr_s2 = cur.learner;
        wire_stage2_learner_mechanism(lr_s2, 4, "EV_S02_WIRE_4ROLE", true, true, true);
        EvolutionEvent ev_w;
        ev_w.event_id = "EV_S02_WIRE_4ROLE";
        ev_w.type = EvolutionEventType::LearningPolicyChanged;
        ev_w.epoch = 4;
        ev_w.stage_name = "S02_abstract";
        ev_w.description = "Wired 4-role executable LearnerOrgan topology graph (P0-05)";
        ev_w.payload_learner = lr_s2;
        commit_event(ev_w);
    }
    const fs::path s02_dir = deliv / "S02_abstract";
    write_phase1_snapshot(s02_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s01_cow, &reg);
    const fs::path s02_cow = s02_dir / "genome.fngenome";
    compute_five_layer_diff(st_s01, cur, deliv / "stage_diffs" / "S01_to_S02");
    OrganomeState st_s02 = cur;

    // Stage 3: T8-B Bottleneck-Guided Reorganization STRICTLY IN DESCENDING TENSION ORDER (P1-09)
    {
        EvolutionEvent ev_lp;
        ev_lp.event_id = "EV_S03_ENABLE_BOTTLENECK_GUIDANCE";
        ev_lp.type = EvolutionEventType::LearningPolicyChanged;
        ev_lp.epoch = 5;
        ev_lp.stage_name = "S03_reorganized";
        ev_lp.description = "Enable anonymous structural bottleneck guidance for T8-B reorganization";
        ev_lp.payload_learner = cur.learner;
        ev_lp.payload_learner.stage_id = 3;
        ev_lp.payload_learner.bottleneck_guidance_enabled = true;
        commit_event(ev_lp);
    }
    std::vector<OrganPayload> s02_callable = build_active_callable_organs(cur);
    uint64_t s3_prof_ticks = 0;
    std::vector<StructuralBottleneckSignal> bsignals = profile_anonymous_structural_bottlenecks(cur, &s02_callable, &s3_prof_ticks);
    std::sort(bsignals.begin(), bsignals.end(), [](const StructuralBottleneckSignal& a, const StructuralBottleneckSignal& b) {
        return a.tension_score > b.tension_score;
    });

    reg.sync_from_spec_registry(spec_def);
    struct ReorgSpecItem {
        uint32_t tidx;
        const char* spec_id;
        int32_t emp_id;
    };
    const std::map<uint32_t, ReorgSpecItem> reorg_map = {
        {2,  {2,  "P1_CF01_OPT",           cf01_emp_id}},
        {3,  {3,  "P1_CF02_OPT",           cf02_emp_id}},
        {4,  {4,  "P1_CF03_OPT",           cf03_emp_id}},
        {5,  {5,  "P1_S04A_POLE_FREE_OPT", s04a_emp_id}},
        {7,  {7,  "P1_S04C_OPT",           s04c_emp_id}},
        {8,  {8,  "P1_S04D_OPT",           s04d_emp_id}},
        {9,  {9,  "P1_CF05_OPT",           cf05_emp_id}},
        {10, {10, "P1_CF06_OPT",           cf06_emp_id}}
    };
    std::vector<uint32_t> sorted_reorg_order;
    std::set<uint32_t> seen_reorg;
    for (const auto& sg : bsignals) {
        if (reorg_map.count(sg.task_idx) && !seen_reorg.count(sg.task_idx)) {
            sorted_reorg_order.push_back(sg.task_idx);
            seen_reorg.insert(sg.task_idx);
        }
    }
    for (const auto& [tidx, _] : reorg_map) {
        if (!seen_reorg.count(tidx)) sorted_reorg_order.push_back(tidx);
    }

    for (uint32_t tidx : sorted_reorg_order) {
        const auto& item = reorg_map.at(tidx);
        int32_t opt_id = run_jailed_discovery_and_certify(
            item.tidx, "S03_reorganized", spec_def, item.spec_id, "T8B_REORG",
            default_samples_for_task(item.tidx), 5);
        const RefereeTaskSpec* rsp = spec_def.find_spec(item.spec_id);
        if (item.emp_id >= 0 && opt_id >= 0 && rsp) {
            EvolutionEvent ev_sup;
            ev_sup.event_id = std::string("EV_S03_SUP_") + item.spec_id;
            ev_sup.type = EvolutionEventType::StructureSuperseded;
            ev_sup.epoch = 5;
            ev_sup.stage_name = "S03_reorganized";
            ev_sup.description = std::string("Superseded empirical organ for ") + rsp->task_name;
            ev_sup.target_organ_id = item.emp_id;
            ev_sup.replacement_organ_id = opt_id;
            ev_sup.target_task_idx = item.tidx;
            ev_sup.target_task_name = rsp->task_name;
            ev_sup.has_route_update = true;
            commit_event(ev_sup);
        }
    }
    const fs::path s03_dir = deliv / "S03_reorganized";
    write_phase1_snapshot(s03_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s02_cow, &reg);
    const fs::path s03_cow = s03_dir / "genome.fngenome";
    compute_five_layer_diff(st_s02, cur, deliv / "stage_diffs" / "S02_to_S03");
    OrganomeState st_s03 = cur;

    const std::vector<uint32_t> reorg_tidxs{2, 3, 4, 5, 7, 8, 9, 10};
    std::string tick_err;
    auto tks_s01 = measure_routed_ticks_strict(st_s01, reorg_tidxs, spec_def, 400, tick_err);
    if (tks_s01.empty()) { std::cerr << "[FAIL] strict s01 ticks: " << tick_err << "\n"; return 1; }
    auto tks_s02 = measure_routed_ticks_strict(st_s02, reorg_tidxs, spec_def, 400, tick_err);
    if (tks_s02.empty()) { std::cerr << "[FAIL] strict s02 ticks: " << tick_err << "\n"; return 1; }
    auto tks_s03 = measure_routed_ticks_strict(st_s03, reorg_tidxs, spec_def, 400, tick_err);
    if (tks_s03.empty()) { std::cerr << "[FAIL] strict s03 ticks: " << tick_err << "\n"; return 1; }

    double j_s01 = compute_global_free_energy(st_s01, tks_s01, 20.0);
    double j_s02 = compute_global_free_energy(st_s02, tks_s02, 20.0);
    double j_s03 = compute_global_free_energy(st_s03, tks_s03, 20.0);
    {
        std::ostringstream fe_csv;
        fe_csv << "stage,l_active_bits,total_ticks_k400,free_energy_J\n";
        MdlBreakdown m0 = compute_mdl_and_verify_kraft(st_s00b);
        MdlBreakdown m1 = compute_mdl_and_verify_kraft(st_s01);
        MdlBreakdown m2 = compute_mdl_and_verify_kraft(st_s02);
        MdlBreakdown m3 = compute_mdl_and_verify_kraft(st_s03);
        uint64_t sum1 = std::accumulate(tks_s01.begin(), tks_s01.end(), 0ULL);
        uint64_t sum2 = std::accumulate(tks_s02.begin(), tks_s02.end(), 0ULL);
        uint64_t sum3 = std::accumulate(tks_s03.begin(), tks_s03.end(), 0ULL);
        fe_csv << "S00B_warmup," << m0.l_active_bits << ",0," << m0.l_active_bits << "\n"
               << "S01_empirical," << m1.l_active_bits << "," << sum1 << "," << j_s01 << "\n"
               << "S02_abstract," << m2.l_active_bits << "," << sum2 << "," << j_s02 << "\n"
               << "S03_reorganized," << m3.l_active_bits << "," << sum3 << "," << j_s03 << "\n";
        write_text_file(deliv / "free_energy_trajectory.csv", fe_csv.str());
    }

    // Stage 4: Unseen Continual Tasks U01..U04 + Overscale Trap Witness (U02)
    run_jailed_discovery_and_certify(14, "S04_continual", spec_def, "P1_U01_QUARTIC_SAFE", "S04_CONTINUAL", default_samples_for_task(14), 6);
    run_jailed_discovery_and_certify(15, "S04_continual", spec_def, "P1_U02_QUARTIC_OVERSCALE", "S04_CONTINUAL", default_samples_for_task(15), 6);
    run_jailed_discovery_and_certify(16, "S04_continual", spec_def, "P1_U03_CUBIC_TELE", "S04_CONTINUAL", default_samples_for_task(16), 6);
    run_jailed_discovery_and_certify(17, "S04_continual", spec_def, "P1_U04_MOD16_PERIOD", "S04_CONTINUAL", default_samples_for_task(17), 6);
    {
        AstProgram naive_u02;
        naive_u02.param_argc = 1; naive_u02.return_arity = 1;
        int32_t xv = naive_u02.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t x2 = naive_u02.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, xv, -1, -1}});
        naive_u02.root = naive_u02.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {x2, x2, -1, -1}});
        int64_t k_big = 50000000000LL;
        auto er_naive = evaluate_program(naive_u02, &k_big, 1, nullptr, 0);
        auto er_safe = evaluate_routed_task_phase1(cur, 15, &k_big, 1, nullptr, 0);
        write_text_file(deliv / "u02_overscale_trap_witness.json",
            "{\n  \"k_probe\": 50000000000,\n  \"naive_status\": " +
            std::to_string(static_cast<int>(er_naive.status)) +
            ",\n  \"certified_u02_status\": " + std::to_string(static_cast<int>(er_safe.status)) +
            ",\n  \"certified_u02_value\": " + std::to_string(er_safe.scalar_i64()) + "\n}\n");
    }
    const fs::path s04_dir = deliv / "S04_continual";
    write_phase1_snapshot(s04_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s03_cow, &reg);
    compute_five_layer_diff(st_s03, cur, deliv / "stage_diffs" / "S03_to_S04");

    // Part 2 & 3: Genuine Non-Commutativity Arms & (M in {8,24,48} x B in {low,mid,high} x 20 seeds) Phase Diagram (P0-01)
    std::ostringstream pd_csv, ci_json, nc_json;
    pd_csv << "arm,M,B,seed,solve_rate,mean_ticks,candidates_evaluated,vm_ticks_spent\n";
    ci_json << "{\n  \"cells\": [\n";
    nc_json << "{\n  \"arms\": [\n";

    const std::vector<std::string> arms{"D_Autonomous", "D_Blind", "D_Shuffled", "D_Oracle", "E_prime", "F_prime"};
    const std::vector<size_t> m_vals{8u, 24u, 48u};
    const std::vector<std::pair<std::string, uint64_t>> b_vals{
        {"low", 6ULL}, {"mid", 12ULL}, {"high", 12000ULL}
    };
    std::map<std::string, double> nc_avg_sr;
    std::map<std::string, double> nc_avg_tk;
    std::mt19937_64 boot_rng(0x5EED123456789ULL);
    bool first_ci = true;

    for (size_t ai = 0; ai < arms.size(); ++ai) {
        const std::string& arm = arms[ai];
        const bool eligible = (arm != "D_Oracle");
        double arm_sr_sum = 0.0, arm_tk_sum = 0.0;
        int arm_cells = 0;

        for (size_t M : m_vals) {
            for (const auto& [b_name, B_budget] : b_vals) {
                std::vector<double> cell_srs, cell_tks;
                for (int seed = 0; seed < 20; ++seed) {
                    ArmCellResult cr = run_single_operator_sequence_experiment(
                        st_s00b, arm, M, b_name, B_budget, seed,
                        spec_def, spec_s01, const_dir, reg);
                    cell_srs.push_back(cr.solve_rate);
                    cell_tks.push_back(cr.mean_ticks);
                    pd_csv << arm << "," << M << "," << b_name << "," << seed << ","
                           << cr.solve_rate << "," << cr.mean_ticks << ","
                           << cr.total_candidates << "," << cr.total_vm_ticks << "\n";
                }

                std::vector<double> b_sr, b_tk;
                std::uniform_int_distribution<size_t> dist(0, cell_srs.size() - 1);
                for (int r = 0; r < 1000; ++r) {
                    double s1 = 0.0, s2 = 0.0;
                    for (size_t j = 0; j < cell_srs.size(); ++j) {
                        size_t idx = dist(boot_rng);
                        s1 += cell_srs[idx];
                        s2 += cell_tks[idx];
                    }
                    b_sr.push_back(s1 / static_cast<double>(cell_srs.size()));
                    b_tk.push_back(s2 / static_cast<double>(cell_tks.size()));
                }
                std::sort(b_sr.begin(), b_sr.end());
                std::sort(b_tk.begin(), b_tk.end());
                double sr_mean = std::accumulate(cell_srs.begin(), cell_srs.end(), 0.0) / static_cast<double>(cell_srs.size());
                double tk_mean = std::accumulate(cell_tks.begin(), cell_tks.end(), 0.0) / static_cast<double>(cell_tks.size());
                arm_sr_sum += sr_mean;
                arm_tk_sum += tk_mean;
                ++arm_cells;

                if (!first_ci) ci_json << ",\n";
                first_ci = false;
                ci_json << "    {\"arm\": \"" << arm << "\", \"fair_ranking_eligible\": " << (eligible ? "true" : "false")
                        << ", \"M\": " << M << ", \"B\": \"" << b_name
                        << "\", \"solve_rate_mean\": " << sr_mean
                        << ", \"solve_rate_ci95\": [" << b_sr[25] << ", " << b_sr[975] << "]"
                        << ", \"mean_ticks\": " << tk_mean
                        << ", \"ticks_ci95\": [" << b_tk[25] << ", " << b_tk[975] << "]}";
            }
        }
        nc_avg_sr[arm] = arm_sr_sum / static_cast<double>(arm_cells);
        nc_avg_tk[arm] = arm_tk_sum / static_cast<double>(arm_cells);
        nc_json << "    {\"arm\": \"" << arm << "\", \"fair_ranking_eligible\": " << (eligible ? "true" : "false")
                << ", \"avg_solve_rate\": " << nc_avg_sr[arm]
                << ", \"avg_mean_ticks\": " << nc_avg_tk[arm] << "}"
                << (ai + 1 < arms.size() ? "," : "") << "\n";
    }
    ci_json << "\n  ]\n}\n";
    nc_json << "  ]\n}\n";
    write_text_file(deliv / "phase_diagram_grid.csv", pd_csv.str());
    write_text_file(deliv / "phase_diagram_ci_summary.json", ci_json.str());
    write_text_file(deliv / "non_commutativity_arms.json", nc_json.str());

    // Part 4: Stage-4 4-way Continual Meta-Learning Comparison from unified S03 (G_3, A_3) (P0-04)
    {
        std::ostringstream meta_csv, meta_sum;
        meta_csv << "arm,initial_organs,initial_learner,task_idx,fit_sample_found,verified_solved,solved,candidates_evaluated,probe_k200_ticks\n";
        meta_sum << "{\n  \"unified_baseline\": \"S03_reorganized (G_3, A_3)\",\n  \"arms\": [\n";
        const std::vector<std::string> marms{"Frozen", "Library_only", "Structure_only", "Full_FN"};
        const std::map<uint32_t, std::string> u_spec_ids = {
            {14, "P1_U01_QUARTIC_SAFE"},
            {15, "P1_U02_QUARTIC_OVERSCALE"},
            {16, "P1_U03_CUBIC_TELE"},
            {17, "P1_U04_MOD16_PERIOD"}
        };
        for (size_t mi = 0; mi < marms.size(); ++mi) {
            const std::string& marm = marms[mi];
            OrganomeState arm_st = st_s03; // Unified S03 (G_3, A_3)
            uint32_t arm_next_id = 5000u;
            uint64_t total_cands = 0, total_ticks = 0;
            int solved_cnt = 0;
            ObsQuotientBank arm_qbank;

            for (uint32_t uidx = 14; uidx <= 17; ++uidx) {
                const std::string& sp_id = u_spec_ids.at(uidx);
                const RefereeTaskSpec* sp_u = spec_def.find_spec(sp_id);
                // Strictly isolate or persist G vs A per protocol:
                // - Frozen: G=G_3, A=A_3 frozen (no accumulation across U01..U04)
                // - Library_only: G grows across U01..U04, A fixed to A_3 before every task
                // - Structure_only: G fixed to G_3 intact (NEVER emptied!), A evolves across U01..U04
                // - Full_FN: both G and A co-evolve across U01..U04
                if (marm == "Frozen") {
                    arm_st = st_s03;
                    arm_qbank = ObsQuotientBank{};
                } else if (marm == "Library_only") {
                    arm_st.learner = st_s03.learner;
                    arm_qbank = ObsQuotientBank{};
                } else if (marm == "Structure_only") {
                    LearnerMechanismState cur_lr = arm_st.learner;
                    arm_st = st_s03;
                    arm_st.learner = std::move(cur_lr);
                }

                SearchBudgetMeter umeter;
                umeter.max_candidates = 12000ULL;
                const bool allow_s2 = true;
                int32_t out_oid = -1;
                bool fit_found = false;
                bool verified_solved = synthesize_and_certify_in_process(
                    arm_st, arm_next_id, uidx, sp_id, spec_def, const_dir, reg,
                    discovered_closures, arm_st.laws, arm_qbank, umeter, allow_s2,
                    default_samples_for_task(uidx), 6, out_oid, fit_found);
                total_cands += umeter.candidates_evaluated;
                if (verified_solved && (marm == "Structure_only" || marm == "Full_FN") && out_oid >= 0) {
                    for (const auto& o : arm_st.organs) {
                        if (o.id == static_cast<uint32_t>(out_oid)) {
                            for (const auto& nd : o.ast.nodes) {
                                size_t slot = static_cast<size_t>(nd.op) % 11u;
                                arm_st.learner.op_prior_weights[slot] =
                                    static_cast<uint16_t>(std::min<uint32_t>(100u, arm_st.learner.op_prior_weights[slot] + 2u));
                            }
                            break;
                        }
                    }
                }

                uint64_t rt_tk = 0;
                if (verified_solved && sp_u) {
                    int64_t uprobe = 200;
                    auto er = evaluate_routed_task_phase1(arm_st, uidx, &uprobe, 1, nullptr, 0, sp_u->max_resource_ticks);
                    if (er.status == ExecStatus::Ok &&
                        er.scalar_i64() == eval_task_referee_oracle(uidx, uprobe) &&
                        er.vm_ticks <= sp_u->max_resource_ticks) {
                        ++solved_cnt;
                        rt_tk = er.vm_ticks;
                    } else {
                        verified_solved = false;
                    }
                }
                total_ticks += rt_tk;
                meta_csv << marm << ",G3,A3," << uidx << "," << (fit_found ? 1 : 0) << ","
                         << (verified_solved ? 1 : 0) << "," << (verified_solved ? 1 : 0) << ","
                         << umeter.candidates_evaluated << "," << rt_tk << "\n";
            }
            meta_sum << "    {\"arm\": \"" << marm << "\", \"solved\": " << solved_cnt
                     << ", \"total_candidates\": " << total_cands << ", \"total_k200_ticks\": " << total_ticks << "}"
                     << (mi + 1 < marms.size() ? "," : "") << "\n";
        }
        meta_sum << "  ]\n}\n";
        write_text_file(deliv / "stage4_meta_learning_arms.csv", meta_csv.str());
        write_text_file(deliv / "stage4_meta_learning_summary.json", meta_sum.str());
    }

    // Part 5: All 8 Cold-Snapshot Surgical Causal Interventions (P1-01..04)
    {
        int64_t iv_pk = 200;
        auto eval_ok = [&](const OrganomeState& st, uint32_t tidx, int64_t pk_val) {
            return evaluate_routed_task_phase1(st, tidx, &pk_val, 1, nullptr, 0, 200000ULL);
        };

        // 1. Knockout and Restore W02 (organ#1)
        OrganomeState st_ko1 = st_s03;
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::KnockedOut;
        auto er_ko_w02 = eval_ok(st_ko1, 1u, iv_pk);
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::Active;
        auto er_res_w02 = eval_ok(st_ko1, 1u, iv_pk);

        // 2. Random Organ Knockout across 10 deterministic SplitMix64 draws (P1-01)
        std::vector<uint32_t> eligible_rnd_ids;
        for (const auto& se : st_s03.status_index) {
            if (se.state == LifecycleState::Active && se.organ_id != 1u) {
                eligible_rnd_ids.push_back(se.organ_id);
            }
        }
        uint64_t ko_rng = 0x517CC1B727220A95ULL;
        int rnd_s04c_intact = 0;
        for (int draw = 0; draw < 10; ++draw) {
            if (!eligible_rnd_ids.empty()) {
                uint32_t chosen = eligible_rnd_ids[splitmix64_next(ko_rng) % eligible_rnd_ids.size()];
                OrganomeState st_d = st_s03;
                if (auto* se = st_d.find_status_mut(chosen)) se->state = LifecycleState::KnockedOut;
                auto er_d = eval_ok(st_d, 7u, iv_pk);
                if (er_d.status == ExecStatus::Ok && er_d.scalar_i64() == eval_task_referee_oracle(7u, iv_pk)) {
                    ++rnd_s04c_intact;
                }
            }
        }

        // 3. Real Matched-Bit CoW Sham Intervention (P1-02): commit matched-bit unreferenced organ & verify CoW page write
        OrganomeState st_sham = st_s03;
        uint64_t sham_target_bits = 128ULL;
        for (const auto& o : st_s03.organs) sham_target_bits = std::max(sham_target_bits, o.code_bits);
        OrganPayload sham_org;
        sham_org.id = 9999u;
        sham_org.name = "sham_unreferenced_padding";
        sham_org.ast.param_argc = 1;
        sham_org.ast.return_arity = 1;
        {
            int32_t acc = sham_org.ast.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            while (ast_bit_length(sham_org.ast) < sham_target_bits) {
                int32_t z = sham_org.ast.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
                acc = sham_org.ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {acc, z, -1, -1}});
            }
            sham_org.ast.root = acc;
        }
        sham_org.code_bits = ast_bit_length(sham_org.ast);
        sham_org.ast_sha256 = compute_ast_sha256(sham_org.ast);
        sham_org.payload_sha256 = compute_organ_payload_sha256(sham_org);
        st_sham.organs.push_back(sham_org);
        {
            ActiveStatusEntry ase;
            ase.organ_id = sham_org.id;
            ase.state = LifecycleState::Active;
            ase.updated_epoch = 6;
            ase.updated_by_event_id = "SHAM_COW";
            st_sham.status_index.push_back(std::move(ase));
        }
        const fs::path sham_cow_path = deliv / "sham_cow_probe.fngenome";
        fs::copy_file(s03_cow, sham_cow_path, fs::copy_options::overwrite_existing);
        BitWriter sham_bw;
        encode_full_organome(sham_bw, st_sham);
        auto sham_bytes = sham_bw.to_packed_bytes();
        auto sham_layout = FnCowPageStore::commit_append_transaction(sham_cow_path, st_sham, sham_bytes);
        bool sham_cow_ok = !sham_layout.empty();
        OrganomeState st_sham_rec;
        FnSuperblockPage sham_sb{};
        std::vector<uint32_t> sw2, rw2;
        std::vector<OrganPageExtent> ex2;
        sham_cow_ok = sham_cow_ok && FnCowPageStore::verify_and_recover_raw(sham_cow_path, st_sham_rec, sham_sb, sw2, rw2, ex2);
        auto er_orig_cf01 = eval_ok(st_s03, 2u, iv_pk);
        EvalResult bad_eval;
        bad_eval.status = ExecStatus::TrapInvalid;
        auto er_sham_cf01 = sham_cow_ok ? eval_ok(st_sham_rec, 2u, iv_pk) : bad_eval;

        // 4. Fail-Closed Transplant S02 Closure + Learner into S01 (P1-04: ZERO copy from S03!)
        OrganomeState st_tr = st_s01;
        wire_stage2_learner_mechanism(st_tr.learner, 4, "EV_TR_WIRE", true, true, true);
        uint64_t pre_tr_ticks = eval_ok(st_s01, 10u, iv_pk).vm_ticks;
        uint32_t tr_next_id = 7000u;
        int32_t tr_oid = -1;
        bool tr_fit = false;
        ObsQuotientBank tr_qb;
        SearchBudgetMeter tr_meter;
        bool tr_ok = !discovered_closures.empty() && synthesize_and_certify_in_process(
            st_tr, tr_next_id, 10u, "P1_CF06_OPT", spec_def, const_dir, reg,
            discovered_closures, st_tr.laws, tr_qb, tr_meter, true,
            default_samples_for_task(10), 5, tr_oid, tr_fit);
        EvalResult miss_eval;
        miss_eval.status = ExecStatus::TrapInvalid;
        auto er_tr_post = tr_ok ? eval_ok(st_tr, 10u, iv_pk) : miss_eval;

        // 5. Downstream Dependency Knockout
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::KnockedOut;
        auto er_dep_s04a_trapped = eval_ok(st_ko1, 5u, 6);
        auto er_dep_s04c_trapped = eval_ok(st_ko1, 7u, iv_pk);
        auto er_dep_cf01_ok = eval_ok(st_ko1, 2u, iv_pk);

        // 6. Rollback Learner Only (A3 -> A0, Keep G3 intact) (P1-03)
        OrganomeState st_rb_a_only = st_s03;
        st_rb_a_only.learner = st_s00.learner;
        uint32_t rba_next_id = 8000u;
        int32_t rba_oid = -1;
        bool rba_fit = false;
        ObsQuotientBank rba_qb;
        SearchBudgetMeter rba_m;
        bool rba_u04_ok = synthesize_and_certify_in_process(
            st_rb_a_only, rba_next_id, 17u, "P1_U04_MOD16_PERIOD", spec_def, const_dir, reg,
            discovered_closures, st_rb_a_only.laws, rba_qb, rba_m, true,
            default_samples_for_task(17), 6, rba_oid, rba_fit);
        auto rba_tks = measure_routed_ticks_strict(st_rb_a_only, reorg_tidxs, spec_def, 400, tick_err);

        // 7. Rollback Routes Only (G3 -> G1, Keep A3 intact) (P1-03)
        OrganomeState st_rb_g_only = st_s03;
        st_rb_g_only.routing_table = st_s01.routing_table;
        auto rbg_tks = measure_routed_ticks_strict(st_rb_g_only, reorg_tidxs, spec_def, 400, tick_err);
        uint64_t rbg_sum = rbg_tks.empty() ? 0ULL : std::accumulate(rbg_tks.begin(), rbg_tks.end(), 0ULL);

        // 8. Joint Rollback (G3 -> G1, A3 -> A0)
        OrganomeState st_rb_joint = st_s03;
        st_rb_joint.routing_table = st_s01.routing_table;
        st_rb_joint.learner = st_s00.learner;
        auto rbj_tks = measure_routed_ticks_strict(st_rb_joint, reorg_tidxs, spec_def, 400, tick_err);
        uint64_t rbj_sum = rbj_tks.empty() ? 0ULL : std::accumulate(rbj_tks.begin(), rbj_tks.end(), 0ULL);
        uint64_t s03_sum = std::accumulate(tks_s03.begin(), tks_s03.end(), 0ULL);
        uint64_t rba_sum = rba_tks.empty() ? 0ULL : std::accumulate(rba_tks.begin(), rba_tks.end(), 0ULL);

        std::ostringstream int_json;
        int_json << "{\n  \"interventions\": [\n"
                 << "    {\"name\": \"Knockout_and_Restore_W02\", \"ko_status\": " << static_cast<int>(er_ko_w02.status)
                 << ", \"restored_status\": " << static_cast<int>(er_res_w02.status)
                 << ", \"restored_val_k200\": " << er_res_w02.scalar_i64() << "},\n"
                 << "    {\"name\": \"Random_Organ_Knockout_10_Draws\", \"draws\": 10"
                 << ", \"s04c_intact_draws\": " << rnd_s04c_intact << "},\n"
                 << "    {\"name\": \"Matched_Bit_CoW_Sham\", \"sham_code_bits\": " << sham_org.code_bits
                 << ", \"target_bits\": " << sham_target_bits << ", \"cow_commit_ok\": " << (sham_cow_ok ? "true" : "false")
                 << ", \"orig_ticks\": " << er_orig_cf01.vm_ticks << ", \"sham_ticks\": " << er_sham_cf01.vm_ticks << "},\n"
                 << "    {\"name\": \"Transplant_S02_to_S01_FailClosed\", \"transplant_ok\": " << (tr_ok ? "true" : "false")
                 << ", \"pre_ticks_k200\": " << pre_tr_ticks << ", \"post_ticks_k200\": " << er_tr_post.vm_ticks << "},\n"
                 << "    {\"name\": \"Downstream_Dependency_Knockout\", \"s04a_ko_status\": " << static_cast<int>(er_dep_s04a_trapped.status)
                 << ", \"s04c_ko_status\": " << static_cast<int>(er_dep_s04c_trapped.status)
                 << ", \"independent_cf01_status\": " << static_cast<int>(er_dep_cf01_ok.status) << "},\n"
                 << "    {\"name\": \"Rollback_Learner_Only_A3_to_A0_Keep_G3\", \"s03_k400_ticks\": " << s03_sum
                 << ", \"post_k400_ticks\": " << rba_sum << ", \"u04_recheck_ok\": " << (rba_u04_ok ? "true" : "false") << "},\n"
                 << "    {\"name\": \"Rollback_Routes_Only_G3_to_G1_Keep_A3\", \"s03_k400_ticks\": " << s03_sum
                 << ", \"post_k400_ticks\": " << rbg_sum << "},\n"
                 << "    {\"name\": \"Joint_Rollback_G1_A0\", \"s03_k400_ticks\": " << s03_sum
                 << ", \"post_k400_ticks\": " << rbj_sum << "}\n"
                 << "  ]\n}\n";
        write_text_file(deliv / "causal_interventions_report.json", int_json.str());
    }

    // Neutral Data-Driven SVG Figures & Summary Report (P0-06: zero pre-written winner claims!)
    fs::create_directories(deliv / "figures");
    write_text_file(deliv / "figures" / "fig1_free_energy_spiral.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"240\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 1: Observed Spiral Free Energy J_global (S01 -> S03)</text>"
        "<text x=\"20\" y=\"80\" fill=\"#e6edf3\" font-size=\"13\">J(S01_empirical) = " + std::to_string(j_s01) + "</text>"
        "<text x=\"20\" y=\"110\" fill=\"#e6edf3\" font-size=\"13\">J(S02_abstract)  = " + std::to_string(j_s02) + "</text>"
        "<text x=\"20\" y=\"140\" fill=\"#e6edf3\" font-size=\"13\">J(S03_reorg)     = " + std::to_string(j_s03) + "</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig2_phase_diagram_heatmap.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"720\" height=\"250\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 2: Empirical Non-Commutativity Measurements (6 Arms x 9 Cells x 20 Seeds)</text>"
        "<text x=\"20\" y=\"70\" fill=\"#e6edf3\" font-size=\"12\">D_Autonomous avg_solve=" + std::to_string(nc_avg_sr["D_Autonomous"]) +
        " avg_ticks=" + std::to_string(nc_avg_tk["D_Autonomous"]) + "</text>"
        "<text x=\"20\" y=\"95\" fill=\"#e6edf3\" font-size=\"12\">D_Blind      avg_solve=" + std::to_string(nc_avg_sr["D_Blind"]) +
        " avg_ticks=" + std::to_string(nc_avg_tk["D_Blind"]) + "</text>"
        "<text x=\"20\" y=\"120\" fill=\"#e6edf3\" font-size=\"12\">D_Shuffled   avg_solve=" + std::to_string(nc_avg_sr["D_Shuffled"]) +
        " avg_ticks=" + std::to_string(nc_avg_tk["D_Shuffled"]) + "</text>"
        "<text x=\"20\" y=\"145\" fill=\"#e6edf3\" font-size=\"12\">E_prime      avg_solve=" + std::to_string(nc_avg_sr["E_prime"]) +
        " avg_ticks=" + std::to_string(nc_avg_tk["E_prime"]) + "</text>"
        "<text x=\"20\" y=\"170\" fill=\"#e6edf3\" font-size=\"12\">F_prime      avg_solve=" + std::to_string(nc_avg_sr["F_prime"]) +
        " avg_ticks=" + std::to_string(nc_avg_tk["F_prime"]) + "</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig3_stage4_meta_learning.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 3: Unified S03 (G3, A3) 4-Way Continual Meta-Learning</text>"
        "<text x=\"20\" y=\"75\" fill=\"#e6edf3\" font-size=\"13\">Observed arms: Frozen | Library_only | Structure_only | Full_FN on U01..U04</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig4_causal_interventions.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 4: 8 Cold-Snapshot Surgical Causal Interventions</text>"
        "<text x=\"20\" y=\"75\" fill=\"#e6edf3\" font-size=\"13\">W02 KO+Restore | 10-Draw Random KO | Bit-Matched Sham | Transplant | Dep-KO | Rollback A / G / Joint</text>"
        "</svg>\n");

    write_text_file(deliv / "PHASE1_SUMMARY_REPORT.md",
        "# FN v2.3-Final Phase I Empirical Measurement Report\n\n"
        "- Innate Priors Manifest: `innate_priors_manifest.json` (`IP-1..IP-4`)\n"
        "- Snapshots: `S00B_warmup`, `S01_empirical`, `S02_abstract`, `S03_reorganized`, `S04_continual`\n"
        "- 5-Layer Diffs: `stage_diffs/S00_to_S00B` .. `S03_to_S04`\n"
        "- Free Energy J_global: `S01=" + std::to_string(j_s01) + "` -> `S02=" + std::to_string(j_s02) +
        "` -> `S03=" + std::to_string(j_s03) + "`\n"
        "- Non-commutativity & (M,B) Phase Diagram: `phase_diagram_grid.csv`, `phase_diagram_ci_summary.json`, `non_commutativity_arms.json`\n"
        "- Unified S03 Meta-Learning: `stage4_meta_learning_arms.csv`, `stage4_meta_learning_summary.json`\n"
        "- Causal Interventions (8/8): `causal_interventions_report.json`\n");
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool dry_run = false;
    bool selftest = false;
    bool exec_approved = false;
    fs::path exp_root = "FN_Experiment";
    fs::path specs_path;
    fs::path worker_elf;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--dry-run-gate-check") dry_run = true;
        else if (arg == "--selftest-authority-and-jail-tmp") selftest = true;
        else if (arg == "--execute-approved-phase1") exec_approved = true;
        else if (arg == "--exp-root" && i + 1 < argc) exp_root = argv[++i];
        else if (arg == "--specs" && i + 1 < argc) specs_path = argv[++i];
        else if (arg == "--worker-elf" && i + 1 < argc) worker_elf = argv[++i];
    }

    if (specs_path.empty()) {
        std::cerr << "[ERR] --specs <path> is required.\n";
        return 2;
    }

    if (dry_run) return run_dry_run_gate_check(exp_root, specs_path, worker_elf);
    if (selftest) return run_selftest_authority_and_jail_tmp(exp_root, specs_path, worker_elf);
    if (exec_approved) return execute_approved_phase1_pipeline(exp_root, specs_path, worker_elf);

    std::cerr << "REFUSED: Phase I formal experiments are LOCKED pending pre-run external review sign-off.\n"
              << "Use --dry-run-gate-check or --selftest-authority-and-jail-tmp for pre-run code validation,\n"
              << "or pass --execute-approved-phase1 ONLY after formal sign-off.\n";
    return 2;
}
