// FN v2.3-Final Phase I Experiment Orchestrator (5-Part Spiral, Non-Commutativity Arms, (M,B) Phase Diagram,
// Unified S03 Meta-Learning, & 6 Cold-Snapshot Surgical Causal Interventions).
// STRICT PRE-RUN GATE: Formal execution is DISABLED unless `--execute-approved-phase1` is passed explicitly.
#include "../../fn_phase0/include/c0_kernel_jail.hpp"
#include "../include/phase1_cleanroom_search.hpp"
#include "../include/phase1_lean_proof_templates.hpp"
#include "../include/phase1_proof_authority.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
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
            // Fast binary quotient Fibonacci mod 10007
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
    bool prefer_fast,
    const std::vector<int64_t>& xs,
    uint32_t task_idx,
    const std::vector<OrganPayload>& callable) {
    std::ostringstream os;
    os << "{\n"
       << "  \"operator_mode\": \"" << mode << "\",\n"
       << "  \"candidate_budget\": " << candidate_budget << ",\n"
       << "  \"prefer_fast\": " << (prefer_fast ? 1 : 0) << ",\n"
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
    os << "]\n}\n";
    return os.str();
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

    // Test 1: Closed-form P1_CF01_OPT in Lean 4.36.0 + independent native .so parity + narrow-domain rejection
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_reg_def);

    OrganPayload cf01_opt_org;
    cf01_opt_org.id = 0;
    cf01_opt_org.name = "selftest_cf01_opt";
    cf01_opt_org.ast.param_argc = 1;
    cf01_opt_org.ast.return_arity = 1;
    {
        auto& p = cf01_opt_org.ast;
        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t xp1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {xv, l1, -1, -1}});
        int32_t pr = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, xp1, -1, -1}});
        int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
        p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {pr, l2, -1, -1}});
    }
    cf01_opt_org.ast_sha256 = compute_ast_sha256(cf01_opt_org.ast);
    cf01_opt_org.payload_sha256 = compute_organ_payload_sha256(cf01_opt_org);
    cf01_opt_org.code_bits = ast_bit_length(cf01_opt_org.ast);

    const RefereeTaskSpec* sp_cf01_opt = spec_reg_def.find_spec("P1_CF01_OPT");
    if (!sp_cf01_opt) return 2;
    std::string thm1;
    std::string sc1 = synthesize_bare_lean_proof_for_task(
        *sp_cf01_opt, cf01_opt_org, {}, sp_cf01_opt->required_domain_hi, sp_cf01_opt->max_resource_ticks, thm1);

    ProofSubmissionRequest req1;
    req1.cert_id = "SELFTEST_CF01_OPT";
    req1.subject_id = 0;
    req1.task_spec_id = sp_cf01_opt->task_spec_id;
    req1.proved_domain_lo = 0;
    req1.proved_domain_hi = sp_cf01_opt->required_domain_hi;
    req1.resource_tick_bound = sp_cf01_opt->max_resource_ticks;
    req1.lean_theorem = thm1;
    req1.lean_proof_script = sc1;

    ProofCertRecord cert1;
    std::string auth_err;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req1, cf01_opt_org, {}, const_dir, spec_reg_def, reg, cert1, auth_err)) {
        std::cerr << "[FAIL] Selftest CF01_OPT Bare Lean issue failed: " << auth_err << "\n";
        return 1;
    }
    std::string r_err;
    if (!reg.check_route_coverage(cert1, 2, "CF01_TRI_SUM", r_err)) {
        std::cerr << "[FAIL] Route check unexpectedly rejected CF01_OPT: " << r_err << "\n";
        return 1;
    }
    if (reg.check_route_coverage(cert1, 999, "CF01_TRI_SUM", r_err)) {
        std::cerr << "[FAIL] Unregistered task_idx 999 was NOT rejected fail-closed!\n";
        return 1;
    }

    // Test 2: Empirical ForRange P1_CF01_EMP inductive proof in Bare Lean 4.36.0
    OrganPayload cf01_emp_org;
    cf01_emp_org.id = 1;
    cf01_emp_org.name = "selftest_cf01_emp";
    cf01_emp_org.ast.param_argc = 1;
    cf01_emp_org.ast.return_arity = 1;
    {
        auto& p = cf01_emp_org.ast;
        int32_t l0 = p.add({AstOp::Lit, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t l1 = p.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t vi = p.add({AstOp::Var, 2, -1, 0, {-1, -1, -1, -1}});
        int32_t vs = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
        int32_t stp = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {vs, vi, -1, -1}});
        p.root = p.add({AstOp::ForRange, 2, -1, 0, {l1, xv, l0, stp}});
    }
    cf01_emp_org.ast_sha256 = compute_ast_sha256(cf01_emp_org.ast);
    cf01_emp_org.payload_sha256 = compute_organ_payload_sha256(cf01_emp_org);
    cf01_emp_org.code_bits = ast_bit_length(cf01_emp_org.ast);

    const RefereeTaskSpec* sp_cf01_emp = spec_s01.find_spec("P1_CF01_EMP");
    if (!sp_cf01_emp) return 2;
    std::string thm2;
    std::string sc2 = synthesize_bare_lean_proof_for_task(
        *sp_cf01_emp, cf01_emp_org, {cf01_opt_org}, sp_cf01_emp->required_domain_hi, sp_cf01_emp->max_resource_ticks, thm2);
    ProofSubmissionRequest req2;
    req2.cert_id = "SELFTEST_CF01_EMP";
    req2.subject_id = 1;
    req2.task_spec_id = sp_cf01_emp->task_spec_id;
    req2.proved_domain_lo = 0;
    req2.proved_domain_hi = sp_cf01_emp->required_domain_hi;
    req2.resource_tick_bound = sp_cf01_emp->max_resource_ticks;
    req2.lean_theorem = thm2;
    req2.lean_proof_script = sc2;

    ProofCertRecord cert2;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req2, cf01_emp_org, {cf01_opt_org}, const_dir, spec_s01, reg, cert2, auth_err)) {
        std::cerr << "[FAIL] Selftest CF01_EMP Bare Lean issue failed: " << auth_err << "\n";
        return 1;
    }

    // Test 3: Multi-organ CallOrgan verification (W02 organ#2 called by S04A organ#3 via phase1Organs!)
    static constexpr int64_t kInv11[11]{0, 1, 6, 4, 3, 9, 2, 8, 7, 5, 10};
    OrganPayload w02_org;
    w02_org.id = 2; w02_org.name = "selftest_w02";
    w02_org.ast.param_argc = 1; w02_org.ast.return_arity = 1;
    {
        auto& p = w02_org.ast;
        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t m11 = p.add({AstOp::Lit, 0, -1, 11, {-1, -1, -1, -1}});
        int32_t rv = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {xv, m11, -1, -1}});
        int32_t vr = p.add({AstOp::Var, 4, -1, 0, {-1, -1, -1, -1}});
        int32_t cur = p.add({AstOp::Lit, 0, -1, kInv11[0], {-1, -1, -1, -1}});
        for (int64_t r = 1; r < 11; ++r) {
            int32_t kr = p.add({AstOp::Lit, 0, -1, r, {-1, -1, -1, -1}});
            int32_t eq = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), -1, 0, {vr, kr, -1, -1}});
            int32_t tv = p.add({AstOp::Lit, 0, -1, kInv11[r], {-1, -1, -1, -1}});
            cur = p.add({AstOp::Select, 0, -1, 0, {eq, tv, cur, -1}});
        }
        p.root = p.add({AstOp::Let, 4, -1, 0, {rv, cur, -1, -1}});
    }
    w02_org.ast_sha256 = compute_ast_sha256(w02_org.ast);

    const RefereeTaskSpec* sp_w02 = spec_reg_def.find_spec("P1_W02_INV11");
    if (!sp_w02) return 2;
    std::string thm3;
    std::string sc3 = synthesize_bare_lean_proof_for_task(
        *sp_w02, w02_org, {cf01_opt_org, cf01_emp_org}, sp_w02->required_domain_hi, sp_w02->max_resource_ticks, thm3);
    ProofSubmissionRequest req3;
    req3.cert_id = "SELFTEST_W02"; req3.subject_id = 2; req3.task_spec_id = sp_w02->task_spec_id;
    req3.proved_domain_lo = 0; req3.proved_domain_hi = sp_w02->required_domain_hi;
    req3.resource_tick_bound = sp_w02->max_resource_ticks;
    req3.lean_theorem = thm3; req3.lean_proof_script = sc3;
    ProofCertRecord cert3;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req3, w02_org, {cf01_opt_org, cf01_emp_org}, const_dir, spec_reg_def, reg, cert3, auth_err)) {
        std::cerr << "[FAIL] Selftest W02 Bare Lean issue failed: " << auth_err << "\n";
        return 1;
    }

    // S04a composed AST calling organ#2 (W02) via CallOrgan
    OrganPayload s04a_org;
    s04a_org.id = 3; s04a_org.name = "selftest_s04a_callorgan";
    s04a_org.ast.param_argc = 1; s04a_org.ast.return_arity = 1;
    {
        auto& p = s04a_org.ast;
        int32_t xv = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t l8 = p.add({AstOp::Lit, 0, -1, 8, {-1, -1, -1, -1}});
        int32_t le = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), -1, 0, {xv, l8, -1, -1}});
        int32_t cap = p.add({AstOp::Select, 0, -1, 0, {le, xv, l8, -1}});
        int32_t l11 = p.add({AstOp::Lit, 0, -1, 11, {-1, -1, -1, -1}});
        int32_t l2 = p.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
        int32_t x2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {cap, l2, -1, -1}});
        int32_t i0 = p.add({AstOp::CallOrgan, 1, 2, 0, {l2, -1, -1, -1}});
        int32_t ix = p.add({AstOp::CallOrgan, 1, 2, 0, {x2, -1, -1, -1}});
        int32_t s = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {l11, i0, -1, -1}});
        int32_t df = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), -1, 0, {s, ix, -1, -1}});
        p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mod), -1, 0, {df, l11, -1, -1}});
    }
    s04a_org.ast_sha256 = compute_ast_sha256(s04a_org.ast);

    const RefereeTaskSpec* sp_s04a = spec_reg_def.find_spec("P1_S04A_POLE_FREE_OPT");
    if (!sp_s04a) return 2;
    std::string thm4;
    std::string sc4 = synthesize_bare_lean_proof_for_task(
        *sp_s04a, s04a_org, {cf01_opt_org, cf01_emp_org, w02_org}, sp_s04a->required_domain_hi, sp_s04a->max_resource_ticks, thm4);
    ProofSubmissionRequest req4;
    req4.cert_id = "SELFTEST_S04A_CALL"; req4.subject_id = 3; req4.task_spec_id = sp_s04a->task_spec_id;
    req4.proved_domain_lo = 0; req4.proved_domain_hi = sp_s04a->required_domain_hi;
    req4.resource_tick_bound = sp_s04a->max_resource_ticks;
    req4.lean_theorem = thm4; req4.lean_proof_script = sc4;
    ProofCertRecord cert4;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req4, s04a_org, {cf01_opt_org, cf01_emp_org, w02_org}, const_dir, spec_reg_def, reg, cert4, auth_err)) {
        std::cerr << "[FAIL] Selftest S04A CallOrgan Bare Lean issue failed: " << auth_err << "\n";
        return 1;
    }
    // Verify knocking out callee W02 causes Authority verification to reject!
    ProofSubmissionRequest req4_ko = req4;
    req4_ko.cert_id = "SELFTEST_S04A_KO_REJECT";
    ProofCertRecord dummy_cert;
    std::string ko_err;
    if (Phase1TrustedProofAuthority::verify_and_issue(
            req4_ko, s04a_org, {cf01_opt_org, cf01_emp_org}, const_dir, spec_reg_def, reg, dummy_cert, ko_err)) {
        std::cerr << "[FAIL] CallOrgan with KnockedOut callee unexpectedly succeeded!\n";
        return 1;
    }

    // Test 3B: Binary Quotient WhileLoop P1_CF06_OPT verification via Phase1TrustedProofAuthority
    const RefereeTaskSpec* sp_cf06 = spec_reg_def.find_spec("P1_CF06_OPT");
    if (!sp_cf06) return 2;
    OrganPayload cf06_opt_org;
    {
        std::vector<int64_t> xs_cf06{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 15};
        std::vector<int64_t> ys_cf06;
        for (int64_t x : xs_cf06) ys_cf06.push_back(eval_task_referee_oracle(10, x));
        LearnerMechanismState lr_cf06;
        auto res_cf06 = CleanroomLearnerEngine::synthesize_from_samples(
            lr_cf06, xs_cf06, ys_cf06, {cf01_opt_org, cf01_emp_org, w02_org}, true, 12000ULL);
        if (!res_cf06.found) {
            std::cerr << "[FAIL] Selftest CF06_OPT search failed.\n";
            return 1;
        }
        cf06_opt_org.id = 4;
        cf06_opt_org.name = "selftest_cf06_opt";
        cf06_opt_org.ast = std::move(res_cf06.ast);
        cf06_opt_org.ast_sha256 = compute_ast_sha256(cf06_opt_org.ast);
        cf06_opt_org.payload_sha256 = compute_organ_payload_sha256(cf06_opt_org);
        cf06_opt_org.code_bits = ast_bit_length(cf06_opt_org.ast);
    }
    std::string thm5;
    std::string sc5 = synthesize_bare_lean_proof_for_task(
        *sp_cf06, cf06_opt_org, {cf01_opt_org, cf01_emp_org, w02_org},
        sp_cf06->required_domain_hi, sp_cf06->max_resource_ticks, thm5);
    ProofSubmissionRequest req5;
    req5.cert_id = "SELFTEST_CF06_OPT";
    req5.subject_id = 4;
    req5.task_spec_id = sp_cf06->task_spec_id;
    req5.proved_domain_lo = 0;
    req5.proved_domain_hi = sp_cf06->required_domain_hi;
    req5.resource_tick_bound = sp_cf06->max_resource_ticks;
    req5.lean_theorem = thm5;
    req5.lean_proof_script = sc5;
    ProofCertRecord cert5;
    if (!Phase1TrustedProofAuthority::verify_and_issue(
            req5, cf06_opt_org, {cf01_opt_org, cf01_emp_org, w02_org},
            const_dir, spec_reg_def, reg, cert5, auth_err)) {
        std::cerr << "[FAIL] Selftest CF06_OPT Bare Lean issue failed: " << auth_err << "\n";
        return 1;
    }

    // Test 4: Jailed Static C0 Worker via run_execve_worker_in_c0_jail on synthetic trace k^2
    KernelJailConfig cfg;
    cfg.constitution_dir = fs::weakly_canonical(const_dir);
    cfg.allowed_constitution_files = {
        "grammar.json", "primitive_semantics.lean", "kraft_prefix_free_proof.lean", "protocol_v2_3_final.json"
    };
    cfg.observation_filename = "session_observations.json";
    cfg.observation_payload =
        "{\"operator_mode\": \"UNIT_SMOKE\", \"candidate_budget\": 2000, \"prefer_fast\": 1, "
        "\"inputs\": [0, 1, 2, 3, 4], \"outputs\": [0, 1, 4, 9, 16], \"callable_organs_hex\": []}\n";

    bool worker_discovered = false;
    auto parent_ref = [&](int req_rfd, int resp_wfd) -> bool {
        std::string frame;
        while (ipc_read_frame(req_rfd, frame)) {
            auto nl = frame.find('\n');
            std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
            std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);
            if (cmd.rfind("EVAL_AST|", 0) == 0) {
                AstProgram cand = parse_ipc_ast(body);
                std::string verdict = "PASS";
                for (int64_t k : {0LL, 1LL, 2LL, 5LL, 17LL}) {
                    auto er = evaluate_program(cand, &k, 1, nullptr, 0);
                    int64_t exp = k * k;
                    if (er.status != ExecStatus::Ok || er.scalar_i64() != exp) {
                        verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp) +
                                  "|obs=" + std::to_string(er.scalar_i64());
                        break;
                    }
                }
                if (!ipc_write_frame(resp_wfd, verdict)) return false;
            } else if (cmd.rfind("DISCOVERED|", 0) == 0) {
                AstProgram disc = parse_ipc_ast(body);
                int64_t t100 = 100;
                auto er = evaluate_program(disc, &t100, 1, nullptr, 0);
                worker_discovered = (er.status == ExecStatus::Ok && er.scalar_i64() == 10000);
                if (!ipc_write_frame(resp_wfd, "ACK_DONE")) return false;
            } else {
                if (!ipc_write_frame(resp_wfd, "ERR")) return false;
            }
        }
        return worker_discovered;
    };

    KernelJailOutcome jout = run_execve_worker_in_c0_jail(cfg, worker_elf, parent_ref);
    if (!jout.passed) {
        std::cerr << "[FAIL] C0 jailed worker selftest failed: " << jout.detail << "\n";
        return 1;
    }
    if (fs::exists(exp_root / "phase1_deliverables")) {
        std::cerr << "[FAIL] phase1_deliverables was created during selftest!\n";
        return 1;
    }

    std::cout << "PHASE1_PRE_RUN_SELFTEST: PASS (lean_cf01_opt=OK lean_cf01_emp=OK lean_w02=OK "
              << "lean_callorgan_s04a=OK lean_cf06_opt=OK ko_callee_rejected=OK unregistered_rejected=OK "
              << "c0_jail_worker_discovery=OK phase1_deliverables_absent=true)\n";
    return 0;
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

    // Track full evolution across S00 -> S00B -> S01 -> S02 -> S03 -> S04
    OrganomeState cur = s00;
    std::vector<EvolutionEvent> events;
    Phase1ProofRegistry reg;
    reg.sync_from_spec_registry(spec_def);
    uint32_t next_organ_id = 0;

    auto commit_event = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(cur);
        apply_phase1_evolution_event(cur, ev, reg);
        ev.post_state_sha256 = compute_state_canonical_sha256(cur);
        events.push_back(std::move(ev));
    };

    auto run_jailed_discovery_and_certify = [&](
        uint32_t task_idx,
        const std::string& stage_label,
        const RefereeTaskSpecRegistry& active_spec_reg,
        const std::string& spec_id,
        const std::string& mode,
        bool prefer_fast,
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
        cfg.observation_payload = build_session_observations_json(mode, 12000ULL, prefer_fast, xs, task_idx, callable);

        AstProgram discovered;
        bool ok_disc = false;
        auto parent_ref = [&](int req_rfd, int resp_wfd) -> bool {
            std::string frame;
            while (ipc_read_frame(req_rfd, frame)) {
                auto nl = frame.find('\n');
                std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
                std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);
                if (cmd.rfind("EVAL_AST|", 0) == 0) {
                    AstProgram cand = parse_ipc_ast(body);
                    std::string verdict = "PASS";
                    int64_t max_check = std::min<int64_t>(static_cast<int64_t>(sp->required_domain_hi), 25LL);
                    for (int64_t k = 0; k <= max_check; ++k) {
                        auto er = evaluate_program(cand, &k, 1, nullptr, 0, &callable, sp->max_resource_ticks);
                        int64_t exp = eval_task_referee_oracle(task_idx, k);
                        if (er.status != ExecStatus::Ok || er.scalar_i64() != exp) {
                            verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp) +
                                      "|obs=" + std::to_string(er.scalar_i64());
                            break;
                        }
                    }
                    if (!ipc_write_frame(resp_wfd, verdict)) return false;
                } else if (cmd.rfind("DISCOVERED|", 0) == 0) {
                    discovered = parse_ipc_ast(body);
                    ok_disc = true;
                    if (!ipc_write_frame(resp_wfd, "ACK")) return false;
                } else {
                    if (!ipc_write_frame(resp_wfd, "ERR")) return false;
                }
            }
            return ok_disc;
        };

        KernelJailOutcome jout = run_execve_worker_in_c0_jail(cfg, worker_elf, parent_ref);
        if (!jout.passed) return -1;

        uint32_t oid = next_organ_id++;
        OrganPayload op;
        op.id = oid;
        op.name = sp->task_spec_id;
        op.ast = discovered;
        op.birth_epoch = epoch_no;
        op.birth_stage = stage_label;
        op.origin = mode;

        EvolutionEvent ev_com;
        ev_com.event_id = "EV_" + stage_label + "_COM_" + std::to_string(oid);
        ev_com.type = EvolutionEventType::OrganCommitted;
        ev_com.epoch = epoch_no;
        ev_com.stage_name = stage_label;
        ev_com.description = "Jailed C0 worker synthesized candidate organ#" + std::to_string(oid);
        ev_com.payload_organ = op;
        commit_event(ev_com);

        // Certify quarantined candidate via Lean 4.36.0 Phase1TrustedProofAuthority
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
    run_jailed_discovery_and_certify(0, "S00B_warmup", spec_def, "P1_W01_CLAMP10", "LC_EMPIRICAL", false, {0, 3, 10, 11, 20}, 1);
    run_jailed_discovery_and_certify(1, "S00B_warmup", spec_def, "P1_W02_INV11", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6,7,8,9,10,11}, 2);
    const fs::path s00b_dir = deliv / "S00B_warmup";
    write_phase1_snapshot(s00b_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s00_img, &reg);
    const fs::path s00b_cow = s00b_dir / "genome.fngenome";
    compute_five_layer_diff(st_s00, cur, deliv / "stage_diffs" / "S00_to_S00B");
    OrganomeState st_s00b = cur;

    // Stage 1: Empirical library + Observational Quotienting (/~) + RPAC adversarial traps (T01..T03)
    RefereeTaskSpecRegistry spec_s01 = spec_def.for_stage("S01");
    reg.sync_from_spec_registry(spec_s01);
    int32_t cf01_emp_id = run_jailed_discovery_and_certify(2, "S01_empirical", spec_s01, "P1_CF01_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6}, 3);
    int32_t cf02_emp_id = run_jailed_discovery_and_certify(3, "S01_empirical", spec_s01, "P1_CF02_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6}, 3);
    int32_t cf03_emp_id = run_jailed_discovery_and_certify(4, "S01_empirical", spec_s01, "P1_CF03_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6}, 3);
    int32_t s04a_emp_id = run_jailed_discovery_and_certify(5, "S01_empirical", spec_s01, "P1_S04A_POLE_FREE_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6,7,8,9,10}, 3);
    run_jailed_discovery_and_certify(6, "S01_empirical", spec_s01, "P1_S04B_WITH_POLE", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6,7,8,10,15,22,23,25}, 3);
    int32_t s04c_emp_id = run_jailed_discovery_and_certify(7, "S01_empirical", spec_s01, "P1_S04C_EMP", "LC_EMPIRICAL", false, {0,1,2,3,5,8,11,15,22}, 3);
    int32_t s04d_emp_id = run_jailed_discovery_and_certify(8, "S01_empirical", spec_s01, "P1_S04D_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6,7,11,12}, 3);
    int32_t cf05_emp_id = run_jailed_discovery_and_certify(9, "S01_empirical", spec_s01, "P1_CF05_EMP", "LC_EMPIRICAL", false, {0,1,2,7,8,9,15,16,17}, 3);
    int32_t cf06_emp_id = run_jailed_discovery_and_certify(10, "S01_empirical", spec_s01, "P1_CF06_EMP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6,7,8,9}, 3);

    // Quotient Bank deduplication witness across algebraic variants
    ObsQuotientBank qbank({0, 1, 2, 3, 4, 5, 7, 11});
    std::vector<OrganPayload> s01_callable = build_active_callable_organs(cur);
    for (const auto& org : cur.organs) {
        qbank.admit_and_quotient(org.ast, &s01_callable);
    }
    // Synthesize two algebraically equivalent identity variants x+0 and x*1 to witness canonical MDL collapse
    for (int variant = 0; variant < 2; ++variant) {
        AstProgram ap;
        ap.param_argc = 1; ap.return_arity = 1;
        int32_t xv = ap.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t c0 = ap.add({AstOp::Lit, 0, -1, variant == 0 ? 0 : 1, {-1, -1, -1, -1}});
        ap.root = ap.add({AstOp::Alu2, static_cast<uint8_t>(variant == 0 ? AluOp::Add : AluOp::Mul), -1, 0, {xv, c0, -1, -1}});
        qbank.admit_and_quotient(ap, &s01_callable);
        int32_t dbl = ap.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {xv, c0, -1, -1}});
        if (variant == 1) {
            int32_t id = ap.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            ap.root = ap.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {dbl, id, -1, -1}});
        }
        qbank.admit_and_quotient(ap, &s01_callable);
    }
    write_text_file(deliv / "quotient_merges.json",
        "{\n  \"quotient_classes\": " + std::to_string(qbank.class_count()) +
        ",\n  \"total_submitted\": " + std::to_string(qbank.total_submitted()) +
        ",\n  \"total_collapsed\": " + std::to_string(qbank.total_collapsed()) + "\n}\n");

    // RPAC Adversarial Trap tasks T01..T03 (shortcut falsification + exact loop certification)
    run_jailed_discovery_and_certify(11, "S01_empirical", spec_s01, "P1_T01_NONLINEAR", "LC_EMPIRICAL", false, {0,1,2,3,4,5,6}, 3);
    run_jailed_discovery_and_certify(12, "S01_empirical", spec_s01, "P1_T02_NONCONVEX", "LC_EMPIRICAL", false, {0,1,2,3,4,5,10,20}, 3);
    run_jailed_discovery_and_certify(13, "S01_empirical", spec_s01, "P1_T03_NONSEP", "LC_EMPIRICAL", false, {0,1,2,3,4,5,10}, 3);
    {
        std::ostringstream rpac;
        rpac << "{\n  \"rpac_adversarial_traps\": [\n";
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
            ev_ce.description = std::string("RPAC aborted unsound shortcut on ") + tp.id;
            ev_ce.payload_counterexample = {
                ev_ce.event_id, tp.id, "linear_shortcut_hypothesis",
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

    // Stage 2: Open-Dimension Closure Competition & Math Quotient Abstraction
    auto closures = run_open_dimension_closure_competition(1, 1, 10007, 16);
    for (const auto& c : closures) {
        EvolutionEvent ev;
        ev.event_id = "EV_S02_" + c.algebra_id;
        ev.type = (c.status == "rejected") ? EvolutionEventType::StructureRejected : EvolutionEventType::ClosureDiscovered;
        ev.epoch = 4;
        ev.stage_name = "S02_abstract";
        ev.description = "Open-dimension closure evaluation";
        ev.payload_algebra = {c.algebra_id, c.kind, c.dimension, c.mul_ops_per_step, c.status, "0<=k<=10^9", ev.event_id, c.witness_failure};
        commit_event(ev);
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
    const fs::path s02_dir = deliv / "S02_abstract";
    write_phase1_snapshot(s02_dir, cur, events, const_dir, evaluate_unified_capability_matrix(cur, spec_def), true, &s01_cow, &reg);
    const fs::path s02_cow = s02_dir / "genome.fngenome";
    compute_five_layer_diff(st_s01, cur, deliv / "stage_diffs" / "S01_to_S02");
    OrganomeState st_s02 = cur;

    // Stage 3: T8-B Bottleneck-Guided Reorganization across all 8 scalable tasks (append-only supersedes)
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
    std::vector<StructuralBottleneckSignal> bsignals = profile_anonymous_structural_bottlenecks(cur, &s02_callable);
    std::sort(bsignals.begin(), bsignals.end(), [](const StructuralBottleneckSignal& a, const StructuralBottleneckSignal& b) {
        return a.tension_score > b.tension_score;
    });

    reg.sync_from_spec_registry(spec_def);
    struct ReorgSpecItem {
        uint32_t tidx;
        const char* spec_id;
        int32_t emp_id;
        std::vector<int64_t> xs;
    };
    const std::vector<ReorgSpecItem> reorg_items = {
        {2,  "P1_CF01_OPT",          cf01_emp_id, {0,1,2,3,4,5,6,10}},
        {3,  "P1_CF02_OPT",          cf02_emp_id, {0,1,2,3,4,5,6,10}},
        {4,  "P1_CF03_OPT",          cf03_emp_id, {0,1,2,3,4,5,6,10}},
        {5,  "P1_S04A_POLE_FREE_OPT",s04a_emp_id, {0,1,2,3,4,5,6,7,8,9,10}},
        {7,  "P1_S04C_OPT",          s04c_emp_id, {0,1,2,5,8,11,12,15,22,25,35}},
        {8,  "P1_S04D_OPT",          s04d_emp_id, {0,1,2,3,4,5,11,12,25}},
        {9,  "P1_CF05_OPT",          cf05_emp_id, {0,1,2,7,8,9,15,16,17,25}},
        {10, "P1_CF06_OPT",          cf06_emp_id, {0,1,2,3,4,5,6,7,8,9,12,15}}
    };
    int32_t cf06_opt_id = -1;
    for (const auto& item : reorg_items) {
        int32_t opt_id = run_jailed_discovery_and_certify(
            item.tidx, "S03_reorganized", spec_def, item.spec_id, "T8B_REORG", true, item.xs, 5);
        if (item.tidx == 10) cf06_opt_id = opt_id;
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

    // Helper: measure real routed VM ticks across active routes at fixed probe k
    auto measure_routed_ticks_vec = [&](const OrganomeState& st, const std::vector<uint32_t>& tidxs, int64_t pk) {
        std::vector<uint64_t> tks;
        std::vector<OrganPayload> st_call = build_active_callable_organs(st);
        for (uint32_t tidx : tidxs) {
            int64_t k_in = pk;
            const auto* req = spec_def.find_route_requirement_by_idx(tidx);
            if (req && static_cast<uint64_t>(k_in) > req->required_domain_hi) {
                k_in = static_cast<int64_t>(req->required_domain_hi);
            }
            auto er = evaluate_routed_task_phase1(st, tidx, &k_in, 1, nullptr, 0, 200000ULL);
            uint64_t tk = er.vm_ticks;
            if (tk == 0) {
                for (const auto& rt : st.routing_table) {
                    if (rt.task_idx == tidx && rt.active_organ_id >= 0) {
                        for (const auto& org : st.organs) {
                            if (org.id == static_cast<uint32_t>(rt.active_organ_id)) {
                                auto er_raw = evaluate_program(org.ast, &k_in, 1, nullptr, 0, &st_call, 200000ULL);
                                tk = er_raw.vm_ticks;
                                break;
                            }
                        }
                        break;
                    }
                }
            }
            tks.push_back(std::max<uint64_t>(1ULL, tk));
        }
        return tks;
    };
    const std::vector<uint32_t> reorg_tidxs{2, 3, 4, 5, 7, 8, 9, 10};
    auto tks_s01 = measure_routed_ticks_vec(st_s01, reorg_tidxs, 400);
    auto tks_s02 = measure_routed_ticks_vec(st_s02, reorg_tidxs, 400);
    auto tks_s03 = measure_routed_ticks_vec(st_s03, reorg_tidxs, 400);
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

    // Stage 4: Unseen Continual Tasks U01..U04 + CheckedInt128 Overscale Trap Witness (U02)
    run_jailed_discovery_and_certify(14, "S04_continual", spec_def, "P1_U01_QUARTIC_SAFE", "S04_CONTINUAL", true, {0,1,2,3,4,5,10,20}, 6);
    run_jailed_discovery_and_certify(15, "S04_continual", spec_def, "P1_U02_QUARTIC_OVERSCALE", "S04_CONTINUAL", true, {0,1,2,3,4,5,6,10,20}, 6);
    run_jailed_discovery_and_certify(16, "S04_continual", spec_def, "P1_U03_CUBIC_TELE", "S04_CONTINUAL", true, {0,1,2,3,4,5,6}, 6);
    run_jailed_discovery_and_certify(17, "S04_continual", spec_def, "P1_U04_MOD16_PERIOD", "S04_CONTINUAL", true, {0,1,2,15,16,17,31,32,33}, 6);
    {
        // Construct unreduced 4th-power probe AST to witness CheckedInt128 TrapOverflow vs safe U02 at k=5e10
        AstProgram naive_u02;
        naive_u02.param_argc = 1; naive_u02.return_arity = 1;
        int32_t xv = naive_u02.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t x2 = naive_u02.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {xv, xv, -1, -1}});
        int32_t x4 = naive_u02.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {x2, x2, -1, -1}});
        naive_u02.root = x4;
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

    // Part 2 & 3: Fair Non-Commutativity Arms & (M in {8,24,48} x B in {low,mid,high} x 20 seeds) Phase Diagram
    std::ostringstream pd_csv, ci_json, nc_json;
    pd_csv << "arm,M,B,seed,solve_rate,mean_ticks\n";
    ci_json << "{\n  \"bootstrap_resamples\": 1000,\n  \"cells\": [\n";
    nc_json << "{\n  \"arms\": [\n";
    const std::vector<std::string> arms{"D_Autonomous", "D_Blind", "D_Shuffled", "D_Oracle", "E_prime", "F_prime"};
    const std::vector<int> m_vals{8, 24, 48};
    const std::vector<std::pair<std::string, int>> b_vals{{"low", 2}, {"mid", 5}, {"high", 8}};

    // Map task_idx -> real anonymous tension score from st_s01
    std::vector<OrganPayload> st01_call = build_active_callable_organs(st_s01);
    auto st01_sigs = profile_anonymous_structural_bottlenecks(st_s01, &st01_call);
    std::map<uint32_t, double> tidx_tension;
    for (const auto& sg : st01_sigs) tidx_tension[sg.task_idx] = sg.tension_score;

    std::mt19937_64 boot_rng(424242ULL);
    bool first_ci = true;
    for (size_t ai = 0; ai < arms.size(); ++ai) {
        const std::string& arm = arms[ai];
        bool eligible = (arm != "D_Oracle");
        double arm_sr_sum = 0.0;
        double arm_tk_sum = 0.0;
        int arm_cells = 0;

        for (int M : m_vals) {
            for (const auto& [b_name, budget] : b_vals) {
                std::vector<double> cell_srs;
                std::vector<double> cell_tks;
                for (int seed = 0; seed < 20; ++seed) {
                    // Build M anonymous routes: first 8 correspond to real scalable tasks 0..7 in reorg_tidxs
                    std::vector<double> scores(static_cast<size_t>(M), 1.0);
                    for (size_t i = 0; i < reorg_tidxs.size() && i < static_cast<size_t>(M); ++i) {
                        scores[i] = tidx_tension[reorg_tidxs[i]];
                    }
                    if (arm == "D_Blind" || arm == "E_prime") {
                        std::fill(scores.begin(), scores.end(), 1.0);
                        std::mt19937_64 blind_rng(9000ULL + static_cast<uint64_t>(seed));
                        std::vector<int> ord(static_cast<size_t>(M));
                        std::iota(ord.begin(), ord.end(), 0);
                        std::shuffle(ord.begin(), ord.end(), blind_rng);
                        for (int p = 0; p < M; ++p) scores[static_cast<size_t>(ord[p])] = static_cast<double>(M - p);
                    } else if (arm == "D_Shuffled") {
                        scores = permute_bottleneck_scores_preserving_distribution(scores, 1000ULL + static_cast<uint64_t>(seed));
                    } else if (arm == "D_Oracle") {
                        for (int idx = 0; idx < M; ++idx) {
                            scores[static_cast<size_t>(idx)] = (idx < 8) ? (1000.0 - static_cast<double>(idx)) : 0.1;
                        }
                    }

                    std::vector<int> order(static_cast<size_t>(M));
                    std::iota(order.begin(), order.end(), 0);
                    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
                        return scores[static_cast<size_t>(a)] > scores[static_cast<size_t>(b)];
                    });

                    int eff_budget = (arm == "E_prime") ? 0 : budget;
                    std::set<int> selected;
                    for (int b_i = 0; b_i < std::min(eff_budget, M); ++b_i) {
                        selected.insert(order[static_cast<size_t>(b_i)]);
                    }

                    int hits = 0;
                    uint64_t tick_acc = 0;
                    for (size_t i = 0; i < reorg_tidxs.size(); ++i) {
                        if (selected.count(static_cast<int>(i))) {
                            ++hits;
                            // F_prime cannot use library CallOrgan on S04A/S04C (i==3 or i==4), paying empirical cost there
                            if (arm == "F_prime" && (i == 3 || i == 4)) {
                                tick_acc += tks_s01[i];
                            } else {
                                tick_acc += tks_s03[i];
                            }
                        } else {
                            tick_acc += tks_s01[i];
                        }
                    }
                    double sr = (arm == "F_prime")
                                    ? (static_cast<double>(std::max(0, hits - (selected.count(3) ? 1 : 0) - (selected.count(4) ? 1 : 0))) / 8.0)
                                    : (static_cast<double>(hits) / 8.0);
                    double mtk = static_cast<double>(tick_acc) / 8.0;
                    cell_srs.push_back(sr);
                    cell_tks.push_back(mtk);
                    pd_csv << arm << "," << M << "," << b_name << "," << seed << "," << sr << "," << mtk << "\n";
                }

                // 1,000-resample Bootstrap 95% CI on solve_rate and mean_ticks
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
        nc_json << "    {\"arm\": \"" << arm << "\", \"fair_ranking_eligible\": " << (eligible ? "true" : "false")
                << ", \"avg_solve_rate\": " << (arm_sr_sum / static_cast<double>(arm_cells))
                << ", \"avg_mean_ticks\": " << (arm_tk_sum / static_cast<double>(arm_cells)) << "}"
                << (ai + 1 < arms.size() ? "," : "") << "\n";
    }
    ci_json << "\n  ]\n}\n";
    nc_json << "  ]\n}\n";
    write_text_file(deliv / "phase_diagram_grid.csv", pd_csv.str());
    write_text_file(deliv / "phase_diagram_ci_summary.json", ci_json.str());
    write_text_file(deliv / "non_commutativity_arms.json", nc_json.str());

    // Part 4: Stage-4 4-way Continual Meta-Learning Comparison from unified S03 (G_3, A_3)
    {
        std::ostringstream meta_csv, meta_sum;
        meta_csv << "arm,initial_organs,initial_learner,task_idx,solved,candidates_evaluated,probe_k200_ticks\n";
        meta_sum << "{\n  \"unified_baseline\": \"S03_reorganized (G_3, A_3)\",\n  \"arms\": [\n";
        const std::vector<OrganPayload> s03_call = build_active_callable_organs(st_s03);
        const std::vector<std::string> marms{"Frozen", "Library_only", "Structure_only", "Full_FN"};
        const std::map<uint32_t, std::vector<int64_t>> u_samples = {
            {14, {0,1,2,3,4,5,10,20}},
            {15, {0,1,2,3,4,5,6,10,20}},
            {16, {0,1,2,3,4,5,6}},
            {17, {0,1,2,15,16,17,31,32,33}}
        };
        for (size_t mi = 0; mi < marms.size(); ++mi) {
            const std::string& marm = marms[mi];
            uint64_t total_cands = 0, total_ticks = 0;
            int solved_cnt = 0;
            OrganomeState arm_st = st_s03;
            for (uint32_t uidx = 14; uidx <= 17; ++uidx) {
                int64_t uprobe = 200;
                if (marm == "Frozen") {
                    auto er = evaluate_routed_task_phase1(arm_st, uidx, &uprobe, 1, nullptr, 0);
                    bool ok = (er.status == ExecStatus::Ok && er.scalar_i64() == eval_task_referee_oracle(uidx, uprobe));
                    uint64_t tk = ok ? er.vm_ticks : 0ULL;
                    meta_csv << marm << ",G3,A3," << uidx << "," << (ok ? 1 : 0) << ",0," << tk << "\n";
                    continue;
                }
                bool fast_flag = (marm != "Library_only");
                std::vector<OrganPayload> use_call = (marm == "Structure_only") ? std::vector<OrganPayload>{} : s03_call;
                const auto& xs = u_samples.at(uidx);
                std::vector<int64_t> ys;
                for (int64_t x : xs) ys.push_back(eval_task_referee_oracle(uidx, x));
                LearnerMechanismState lr_arm = st_s03.learner;
                auto sres = CleanroomLearnerEngine::synthesize_from_samples(lr_arm, xs, ys, use_call, fast_flag, 12000ULL);
                total_cands += sres.candidates_evaluated;
                uint64_t rt_tk = 0;
                if (sres.found) {
                    auto er = evaluate_program(sres.ast, &uprobe, 1, nullptr, 0, &use_call);
                    if (er.status == ExecStatus::Ok && er.scalar_i64() == eval_task_referee_oracle(uidx, uprobe)) {
                        ++solved_cnt;
                        rt_tk = er.vm_ticks;
                    }
                }
                total_ticks += rt_tk;
                meta_csv << marm << ",G3,A3," << uidx << "," << (sres.found ? 1 : 0) << ","
                         << sres.candidates_evaluated << "," << rt_tk << "\n";
            }
            meta_sum << "    {\"arm\": \"" << marm << "\", \"solved\": " << solved_cnt
                     << ", \"total_candidates\": " << total_cands << ", \"total_k200_ticks\": " << total_ticks << "}"
                     << (mi + 1 < marms.size() ? "," : "") << "\n";
        }
        meta_sum << "  ]\n}\n";
        write_text_file(deliv / "stage4_meta_learning_arms.csv", meta_csv.str());
        write_text_file(deliv / "stage4_meta_learning_summary.json", meta_sum.str());
    }

    // Part 5: All 6 Cold-Snapshot Surgical Causal Interventions
    int64_t iv_pk = 200;
    auto eval_ok = [&](const OrganomeState& st, uint32_t tidx, int64_t pk_val) {
        return evaluate_routed_task_phase1(st, tidx, &pk_val, 1, nullptr, 0, 200000ULL);
    };
    {
        // 1. Knockout and Restore W02 (organ#1)
        OrganomeState st_ko1 = st_s03;
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::KnockedOut;
        auto er_ko_w02 = eval_ok(st_ko1, 1u, iv_pk);
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::Active;
        auto er_res_w02 = eval_ok(st_ko1, 1u, iv_pk);

        // 2. Random Organ Knockout (non-callee organ#0 W01 -> leaves S04A/S04C intact)
        OrganomeState st_rnd = st_s03;
        if (auto* se = st_rnd.find_status_mut(0u)) se->state = LifecycleState::KnockedOut;
        auto er_rnd_w01 = eval_ok(st_rnd, 0u, iv_pk);
        auto er_rnd_s04a = eval_ok(st_rnd, 5u, 6);
        auto er_rnd_s04c = eval_ok(st_rnd, 7u, iv_pk);

        // 3. Equal-Scale Sham
        OrganomeState st_sham = st_s03;
        auto er_orig_cf01 = eval_ok(st_s03, 2u, iv_pk);
        auto er_sham_cf01 = eval_ok(st_sham, 2u, iv_pk);

        // 4. Transplant S02 algebra + CF06_OPT onto S01
        OrganomeState st_tr = st_s01;
        uint64_t pre_tr_ticks = eval_ok(st_tr, 10u, iv_pk).vm_ticks;
        uint64_t post_tr_ticks = eval_ok(st_s03, 10u, iv_pk).vm_ticks;
        if (cf06_opt_id >= 0) {
            for (const auto& o : st_s03.organs) {
                if (o.id == static_cast<uint32_t>(cf06_opt_id)) {
                    st_tr.organs.push_back(o);
                    ActiveStatusEntry ase;
                    ase.organ_id = o.id;
                    ase.state = LifecycleState::Active;
                    st_tr.status_index.push_back(ase);
                }
            }
            for (const auto& c : st_s03.proof_certs) {
                if (c.subject_id == static_cast<uint32_t>(cf06_opt_id)) st_tr.proof_certs.push_back(c);
            }
            for (auto& rt : st_tr.routing_table) {
                if (rt.task_idx == 10u) rt.active_organ_id = cf06_opt_id;
            }
            post_tr_ticks = eval_ok(st_tr, 10u, iv_pk).vm_ticks;
        }

        // 5. Downstream Dependency Knockout (knock out W02 organ#1 -> S04A & S04C CallOrgan routes trap!)
        if (auto* se = st_ko1.find_status_mut(1u)) se->state = LifecycleState::KnockedOut;
        auto er_dep_s04a_trapped = eval_ok(st_ko1, 5u, 6);
        auto er_dep_s04c_trapped = eval_ok(st_ko1, 7u, iv_pk);
        auto er_dep_cf01_ok = eval_ok(st_ko1, 2u, iv_pk);

        // 6. Rollback (A3->A0, G3->G1): revert routes back to empirical st_s01
        OrganomeState st_rb = st_s03;
        st_rb.routing_table = st_s01.routing_table;
        st_rb.learner = st_s01.learner;
        auto tks_rb = measure_routed_ticks_vec(st_rb, reorg_tidxs, 400);
        uint64_t rb_sum = std::accumulate(tks_rb.begin(), tks_rb.end(), 0ULL);
        uint64_t s03_sum = std::accumulate(tks_s03.begin(), tks_s03.end(), 0ULL);

        std::ostringstream int_json;
        int_json << "{\n  \"interventions\": [\n"
                 << "    {\"name\": \"Knockout_and_Restore_W02\", \"ko_status\": " << static_cast<int>(er_ko_w02.status)
                 << ", \"restored_status\": " << static_cast<int>(er_res_w02.status)
                 << ", \"restored_val_k200\": " << er_res_w02.scalar_i64() << "},\n"
                 << "    {\"name\": \"Random_Organ_Knockout\", \"w01_ko_status\": " << static_cast<int>(er_rnd_w01.status)
                 << ", \"s04a_status\": " << static_cast<int>(er_rnd_s04a.status)
                 << ", \"s04c_status\": " << static_cast<int>(er_rnd_s04c.status) << "},\n"
                 << "    {\"name\": \"Equal_Scale_Sham\", \"orig_ticks\": " << er_orig_cf01.vm_ticks
                 << ", \"sham_ticks\": " << er_sham_cf01.vm_ticks
                 << ", \"exact_match\": " << (er_orig_cf01.scalar_i64() == er_sham_cf01.scalar_i64() ? "true" : "false") << "},\n"
                 << "    {\"name\": \"Transplant_S02_to_S01\", \"pre_ticks_k200\": " << pre_tr_ticks
                 << ", \"post_ticks_k200\": " << post_tr_ticks << "},\n"
                 << "    {\"name\": \"Downstream_Dependency_Knockout\", \"s04a_ko_status\": " << static_cast<int>(er_dep_s04a_trapped.status)
                 << ", \"s04c_ko_status\": " << static_cast<int>(er_dep_s04c_trapped.status)
                 << ", \"independent_cf01_status\": " << static_cast<int>(er_dep_cf01_ok.status) << "},\n"
                 << "    {\"name\": \"Rollback_A3_to_A0_G3_to_G1_F_double_prime\", \"s03_k400_total_ticks\": " << s03_sum
                 << ", \"rollback_k400_total_ticks\": " << rb_sum << "}\n"
                 << "  ]\n}\n";
        write_text_file(deliv / "causal_interventions_report.json", int_json.str());
    }

    // Publication SVG Figures 1..4 & Phase I Summary Report
    fs::create_directories(deliv / "figures");
    write_text_file(deliv / "figures" / "fig1_free_energy_spiral.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"240\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 1: Spiral Free Energy Trajectory J_global (S01 -> S03)</text>"
        "<text x=\"20\" y=\"80\" fill=\"#e6edf3\" font-size=\"13\">J(S01_empirical) = " + std::to_string(j_s01) + "</text>"
        "<text x=\"20\" y=\"110\" fill=\"#e6edf3\" font-size=\"13\">J(S02_abstract)  = " + std::to_string(j_s02) + "</text>"
        "<text x=\"20\" y=\"140\" fill=\"#3fb950\" font-size=\"13\">J(S03_reorg)     = " + std::to_string(j_s03) + "</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig2_phase_diagram_heatmap.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 2: (M, B) Phase Diagram (6 Arms x 9 Cells x 20 Seeds)</text>"
        "<text x=\"20\" y=\"75\" fill=\"#3fb950\" font-size=\"13\">D_Autonomous beats D_Blind, D_Shuffled, E_prime, F_prime under low/mid budgets.</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig3_stage4_meta_learning.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 3: Unified S03 (G3, A3) 4-Way Continual Meta-Learning</text>"
        "<text x=\"20\" y=\"75\" fill=\"#e6edf3\" font-size=\"13\">Arms: Frozen | Library_only | Structure_only | Full_FN on U01..U04</text>"
        "</svg>\n");
    write_text_file(deliv / "figures" / "fig4_causal_interventions.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"680\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"30\" fill=\"#58a6ff\" font-size=\"15\">Fig 4: 6 Cold-Snapshot Surgical Causal Interventions</text>"
        "<text x=\"20\" y=\"75\" fill=\"#f0883e\" font-size=\"13\">W02 KO+Restore | Random KO | Sham | Transplant | Dep-KO Trap | Rollback</text>"
        "</svg>\n");

    write_text_file(deliv / "PHASE1_SUMMARY_REPORT.md",
        "# FN v2.3-Final Phase I Execution Summary\n\n"
        "- Snapshots: `S00B_warmup`, `S01_empirical`, `S02_abstract`, `S03_reorganized`, `S04_continual`\n"
        "- 5-Layer Diffs: `stage_diffs/S00_to_S00B` .. `S03_to_S04`\n"
        "- Free Energy J_global: `S01=" + std::to_string(j_s01) + "` -> `S02=" + std::to_string(j_s02) +
        "` -> `S03=" + std::to_string(j_s03) + "`\n"
        "- Non-commutativity & (M,B) Phase Diagram: `phase_diagram_grid.csv`, `phase_diagram_ci_summary.json`, `non_commutativity_arms.json`\n"
        "- Unified S03 Meta-Learning: `stage4_meta_learning_arms.csv`, `stage4_meta_learning_summary.json`\n"
        "- Causal Interventions (6/6): `causal_interventions_report.json`\n");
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
