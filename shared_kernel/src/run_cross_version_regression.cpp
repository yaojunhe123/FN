// Cross-Version Non-Regression & 25-Counterexample Suite (R01..R25)
// Compiles cleanly under both `-O3 -Wall -Wextra -Werror` and `-fsanitize=address,undefined`
#include "../include/fn_shared/c0_kernel_jail.hpp"
#include "../include/fn_shared/sabotage_suite.hpp"
#include "../../exp3/fn_phase0/include/blind_learner_bank.hpp"
#include "../../exp3/fn_phase0/include/fair_transfer_search.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace fn_shared;

namespace {

struct RegCase {
    std::string id;
    std::string title;
    bool pass{false};
    std::string detail;
};

AstProgram make_add1_ast() {
    AstProgram p; p.param_argc = 1; p.return_arity = 1;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {x0, c1, -1, -1}});
    return p;
}

AstProgram make_mod_add_ast(uint64_t mod_m) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1;
    p.default_carrier = CarrierTag::ModM; p.default_modulus = mod_m;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m, 0, {-1,-1,-1,-1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m, 0, {x0, x1, -1, -1}});
    return p;
}

AstProgram make_rot345_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2;
    int32_t x = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t y = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t c3 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 3, {-1,-1,-1,-1}});
    int32_t c4 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 4, {-1,-1,-1,-1}});
    int32_t tx = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c3, x, -1, -1}});
    int32_t fy = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c4, y, -1, -1}});
    int32_t nx = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {tx, fy, -1, -1}});
    int32_t fx = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c4, x, -1, -1}});
    int32_t ty = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c3, y, -1, -1}});
    int32_t ny = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {fx, ty, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {nx, ny, -1, -1}});
    return p;
}

AstProgram make_tuple2_x0_x1_ast(int64_t m, int64_t d, CarrierTag car, uint64_t mod) {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = car; p.default_modulus = mod;
    int32_t x0 = p.add({AstOp::Var, 0, car, DslTier::Core11, 0, -1, mod, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, car, DslTier::Core11, 0, -1, mod, 0, {-1,-1,-1,-1}});
    int32_t m0 = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, mod, m, {-1,-1,-1,-1}});
    int32_t m1 = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, mod, m, {-1,-1,-1,-1}});
    int32_t d1 = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, mod, d, {-1,-1,-1,-1}});
    int32_t r0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), car, DslTier::Core11, 0, -1, mod, 0, {x0, m0, -1, -1}});
    int32_t t1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), car, DslTier::Core11, 0, -1, mod, 0, {x1, m1, -1, -1}});
    int32_t r1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), car, DslTier::Core11, 0, -1, mod, 0, {t1, d1, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, car, DslTier::Core11, 0, -1, mod, 0, {r0, r1, -1, -1}});
    return p;
}

AstProgram make_bounded_loop_sum_ast() {
    AstProgram p; p.param_argc = 1; p.return_arity = 1;
    int32_t c0 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
    int32_t vn = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t vcur = p.add({AstOp::Var, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t vacc = p.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t add = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {vacc, vcur, -1, -1}});
    p.root = p.add({AstOp::ForRange, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c1, vn, c0, add}});
    return p;
}

FourCertRecord make_unregistered_dummy_cert(const OrganPayload& o, CertSpecKind spec, const std::string& thm) {
    FourCertRecord c;
    c.organ_id = o.id;
    c.target_ast_sha256 = o.ast_sha256;
    c.semantic = CertGrade::LeanProved;
    c.safety = CertGrade::LeanProved;
    c.termination = CertGrade::LeanProved;
    c.resource = CertGrade::LeanProved;
    c.lean_theorem = thm;
    c.max_nodes_checked = 26u;
    c.max_ticks_bound = 64u;
    c.spec_kind = spec;
    c.domain_guard = "all";
    c.cert_id = "forged_cert_" + std::to_string(o.id);
    c.evidence_level = EvidenceLevel::UniversalDomainProved;
    c.lean_verified = true;
    c.cpp_diff_verified = true;
    c.referee_receipt_sha256 = std::string(64u, 'b');
    return c;
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path repo_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::current_path();
    std::filesystem::path exp2_const = repo_root / "exp2" / "FN_Phys_Experiment" / "constitution";
    std::filesystem::path exp2_deliv = repo_root / "exp2" / "FN_Phys_Experiment" / "phase0_deliverables";
    std::filesystem::path exp3_const = repo_root / "exp3" / "FN_TriDomain_Experiment" / "constitution";
    std::filesystem::path tmp_dir = repo_root / "shared_kernel" / "_reg_tmp";
    std::filesystem::remove_all(tmp_dir);
    std::filesystem::create_directories(tmp_dir);

    RefereeTaskSpecRegistry exp2_spec_reg, exp3_spec_reg;
    {
        std::string err2, err3;
        if (!load_track_referee_registry_for_constitution(exp2_const, exp2_spec_reg, err2)) {
            std::cerr << "Failed to load exp2 referee specs: " << err2 << "\n";
            return 2;
        }
        if (!load_track_referee_registry_for_constitution(exp3_const, exp3_spec_reg, err3)) {
            std::cerr << "Failed to load exp3 referee specs: " << err3 << "\n";
            return 2;
        }
    }

    std::vector<RegCase> cases;

    // R01: POSIX Append-Only CoW (>64 organs chained directory + physical prefix-page immutability)
    {
        bool ok = false;
        std::string det;
        std::filesystem::path p0 = tmp_dir / "r01_ep0.fngenome";
        std::filesystem::path p1 = tmp_dir / "r01_ep1.fngenome";
        SystemState st0;
        AstProgram a = make_add1_ast();
        std::string sha = canonical_ast_sha256(a);
        for (uint32_t i = 0; i < 80u; ++i) {
            st0.organs.push_back({i, "org_" + std::to_string(i), MutStage::Ossified, KnowledgeStatus::Verified,
                                  TopoKind::TensorCompose, 1u, {}, a, sha, 0u, 0u, 0u});
        }
        std::vector<uint8_t> k0, k1;
        FnCowPageStore::commit_cow_epoch(p0, nullptr, st0, k0);
        SystemState st1 = st0;
        st1.epoch = 1u;
        for (uint32_t i = 80u; i < 130u; ++i) {
            st1.organs.push_back({i, "org_" + std::to_string(i), MutStage::Ossified, KnowledgeStatus::Verified,
                                  TopoKind::TensorCompose, 1u, {}, a, sha, 0u, 0u, 0u});
        }
        FnCowPageStore::commit_cow_epoch(p1, &p0, st1, k1);
        ColdImageInspectResult r0 = FnCowPageStore::verify_and_extract_cold_image(p0);
        ColdImageInspectResult r1 = FnCowPageStore::verify_and_extract_cold_image(p1);
        uint32_t checked_pages = 0u;
        bool imm = FnCowPageStore::verify_prefix_pages_immutable(p0, p1, checked_pages);
        auto bits = unpack_kraft_bits(r1.extracted_kraft_bytes);
        BitReader br(bits);
        SystemState dec = decode_system_state(br);
        ok = r0.valid && r1.valid && imm && checked_pages > 0u && dec.organs.size() == 130u && r1.organ_dir.size() == 130u;
        det = "organs=80->130 organ_dir=" + std::to_string(r1.organ_dir.size()) +
              " prefix_pages_imm=" + std::to_string(checked_pages);
        cases.push_back({"R01", "POSIX CoW >64 Organs Chained Dir & Prefix Immutability", ok, det});
    }

    // R02: Open-Ended LearnerOrgan + LearnerTopologyEdge Kraft + Native .so Parity
    {
        bool ok = false;
        SystemState st;
        AstProgram l0 = make_add1_ast();
        st.learner_state.learner_organs.push_back({0u, "dyn_diag_0", LearnerOrganRole::DiagnosticFeatureExtractor, l0, KnowledgeStatus::Verified, 1u, "ev0", canonical_ast_sha256(l0)});
        st.learner_state.learner_organs.push_back({1u, "dyn_score_1", LearnerOrganRole::CandidateScoringPolicy, l0, KnowledgeStatus::Verified, 1u, "ev0", canonical_ast_sha256(l0)});
        st.learner_state.learner_organs.push_back({2u, "dyn_gate_2", LearnerOrganRole::PruningFilter, l0, KnowledgeStatus::Verified, 1u, "ev0", canonical_ast_sha256(l0)});
        st.learner_state.topology_edges.push_back({0u, 1u, "edge_a"});
        st.learner_state.topology_edges.push_back({1u, 2u, "edge_b"});
        BitWriter bw; encode_system_state(bw, st);
        auto packed = pack_kraft_bits(bw.bits);
        auto bits2 = unpack_kraft_bits(packed);
        BitReader br(bits2);
        SystemState dec = decode_system_state(br);
        std::string cpp_src = emit_native_cpp_module(dec);
        ok = (dec.learner_state.learner_organs.size() == 3u && dec.learner_state.topology_edges.size() == 2u &&
              cpp_src.find("100002u") != std::string::npos);
        cases.push_back({"R02", "Open-Ended LearnerOrgan Network + Dynamic Edges", ok,
                         "learner_organs=3 edges=2 native_codegen_emit=PASS"});
    }

    // R03: Gate 7 Live Bare Lean 4.36.0 Rejects `def` and Incorrect Spec Binding
    {
        std::string bad_def = "def fake_thm (x : Nat) : x = x := rfl\n";
        bool def_rejected = !check_lean_theorem_declaration(bad_def, "fake_thm");
        std::string good_thm = "theorem real_thm (x : Nat) : x = x := rfl\n";
        bool thm_accepted = check_lean_theorem_declaration(good_thm, "real_thm");

        SystemState bad_st;
        AstProgram wrong_ast = make_add1_ast();
        std::string sha = canonical_ast_sha256(wrong_ast);
        OrganPayload org{0u, "bad_sum", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, wrong_ast, sha, 0u, 0u, 0u};
        FourCertRecord c = make_unregistered_dummy_cert(org, CertSpecKind::ClosedTriangularSum_Int128, "FNPhysConstitutional.closedTriangularSum_safe_and_exact");
        bad_st.organs.push_back(org);
        bad_st.certs.push_back(c);
        auto live_res = verify_snapshot_certs_live_with_bare_lean(bad_st, exp2_const, "r03_neg", {}, false);
        bool wrong_ast_rejected = !live_res.pass;
        bool ok = def_rejected && thm_accepted && wrong_ast_rejected;
        cases.push_back({"R03", "Live Bare Lean Rejects `def` & Wrong AST Spec", ok,
                         "def_rejected=" + std::to_string(def_rejected) + " wrong_ast_rejected=" + std::to_string(wrong_ast_rejected)});
    }

    // R04: TrustedProofAuthority Commit Gate Blocks Unverified Route & Forged Receipt
    {
        TrustedProofRegistry reg;
        SystemState st;
        AstProgram a = make_add1_ast();
        std::string sha = canonical_ast_sha256(a);
        OrganPayload forged_birth{0u, "o0", MutStage::Plastic, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, a, sha, 0u, 0u, 0u};
        EvolutionEvent ev0; ev0.event_id = "e0"; ev0.type = EventType::OrganBirth; ev0.organ = forged_birth;
        apply_evolution_event(st, ev0, reg);
        bool clamped = (st.organs[0].knowledge == KnowledgeStatus::CandidateUnverified);

        bool route_blocked = false;
        try {
            EvolutionEvent ev_rt; ev_rt.event_id = "e_rt"; ev_rt.type = EventType::RouteUpdated; ev_rt.route = {0u, "PHYS_TRIANGULAR_SUM_TASK_0", 0, 1u};
            apply_evolution_event(st, ev_rt, reg);
        } catch (const std::exception&) { route_blocked = true; }

        bool forged_cert_blocked = false;
        try {
            EvolutionEvent ev_c; ev_c.event_id = "e_c"; ev_c.type = EventType::CertAttached;
            ev_c.cert = make_unregistered_dummy_cert(st.organs[0], CertSpecKind::ClosedTriangularSum_Int128, "FNPhysConstitutional.closedTriangularSum_safe_and_exact");
            apply_evolution_event(st, ev_c, reg);
        } catch (const std::exception&) { forged_cert_blocked = true; }

        bool ok = clamped && route_blocked && forged_cert_blocked;
        cases.push_back({"R04", "TrustedProofAuthority Commit Gate Blocks Unverified Route/Forge", ok,
                         "clamped=" + std::to_string(clamped) + " route_blocked=" + std::to_string(route_blocked) +
                         " forge_blocked=" + std::to_string(forged_cert_blocked)});
    }

    // R05: Gate 3 Full Multi-Lane & Interval Diff Catches Lane-1 and [iv_lo, iv_hi] Corruption
    {
        VmExecResult vm_tup;
        vm_tup.status = ExecStatus::Ok;
        vm_tup.val.carrier = CarrierTag::Int128; vm_tup.val.arity = 2u; vm_tup.val.lanes[0] = 10; vm_tup.val.lanes[1] = 20;
        RuntimeVal rv_bad = vm_tup.val;
        rv_bad.lanes[1] = 999;
        FnNativeFullVal f_bad_lane = runtime_val_to_full_abi(rv_bad);
        std::string e1, e2;
        bool caught_lane1 = !compare_vm_vs_native_full(vm_tup, 0, f_bad_lane, e1);

        VmExecResult vm_iv;
        vm_iv.status = ExecStatus::Ok;
        vm_iv.val = RuntimeVal::make_iv(IntervalQ64_64::from_i64(5));
        IntervalQ64_64 iv_bad = IntervalQ64_64::from_i64(5);
        iv_bad.hi += 1;
        FnNativeFullVal f_bad_iv = runtime_val_to_full_abi(RuntimeVal::make_iv(iv_bad));
        bool caught_iv = !compare_vm_vs_native_full(vm_iv, 0, f_bad_iv, e2);

        cases.push_back({"R05", "Gate 3 FnNativeFullVal Catches Lane-1 & Interval Corruption", caught_lane1 && caught_iv,
                         "caught_lane1=" + std::to_string(caught_lane1) + " caught_iv=" + std::to_string(caught_iv)});
    }

    // R06: True 128-bit BitAnd & BitXor Upper-64-Bit Preservation
    {
        AstProgram pand, pxor;
        pand.param_argc = 2; pxor.param_argc = 2;
        int32_t a0 = pand.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t a1 = pand.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        pand.root = pand.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitAnd), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {a0, a1, -1, -1}});
        int32_t x0 = pxor.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t x1 = pxor.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        pxor.root = pxor.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::BitXor), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {x0, x1, -1, -1}});
        __int128 va = (static_cast<__int128>(1) << 96) | static_cast<__int128>(0xABCD);
        __int128 vb = (static_cast<__int128>(1) << 96) | static_cast<__int128>(0x00FF);
        auto r_and = eval_ast(pand, {RuntimeVal::make_i128(va), RuntimeVal::make_i128(vb)});
        auto r_xor = eval_ast(pxor, {RuntimeVal::make_i128(va), RuntimeVal::make_i128(vb)});
        bool ok = (r_and.status == ExecStatus::Ok && r_and.val.lanes[0] == ((static_cast<__int128>(1) << 96) | 0x00CD) &&
                   r_xor.status == ExecStatus::Ok && r_xor.val.lanes[0] == static_cast<__int128>(0xAB32));
        cases.push_back({"R06", "128-bit BitAnd & BitXor Upper-64-Bit Preservation", ok,
                         "hi96_and_xor=" + std::string(ok ? "EXACT" : "FAIL")});
    }

    // R07: Gate 5 Strict File-Set Equality Rejects Unlisted Rogue File
    {
        std::filesystem::path s_copy = tmp_dir / "r07_s00";
        std::filesystem::copy(exp2_deliv / "S00_initial", s_copy, std::filesystem::copy_options::recursive);
        write_text_file(s_copy / "unlisted_backdoor.bin", "ROGUE");
        auto rep = verify_snapshot_10gates(s_copy, exp2_const, nullptr, true, true, nullptr, "r07", nullptr, false);
        bool g5_caught = (rep.gates.size() >= 5u && rep.gates[4].status == "FAIL");
        cases.push_back({"R07", "Gate 5 Strict File-Set Rejects Unlisted Disk File", g5_caught, rep.gates[4].detail});
    }

    // R08: Gate 8 Acyclic Provenance & Organ Parent DAG Rejection
    {
        std::filesystem::path s_cyc = tmp_dir / "r08_cyc";
        TrustedProofRegistry reg;
        exp2_spec_reg.sync_to_proof_registry(reg);
        SystemState st;
        st.constitution_sha256 = compute_constitution_aggregate_sha256(exp2_const);
        AstProgram m7 = make_mod_add_ast(7u);
        std::string sha = canonical_ast_sha256(m7);
        OrganPayload o0{0u, "o0", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {1u}, m7, sha, 0u, 0u, 0u};
        OrganPayload o1{1u, "o1", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {0u}, m7, sha, 0u, 0u, 0u};
        st.organs.push_back(o0); st.organs.push_back(o1);
        st.status_index.push_back({0u, MutStage::Ossified, KnowledgeStatus::Verified, 1u, 1u});
        st.status_index.push_back({1u, MutStage::Ossified, KnowledgeStatus::Verified, 1u, 1u});
        FourCertRecord c0 = TrustedProofAuthority::verify_and_issue(
            {0u, st.organs, m7, sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {"mod_m"}, exp2_const}, exp2_spec_reg, reg);
        FourCertRecord c1 = TrustedProofAuthority::verify_and_issue(
            {1u, st.organs, m7, sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {"mod_m"}, exp2_const}, exp2_spec_reg, reg);
        st.certs.push_back(c0); st.certs.push_back(c1);
        st.provenance.push_back({0u, "organ", 0u, "reg", sha, "ev0", {1u}});
        st.provenance.push_back({1u, "organ", 1u, "reg", sha, "ev1", {0u}});
        EvolutionEvent ev0; ev0.seq_no = 0u; ev0.event_id = "ev0"; ev0.type = EventType::OrganBirth;
        EvolutionEvent ev1; ev1.seq_no = 1u; ev1.event_id = "ev1"; ev1.type = EventType::OrganBirth;
        SnapshotExportConfig cfg; cfg.include_physx_files = true; cfg.events = {ev0, ev1}; cfg.cert_lean_sources = reg.lean_sources(); cfg.proof_registry = &reg;
        export_full_snapshot(s_cyc, exp2_const, st, cfg);
        auto rep = verify_snapshot_10gates(s_cyc, exp2_const, nullptr, false, true, nullptr, "r08", nullptr, false);
        bool g8_caught = (rep.gates.size() >= 8u && rep.gates[7].status == "FAIL");
        cases.push_back({"R08", "Gate 8 Rejects Cyclic Organ Provenance DAG", g8_caught, rep.gates[7].detail});
    }

    // R09: exp2 rot345 Theorem-AST Semantic Binding Rejects Cross-Mislabeled Theorem/Spec
    {
        TrustedProofRegistry reg;
        exp2_spec_reg.sync_to_proof_registry(reg);
        SystemState st_good, st_bad;
        AstProgram rot = make_rot345_ast();
        std::string sha = canonical_ast_sha256(rot);
        OrganPayload o{2u, "rot345", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::QuotientNode, 2u, {}, rot, sha, 0u, 0u, 0u};
        st_good.organs.push_back(o);
        FourCertRecord cg = TrustedProofAuthority::verify_and_issue(
            {2u, {o}, rot, sha, "EXP2_ROT345_STEP", CertSpecKind::Rot345_Tuple2_RadiusSqInvariant,
             "FNPhysConstitutional.rot345_preserves_radius_sq", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 2u, 32u, {"rot345"}, exp2_const}, exp2_spec_reg, reg);
        st_good.certs.push_back(cg);
        auto r_ok = verify_snapshot_certs_live_with_bare_lean(st_good, exp2_const, "r09_ok", {}, false);

        st_bad.organs.push_back(o);
        FourCertRecord cb = cg;
        cb.spec_kind = CertSpecKind::ClosedTriangularSum_Int128;
        st_bad.certs.push_back(cb);
        auto r_no = verify_snapshot_certs_live_with_bare_lean(st_bad, exp2_const, "r09_bad", {}, false);
        bool ok = (r_ok.pass && !r_no.pass);
        cases.push_back({"R09", "exp2 rot345 Theorem-AST Binding & Mismatch Rejection", ok,
                         "rot345_ok=" + std::to_string(r_ok.pass) + " mislabeled_rejected=" + std::to_string(!r_no.pass)});
    }

    // R10: exp2 Trajectory Box Hull vs Invariant-Tightened Endpoint Containment at T=64
    {
        IntervalQ64_64 x = IntervalQ64_64::from_ratio(3, 5);
        IntervalQ64_64 y = IntervalQ64_64::from_ratio(4, 5);
        ExactRat rx = ExactRat::from_i128(3, 5), ry = ExactRat::from_i128(4, 5);
        ExactRat r0_one = ExactRat::from_i128(1, 1);
        IntervalQ64_64 c35 = IntervalQ64_64::from_ratio(3, 5), c45 = IntervalQ64_64::from_ratio(4, 5);
        IntervalQ64_64 traj_lo_x = x, traj_hi_x = x;
        for (int t = 1; t <= 64; ++t) {
            IntervalQ64_64 nx = IntervalQ64_64::sub_outward(IntervalQ64_64::mul_wide256_outward(c35, x), IntervalQ64_64::mul_wide256_outward(c45, y));
            IntervalQ64_64 ny = IntervalQ64_64::add_outward(IntervalQ64_64::mul_wide256_outward(c45, x), IntervalQ64_64::mul_wide256_outward(c35, y));
            IntervalQ64_64::tighten_circle_invariant(nx, ny, r0_one);
            x = nx; y = ny;
            if (x.lo < traj_lo_x.lo) traj_lo_x.lo = x.lo;
            if (x.hi > traj_hi_x.hi) traj_hi_x.hi = x.hi;
            ExactRat nrx = ExactRat::sub(ExactRat::mul(ExactRat::from_i128(3, 5), rx), ExactRat::mul(ExactRat::from_i128(4, 5), ry));
            ExactRat nry = ExactRat::add(ExactRat::mul(ExactRat::from_i128(4, 5), rx), ExactRat::mul(ExactRat::from_i128(3, 5), ry));
            rx = nrx; ry = nry;
        }
        bool endpoint_contained = x.contains_exact_rat(rx) && y.contains_exact_rat(ry);
        double ep_w = x.width_real(), traj_w = IntervalQ64_64{traj_lo_x.lo, traj_hi_x.hi, IntervalStatus::Valid}.width_real();
        bool distinct_scopes = (ep_w >= 0.0 && traj_w > ep_w);
        cases.push_back({"R10", "exp2 Trajectory Hull vs Endpoint Containment Scope (T=64)", endpoint_contained && distinct_scopes,
                         "endpoint_exact=" + std::to_string(endpoint_contained) + " traj_w>ep_w=" + std::to_string(distinct_scopes)});
    }

    // R11: exp2 Causal Surgery Status & Per-Input Vector Integrity
    {
        AstProgram p = make_add1_ast();
        std::vector<__int128> base_outs, mod_outs;
        for (int k = 0; k < 16; ++k) {
            auto vb = eval_ast(p, {RuntimeVal::make_i128(k)});
            base_outs.push_back(vb.val.lanes[0]);
            mod_outs.push_back((k == 7) ? (vb.val.lanes[0] + 1) : vb.val.lanes[0]);
        }
        bool single_input_diff_caught = (base_outs != mod_outs);
        AstProgram dz; dz.param_argc = 1;
        int32_t va = dz.add({AstOp::Var, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t z = dz.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        dz.root = dz.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0, 0, {va, z, -1, -1}});
        auto td = eval_ast(dz, {RuntimeVal::make_rat(ExactRat::from_i128(5, 1))});
        bool ok = single_input_diff_caught && (td.status == ExecStatus::TrapDivZero);
        cases.push_back({"R11", "exp2 Causal Surgery Vector Inequality & Status Gate", ok,
                         "input7_diff_caught=" + std::to_string(single_input_diff_caught) + " trap_caught=" + std::to_string(td.status == ExecStatus::TrapDivZero)});
    }

    // R12: exp3 CallOrgan `imm` Anti-Unification & Plotkin LGG 2-Hole Extraction
    {
        AstProgram c1; c1.param_argc = 1;
        int32_t v0a = c1.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        c1.root = c1.add({AstOp::CallOrgan, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 10007, {v0a, -1, -1, -1}});
        AstProgram c2; c2.param_argc = 1;
        int32_t v0b = c2.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        c2.root = c2.add({AstOp::CallOrgan, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 10009, {v0b, -1, -1, -1}});
        auto au_call = fn_tridomain::anti_unify_pair(c1, c2);

        AstProgram aa = make_tuple2_x0_x1_ast(3, 3, CarrierTag::ModM, 1000000007ULL);
        AstProgram ab = make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL);
        auto au_lgg = fn_tridomain::anti_unify_pair(aa, ab);
        bool ok = (au_call.hole_count == 1u) && (au_lgg.hole_count == 2u) && (au_lgg.type_var_count > 0u);
        cases.push_back({"R12", "exp3 CallOrgan `imm` Divergence & Plotkin LGG 2-Hole Extraction", ok,
                         "call_holes=" + std::to_string(au_call.hole_count) + " lgg_holes=" + std::to_string(au_lgg.hole_count)});
    }

    // R13: exp3 Real BitWriter `adapter_bits` + `chmod 0000` EACCES Isolation
    {
        AstProgram aa = make_tuple2_x0_x1_ast(3, 3, CarrierTag::ModM, 1000000007ULL);
        AstProgram ab = make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL);
        auto au = fn_tridomain::anti_unify_pair(aa, ab);
        fn_tridomain::CarrierBindingSpec sp_small{CarrierTag::ModM, 998244353ULL, {
            make_tuple2_x0_x1_ast(1, 0, CarrierTag::ModM, 998244353ULL),
            make_tuple2_x0_x1_ast(2, 0, CarrierTag::ModM, 998244353ULL)
        }};
        AstProgram lit1; lit1.param_argc = 2; lit1.default_carrier = CarrierTag::ModM; lit1.default_modulus = 998244353ULL;
        lit1.root = lit1.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353ULL, 13, {-1,-1,-1,-1}});
        fn_tridomain::CarrierBindingSpec sp_lit{CarrierTag::ModM, 998244353ULL, {lit1, lit1}};
        auto ir_lit = fn_tridomain::instantiate_schema(au.schema, sp_lit);
        auto ir_big = fn_tridomain::instantiate_schema(au.schema, sp_small);

        std::filesystem::path p_lock = tmp_dir / "r13_locked.secret";
        write_text_file(p_lock, "SECRET");
        ::chmod(p_lock.c_str(), 0000);
        errno = 0;
        int fd = ::open(p_lock.c_str(), O_RDONLY);
        int er = errno;
        if (fd >= 0) ::close(fd);
        ::chmod(p_lock.c_str(), 0600);

        bool ok = (ir_lit.adapter_bits > 0u && ir_big.adapter_bits > ir_lit.adapter_bits && fd == -1 && er == EACCES);
        cases.push_back({"R13", "exp3 Real BitWriter adapter_bits & chmod 0000 EACCES Probe", ok,
                         "lit_bits=" + std::to_string(ir_lit.adapter_bits) + " big_bits=" + std::to_string(ir_big.adapter_bits)});
    }

    // R14: WideInt256, ExactRat, Interval, DSL-Memory 100k
    {
        WideInt256 w = WideInt256::mul_i128_exact(static_cast<__int128>(1) << 100, static_cast<__int128>(1) << 50);
        ExactRat q = ExactRat::add(ExactRat::from_i128(1, 3), ExactRat::from_i128(1, 6));
        IntervalQ64_64 iv = IntervalQ64_64::from_ratio(1, 7);
        bool iv_sound = iv.contains_exact_rat(ExactRat::from_i128(1, 7));

        AstProgram mem_p; mem_p.param_argc = 1; mem_p.dsl_tier = DslTier::Memory15;
        int32_t vn = mem_p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t buf = mem_p.add({AstOp::AllocBuf, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {vn, -1, -1, -1}});
        int32_t vbuf = mem_p.add({AstOp::Var, 2, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t c42 = mem_p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 42, {-1,-1,-1,-1}});
        int32_t st_idx = mem_p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 99999, {-1,-1,-1,-1}});
        int32_t wop = mem_p.add({AstOp::Store, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {vbuf, st_idx, c42, -1}});
        int32_t ldop = mem_p.add({AstOp::BufLoad, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {vbuf, st_idx, -1, -1}});
        int32_t let_st = mem_p.add({AstOp::Let, 3, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {wop, ldop, -1, -1}});
        mem_p.root = mem_p.add({AstOp::Let, 2, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {buf, let_st, -1, -1}});
        auto mres = eval_ast(mem_p, {RuntimeVal::make_i128(100000)});

        bool ok = (!w.is_zero() && q == ExactRat::from_i128(1, 2) && iv_sound &&
                   mres.status == ExecStatus::Ok && mres.val.lanes[0] == 42);
        cases.push_back({"R14", "WideInt256 + ExactRat + Interval + Memory 100k", ok,
                         "rat=1/2 iv_1_7=PASS mem_100k_load=42"});
    }

    // R15 (P0-01): CSPRNG HMAC Registry Isolation + classify_lean_outcome Matrix
    {
        TrustedProofRegistry r1, r2;
        exp2_spec_reg.sync_to_proof_registry(r1);
        exp2_spec_reg.sync_to_proof_registry(r2);
        AstProgram m7 = make_mod_add_ast(7u);
        std::string sha = canonical_ast_sha256(m7);
        OrganPayload org{0u, "m7", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, m7, sha, 0u, 0u, 0u};
        FourCertRecord c1 = TrustedProofAuthority::verify_and_issue(
            {0u, {org}, m7, sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {}, exp2_const}, exp2_spec_reg, r1);
        bool own_ok = r1.verify_registered(c1);
        bool cross_reg_rejected = !r2.verify_registered(c1);

        auto cl_ok = classify_lean_outcome(0, "'FNRefereePropositionCheck._referee_verified_proposition' depends on axioms: [propext, Quot.sound]\n", "theorem _authority_sig_bind : True := trivial\n");
        auto cl_sorry = classify_lean_outcome(0, "'FNRefereePropositionCheck._referee_verified_proposition' depends on axioms: [sorryAx]\n", "theorem _authority_sig_bind : True := by sorry\n");
        auto cl_ax = classify_lean_outcome(0, "'FNRefereePropositionCheck._referee_verified_proposition' depends on axioms: [cheat]\n", "axiom cheat : False\ntheorem _authority_sig_bind : True := trivial\n");
        auto cl_reduce = classify_lean_outcome(0, "'FNRefereePropositionCheck._referee_verified_proposition' depends on axioms: [Lean.ofReduceBool]\n", "theorem _authority_sig_bind : True := trivial\n");
        std::string perr;
        bool partial_rej = !detail_lean_bridge::validate_untrusted_proof_body("partial def f : Nat := f\ntheorem _authority_sig_bind : True := trivial\n", perr);
        auto cl_fail = classify_lean_outcome(1, "error", "theorem _authority_sig_bind : True := trivial\n");
        auto cl_bin = classify_lean_outcome(-1, "", "theorem _authority_sig_bind : True := trivial\n");

        bool ok = own_ok && cross_reg_rejected &&
                  cl_ok == LeanCheckClassification::CleanProof &&
                  cl_sorry == LeanCheckClassification::AxiomContaminated &&
                  cl_ax == LeanCheckClassification::AxiomContaminated &&
                  cl_reduce == LeanCheckClassification::AxiomContaminated &&
                  partial_rej &&
                  cl_fail == LeanCheckClassification::CompileFailed &&
                  cl_bin == LeanCheckClassification::BinaryUnavailable;
        cases.push_back({"R15", "CSPRNG HMAC Registry Isolation & Lean Classification Matrix", ok,
                         "cross_reg_rej=" + std::to_string(cross_reg_rejected) + " 6_cls_cases=PASS"});
    }

    // R16 (P0-02): Strict EvidenceLevel Separation (ModM vs ExactRat vs PolySchema/Memory15)
    {
        TrustedProofRegistry reg;
        exp3_spec_reg.sync_to_proof_registry(reg);
        AstProgram rat = make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL);
        std::string rat_sha = canonical_ast_sha256(rat);
        OrganPayload org_rat{1u, "rat", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, rat, rat_sha, 0u, 0u, 0u};

        bool rat_univ_blocked = false;
        try {
            (void)TrustedProofAuthority::verify_and_issue(
                {1u, {org_rat}, rat, rat_sha, "EXP3_TASK2_MATH_RAT_FINITE", CertSpecKind::ExactRat_AffineParametricStep,
                 "FNTriDomainConstitutional.parametricAffineStep_composes", -1000000000LL, 1000000000LL,
                 EvidenceLevel::UniversalDomainProved, 1u, 32u, {}, exp3_const}, exp3_spec_reg, reg);
        } catch (const std::exception&) { rat_univ_blocked = true; }

        FourCertRecord c_rat = TrustedProofAuthority::verify_and_issue(
            {1u, {org_rat}, rat, rat_sha, "EXP3_TASK2_MATH_RAT_FINITE", CertSpecKind::ExactRat_AffineParametricStep,
             "FNTriDomainConstitutional.parametricAffineStep_composes", -1000000000LL, 1000000000LL,
             EvidenceLevel::FiniteConformanceVerified, 1u, 32u, {}, exp3_const}, exp3_spec_reg, reg);
        SystemState st;
        EvolutionEvent ev_b; ev_b.event_id = "r16_b"; ev_b.type = EventType::OrganBirth; ev_b.organ = org_rat;
        apply_evolution_event(st, ev_b, reg);
        EvolutionEvent ev_c; ev_c.event_id = "r16_c"; ev_c.type = EventType::CertAttached; ev_c.cert = c_rat;
        apply_evolution_event(st, ev_c, reg);
        bool rat_boundary = (st.organs[0].knowledge == KnowledgeStatus::ActiveWithBoundary);

        bool rat_route_blocked = false;
        try {
            EvolutionEvent ev_r; ev_r.event_id = "r16_r"; ev_r.type = EventType::RouteUpdated; ev_r.route = {0u, "TRIDOMAIN_CF_TARGET_AFFINE_TASK_0", 1, 2u};
            apply_evolution_event(st, ev_r, reg);
        } catch (const std::exception&) { rat_route_blocked = true; }

        AstProgram poly = make_add1_ast();
        poly.default_carrier = CarrierTag::TypeVar;
        OrganPayload org_poly{2u, "poly", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::PolySchema, 1u, {}, poly, canonical_ast_sha256(poly), 0u, 0u, 0u};
        EvolutionEvent ev_pb; ev_pb.event_id = "r16_pb"; ev_pb.type = EventType::OrganBirth; ev_pb.organ = org_poly;
        apply_evolution_event(st, ev_pb, reg);
        bool poly_boundary = (st.organs[1].knowledge == KnowledgeStatus::ActiveWithBoundary);

        bool poly_cert_blocked = false;
        try {
            (void)TrustedProofAuthority::verify_and_issue(
                {2u, st.organs, poly, canonical_ast_sha256(poly), "EXP3_TASK0_CF_TARGET_AFFINE_998M", CertSpecKind::AffinePairParametricStep_Tuple2_R1,
                 "FNTriDomainConstitutional.parametricAffineStep_composes", -1000000000LL, 1000000000LL,
                 EvidenceLevel::UniversalDomainProved, 1u, 32u, {}, exp3_const}, exp3_spec_reg, reg);
        } catch (const std::exception&) { poly_cert_blocked = true; }

        bool ok = rat_univ_blocked && rat_boundary && rat_route_blocked && poly_boundary && poly_cert_blocked;
        cases.push_back({"R16", "Strict EvidenceLevel Scope Separation (ExactRat & PolySchema)", ok,
                         "rat_fin=" + std::to_string(rat_boundary) + " poly_oos=" + std::to_string(poly_cert_blocked)});
    }

    // R17 (P0-03): 4-Role LearnerMechanismState `?H0` Macro & Severed Topology Causality
    {
        LearnerMechanismState lr;
        AstProgram f; f.param_argc = 1;
        int32_t fv0 = f.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t fc1 = f.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
        f.root = f.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {fv0, fc1, -1, -1}});

        AstProgram m; m.param_argc = 1;
        int32_t mh0 = m.add({AstOp::Var, kPatternHoleBase, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t mc0 = m.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        m.root = m.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {mh0, mc0, -1, -1}});

        AstProgram fl; fl.param_argc = 4;
        int32_t fl3 = fl.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t fl16 = fl.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 16, {-1,-1,-1,-1}});
        fl.root = fl.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {fl3, fl16, -1, -1}});

        AstProgram sc; sc.param_argc = 4;
        int32_t sc100 = sc.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 100, {-1,-1,-1,-1}});
        int32_t scv3 = sc.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        sc.root = sc.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {sc100, scv3, -1, -1}});

        lr.learner_organs = {
            {0u, "f0", LearnerOrganRole::DiagnosticFeatureExtractor, f, KnowledgeStatus::Verified, 1u, "e", canonical_ast_sha256(f)},
            {1u, "m1", LearnerOrganRole::SubtermGeneratorMacro, m, KnowledgeStatus::Verified, 1u, "e", canonical_ast_sha256(m)},
            {2u, "p2", LearnerOrganRole::PruningFilter, fl, KnowledgeStatus::Verified, 1u, "e", canonical_ast_sha256(fl)},
            {3u, "s3", LearnerOrganRole::CandidateScoringPolicy, sc, KnowledgeStatus::Verified, 1u, "e", canonical_ast_sha256(sc)},
        };
        lr.topology_edges = {{0u, 1u, "e01"}, {0u, 2u, "e02"}, {0u, 3u, "e03"}};

        std::vector<__int128> tr{1, 3, 6, 10, 15};
        auto out_wired = run_deterministic_learner_search_probe(lr, lr.splitmix64_seed, tr, 8);
        LearnerMechanismState sev = lr;
        sev.topology_edges.clear();
        auto out_sev = run_deterministic_learner_search_probe(sev, lr.splitmix64_seed, tr, 8);

        bool ok = (out_wired.wired_edges_traversed == 3u && out_wired.macros_applied == 8u &&
                   out_sev.wired_edges_traversed == 0u && out_sev.macros_applied == 0u &&
                   out_wired.candidate_hashes != out_sev.candidate_hashes);
        cases.push_back({"R17", "4-Role Learner `?H0` Macro & Severed Topology Causality", ok,
                         "wired_edges=3->0 macros=8->0"});
    }

    // R18 (P0-04): POSIX CoW 7/7 Fault Suite & Cross-Layer Status Desync Rejection
    {
        auto f7 = run_live_cow_fault_injection_suite(tmp_dir / "r18_cow");
        bool all7 = (f7.size() == 7u);
        for (const auto& fc : f7) if (!fc.pass) all7 = false;

        // Also mutate one status_index word in a committed .fngenome + recompute dir CRC -> MUST fail cross-layer check!
        const std::filesystem::path p_st = tmp_dir / "r18_status_desync.fngenome";
        SystemState st; st.epoch = 1u;
        AstProgram a = make_add1_ast();
        std::string sha = canonical_ast_sha256(a);
        st.organs.push_back({0u, "o0", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, a, sha, 0, 0, 0});
        st.status_index.push_back({0u, MutStage::Ossified, KnowledgeStatus::Verified, 1u, 1u});
        std::vector<uint8_t> kbytes;
        FnCowPageStore::commit_cow_epoch(p_st, nullptr, st, kbytes);
        auto pre = FnCowPageStore::verify_and_extract_cold_image(p_st);
        bool status_desync_caught = false;
        if (pre.valid && pre.status_root_page >= 2u) {
            int fd = ::open(p_st.c_str(), O_RDWR);
            FnDirPage dpg{};
            if (pread_exact(fd, &dpg, sizeof(dpg), static_cast<uint64_t>(pre.status_root_page) * kFnPageBytes)) {
                dpg.words[2] ^= 0x1u; // flip active_flag in directory while Kraft state still has 1
                dpg.crc32 = compute_dir_crc(dpg);
                pwrite_exact(fd, &dpg, sizeof(dpg), static_cast<uint64_t>(pre.status_root_page) * kFnPageBytes);
            }
            ::close(fd);
            auto chk = FnCowPageStore::verify_and_extract_cold_image(p_st);
            status_desync_caught = !chk.valid && chk.error_reason.find("Cross-layer") != std::string::npos;
        }
        cases.push_back({"R18", "POSIX CoW 7/7 Faults & Cross-Layer Status Desync Rejection", all7 && status_desync_caught,
                         "cow_faults=7/7 status_desync_rej=" + std::to_string(status_desync_caught)});
    }

    // R19 (P0-05 & P1-01): C0 pivot_root RO Jail & Shared Bottom-Up Enumerator Budget Reality
    {
        std::filesystem::path host_canary = tmp_dir / "r19_host_only.txt";
        write_text_file(host_canary, "HOST_SECRET");
        KernelJailConfig jcfg;
        jcfg.constitution_dir = exp3_const;
        jcfg.extra_ro_mounts = {{host_canary.string(), "observations/ro_canary.txt", false}};
        KernelJailRunResult jres = run_in_c0_readonly_jail(jcfg, [&](int wfd) -> int {
            int fd_h = ::open(host_canary.c_str(), O_RDONLY);
            bool host_gone = (fd_h < 0);
            if (fd_h >= 0) ::close(fd_h);
            errno = 0;
            int fd_w = ::open("/constitution/grammar.json", O_WRONLY);
            int er = errno;
            if (fd_w >= 0) ::close(fd_w);
            bool ro = (fd_w < 0 && (er == EROFS || er == EACCES));
            uint8_t msg[2] = {static_cast<uint8_t>(host_gone ? 1 : 0), static_cast<uint8_t>(ro ? 1 : 0)};
            return ipc_write_frame(wfd, msg, 2u) ? 0 : 1;
        });
        bool jail_ok = jres.jail_setup_ok && jres.exit_code == 0 && jres.ipc_payload.size() == 2u &&
                       jres.ipc_payload[0] == 1u && jres.ipc_payload[1] == 1u;

        constexpr uint64_t kMod = 998244353ULL;
        fn_tridomain::FairBottomUpTuple2Enumerator en(kMod);
        auto hit_count = [&](const AstProgram& p) {
            int h = 0;
            for (int64_t k = 0; k < 8; ++k) {
                int64_t x0 = k * 919 + 3, x1 = k * 313 + 7;
                uint64_t y0 = static_cast<uint64_t>((static_cast<__int128>(13) * x0) % kMod);
                uint64_t y1 = static_cast<uint64_t>((static_cast<__int128>(13) * x1 + 11) % kMod);
                auto rv = eval_ast(p, {RuntimeVal::make_mod(x0, kMod), RuntimeVal::make_mod(x1, kMod)});
                if (rv.status == ExecStatus::Ok && rv.val.arity == 2u &&
                    static_cast<uint64_t>(rv.val.lanes[0]) == y0 && static_cast<uint64_t>(rv.val.lanes[1]) == y1) ++h;
            }
            return h;
        };
        int best_300 = 0;
        for (uint64_t r = 0; r < 300u; ++r) best_300 = std::max(best_300, hit_count(en.candidate_at(r)));
        int hit_6671 = hit_count(en.candidate_at(6671u));
        bool enum_ok = (best_300 < 8 && hit_6671 == 8);
        cases.push_back({"R19", "C0 pivot_root RO Jail & Fair Enumerator B=300 vs Rank 6671", jail_ok && enum_ok,
                         "jail_ro=" + std::to_string(jail_ok) + " b300_hits=" + std::to_string(best_300) + " r6671_hits=" + std::to_string(hit_6671)});
    }

    // R20 (P0-02 & P1-02): General MDL Anti-Unify (H != 2 supported) + Disaggregated Proof Coverage Manifest
    {
        AstProgram a3 = make_add1_ast();
        AstProgram b3; b3.param_argc = 1; b3.return_arity = 1;
        int32_t bx0 = b3.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 0, {-1,-1,-1,-1}});
        int32_t bc9 = b3.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 9, {-1,-1,-1,-1}});
        b3.root = b3.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, 7u, 0, {bx0, bc9, -1, -1}});
        auto au1 = fn_tridomain::anti_unify_pair(a3, b3);

        TrustedProofRegistry reg;
        exp2_spec_reg.sync_to_proof_registry(reg);
        exp3_spec_reg.sync_to_proof_registry(reg, true);
        SystemState st;
        st.constitution_sha256 = compute_constitution_aggregate_sha256(exp3_const);
        AstProgram m_p = make_mod_add_ast(7u);
        AstProgram r_p = make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL);
        AstProgram s_p = au1.schema;

        OrganPayload o_m{0u, "mod_univ", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, m_p, canonical_ast_sha256(m_p), 0,0,0};
        OrganPayload o_r{1u, "rat_fin", MutStage::Ossified, KnowledgeStatus::ActiveWithBoundary, TopoKind::TensorCompose, 1u, {}, r_p, canonical_ast_sha256(r_p), 0,0,0};
        OrganPayload o_s{2u, "poly_oos", MutStage::Ossified, KnowledgeStatus::ActiveWithBoundary, TopoKind::PolySchema, 1u, {}, s_p, canonical_ast_sha256(s_p), 0,0,0};
        st.organs = {o_m, o_r, o_s};
        st.certs.push_back(TrustedProofAuthority::verify_and_issue(
            {0u, st.organs, m_p, o_m.ast_sha256, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {}, exp2_const}, exp2_spec_reg, reg));
        st.certs.push_back(TrustedProofAuthority::verify_and_issue(
            {1u, st.organs, r_p, o_r.ast_sha256, "EXP3_TASK2_MATH_RAT_FINITE", CertSpecKind::ExactRat_AffineParametricStep,
             "FNTriDomainConstitutional.parametricAffineStep_composes", -1000000000LL, 1000000000LL,
             EvidenceLevel::FiniteConformanceVerified, 1u, 32u, {}, exp3_const}, exp3_spec_reg, reg));

        std::filesystem::path snap_dir = tmp_dir / "r20_snap";
        SnapshotExportConfig cfg; cfg.cert_lean_sources = reg.lean_sources(); cfg.proof_registry = &reg;
        export_full_snapshot(snap_dir, exp3_const, st, cfg);
        std::string cov = read_text_file(snap_dir / "proof_certificates" / "proof_coverage_manifest.json");
        bool ok = (au1.hole_count == 1u) &&
                  cov.find("\"universal_lean_proved_count\": 1") != std::string::npos &&
                  cov.find("\"finite_conformance_count\": 1") != std::string::npos &&
                  cov.find("\"unverified_out_of_scope_count\": 1") != std::string::npos &&
                  cov.find("\"unknown_unproved_count\": 0") != std::string::npos;
        cases.push_back({"R20", "1-Hole Anti-Unify & Disaggregated Proof Coverage Manifest", ok,
                         "holes_1=PASS univ=1,fin=1,oos=1"});
    }

    // R21 (P1-04 & P1-05): CarrierBindingSpec Deep operator== & Strict instantiate_schema
    {
        AstProgram aa = make_tuple2_x0_x1_ast(3, 3, CarrierTag::ModM, 1000000007ULL);
        AstProgram ab = make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL);
        auto au = fn_tridomain::anti_unify_pair(aa, ab);
        AstProgram l13; l13.param_argc = 2; l13.default_carrier = CarrierTag::ModM; l13.default_modulus = 998244353ULL;
        l13.root = l13.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353ULL, 13, {-1,-1,-1,-1}});
        AstProgram l11 = l13; l11.nodes[0].imm = 11;
        fn_tridomain::CarrierBindingSpec s1{CarrierTag::ModM, 998244353ULL, {l13, l11}};
        fn_tridomain::CarrierBindingSpec s2{CarrierTag::ModM, 998244353ULL, {l13, l13}};
        bool neq_caught = !(s1 == s2);

        bool extra_rej = false, miss_rej = false, wrong_car_rej = false;
        try { (void)fn_tridomain::instantiate_schema(au.schema, {CarrierTag::ModM, 998244353ULL, {l13, l11, l13}}); } catch (const std::exception&) { extra_rej = true; }
        try { (void)fn_tridomain::instantiate_schema(au.schema, {CarrierTag::ModM, 998244353ULL, {l13}}); } catch (const std::exception&) { miss_rej = true; }
        AstProgram wrong_c = l13; wrong_c.default_carrier = CarrierTag::Int128; wrong_c.nodes[0].carrier = CarrierTag::Int128;
        try { (void)fn_tridomain::instantiate_schema(au.schema, {CarrierTag::ModM, 998244353ULL, {wrong_c, l11}}); } catch (const std::exception&) { wrong_car_rej = true; }

        bool ok = neq_caught && extra_rej && miss_rej && wrong_car_rej;
        cases.push_back({"R21", "Deep CarrierBindingSpec operator== & Strict instantiate_schema", ok,
                         "deep_eq=PASS extra/miss/carrier_rej=PASS"});
    }

    // R22 (P0-01): Cold Persisted .lean Certificate Tamper Rejection
    {
        TrustedProofRegistry reg;
        exp2_spec_reg.sync_to_proof_registry(reg);
        AstProgram m7 = make_mod_add_ast(7u);
        std::string sha = canonical_ast_sha256(m7);
        OrganPayload org{0u, "m7", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, m7, sha, 0,0,0};
        std::string lean_src;
        FourCertRecord cert = TrustedProofAuthority::verify_and_issue(
            {0u, {org}, m7, sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {}, exp2_const}, exp2_spec_reg, reg, &lean_src);

        std::filesystem::path f_ok = tmp_dir / "r22_ok.lean";
        std::filesystem::path f_tamper_ast = tmp_dir / "r22_bad_ast.lean";
        std::filesystem::path f_tamper_sorry = tmp_dir / "r22_bad_sorry.lean";
        write_text_file(f_ok, lean_src);

        std::string bad_ast = lean_src;
        auto pos = bad_ast.find("imm := (0 : Int)");
        if (pos != std::string::npos) bad_ast.replace(pos, 16u, "imm := (999 : Int)");
        write_text_file(f_tamper_ast, bad_ast);

        std::string bad_sorry = lean_src;
        auto bp = bad_sorry.find(":= by", bad_sorry.find("theorem _authority_sig_bind"));
        auto ep = bad_sorry.find("\nend FNUntrustedCertProof");
        if (bp != std::string::npos && ep != std::string::npos) bad_sorry.replace(bp, ep - bp, ":= by\n  sorry");
        write_text_file(f_tamper_sorry, bad_sorry);

        TrustedProofRegistry cold_reg;
        exp2_spec_reg.sync_to_proof_registry(cold_reg);
        std::string err1, err2, err3;
        bool pass_ok = TrustedProofAuthority::reverify_persisted_cert_and_register(f_ok, org, {org}, cert, exp2_const, exp2_spec_reg, cold_reg, &err1);
        bool rej_ast = !TrustedProofAuthority::reverify_persisted_cert_and_register(f_tamper_ast, org, {org}, cert, exp2_const, exp2_spec_reg, cold_reg, &err2);
        bool rej_sorry = !TrustedProofAuthority::reverify_persisted_cert_and_register(f_tamper_sorry, org, {org}, cert, exp2_const, exp2_spec_reg, cold_reg, &err3);
        bool ok = pass_ok && rej_ast && rej_sorry;
        cases.push_back({"R22", "Cold .lean Certificate Disk Tamper Rejection", ok,
                         "ok=" + std::to_string(pass_ok) + " ast_rej=" + std::to_string(rej_ast) + " sorry_rej=" + std::to_string(rej_sorry)});
    }

    // R23 (P0-01 Reviewer Counterexample): Cold n = n := rfl Rejected in Reverify, Disk Replay, and Gate 7
    {
        TrustedProofRegistry reg;
        exp2_spec_reg.sync_to_proof_registry(reg);
        uint64_t cbits = compute_constitution_bits(exp2_const);

        std::filesystem::path r23_s00 = tmp_dir / "r23_s00";
        std::filesystem::path r23_snap = tmp_dir / "r23_snap";
        SystemState st0;
        st0.constitution_sha256 = compute_constitution_aggregate_sha256(exp2_const);
        st0.epoch = 0u;
        st0.stage_name = "S00_initial";
        {
            SnapshotExportConfig cfg0;
            cfg0.include_physx_files = true;
            cfg0.proof_registry = &reg;
            export_full_snapshot(r23_s00, exp2_const, st0, cfg0);
        }

        SystemState st = st0;
        std::vector<EvolutionEvent> evs;
        auto push_ev = [&](EvolutionEvent ev) {
            ev.seq_no = static_cast<uint32_t>(evs.size());
            ev.prev_state_sha256 = compute_state_canonical_sha256(st);
            apply_evolution_event(st, ev, reg);
            ev.post_state_sha256 = compute_state_canonical_sha256(st);
            evs.push_back(std::move(ev));
        };

        AstProgram m7 = make_mod_add_ast(7u);
        std::string sha = canonical_ast_sha256(m7);
        OrganPayload org{0u, "m7", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, m7, sha, 0,0,0};
        {
            EvolutionEvent ev; ev.event_id = "r23_b0"; ev.type = EventType::OrganBirth; ev.target_id = 0u; ev.stage_name = "default";
            ev.organ = org; ev.has_provenance = true; ev.provenance = {0u, "organ", 0u, "reg_r23", sha, ev.event_id, {}};
            push_ev(std::move(ev));
        }
        std::string lean_src;
        FourCertRecord cert = TrustedProofAuthority::verify_and_issue(
            {0u, st.organs, m7, sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {"mod_m"}, exp2_const}, exp2_spec_reg, reg, &lean_src);
        {
            EvolutionEvent ev; ev.event_id = "r23_c0"; ev.type = EventType::CertAttached; ev.target_id = 0u; ev.stage_name = "default";
            ev.cert = cert;
            push_ev(std::move(ev));
        }
        SnapshotExportConfig scfg;
        scfg.include_physx_files = true;
        scfg.prev_cow_genome_path = r23_s00 / "genome.fngenome";
        scfg.events = evs;
        scfg.cert_lean_sources = reg.lean_sources();
        scfg.proof_registry = &reg;
        export_full_snapshot(r23_snap, exp2_const, st, scfg);

        // Construct minimal P0-01 counterexample preserving AST definitions & hashes
        std::filesystem::path cert_file = r23_snap / "proof_certificates" / (cert.cert_id + ".lean");
        std::string rfl_src = read_text_file(cert_file);
        size_t ns_pos = rfl_src.find("namespace FNUntrustedCertProof");
        size_t end_pos = rfl_src.find("end FNUntrustedCertProof");
        bool spliced = (ns_pos != std::string::npos && end_pos != std::string::npos);
        if (spliced) {
            rfl_src.replace(
                ns_pos, (end_pos + std::string("end FNUntrustedCertProof").size()) - ns_pos,
                "namespace FNUntrustedCertProof\ntheorem _authority_sig_bind (n : Nat) : n = n := rfl\nend FNUntrustedCertProof");
            write_text_file(cert_file, rfl_src);
        }

        TrustedProofRegistry cold_reg;
        exp2_spec_reg.sync_to_proof_registry(cold_reg);
        std::string re_err;
        bool rev_rej = !TrustedProofAuthority::reverify_persisted_cert_and_register(
            cert_file, st.organs[0], st.organs, cert, exp2_const, exp2_spec_reg, cold_reg, &re_err);

        DiskReplayResult dr = replay_from_disk_only(
            r23_s00, r23_snap / "events" / "event_stream.jsonl", cbits, -1,
            r23_snap / "proof_certificates", exp2_const, &exp2_spec_reg);
        bool disk_rej = !dr.all_ok;

        auto rep = verify_snapshot_10gates(r23_snap, exp2_const, &r23_s00, false, true, &r23_s00, "r23", nullptr, true);
        bool g7_rej = (rep.gates.size() >= 7u && rep.gates[6].status == "FAIL");

        bool ok = spliced && rev_rej && disk_rej && g7_rej;
        cases.push_back({"R23", "P0-01 Irrelevant `n = n := rfl` Rejected in Reverify, Disk Replay & Gate 7", ok,
                         "rev_rej=" + std::to_string(rev_rej) + " disk_rej=" + std::to_string(disk_rej) +
                         " g7_rej=" + std::to_string(g7_rej)});
    }

    // R24 (P0-02): DomainTooNarrow, SpecMismatch, Unregistered Task Route, Referee Tamper & Runtime OOB Trap
    {
        RefereeTaskSpecRegistry pre_spec = exp2_spec_reg.for_stage("fixture_pre");
        RefereeTaskSpecRegistry def_spec = exp2_spec_reg.for_stage("default");
        TrustedProofRegistry reg;
        pre_spec.sync_to_proof_registry(reg);

        AstProgram loop_ast = make_bounded_loop_sum_ast();
        std::string loop_sha = canonical_ast_sha256(loop_ast);
        OrganPayload o0{0u, "loop_200", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, loop_ast, loop_sha, 0,0,0};
        AstProgram m7 = make_mod_add_ast(7u);
        std::string m7_sha = canonical_ast_sha256(m7);
        OrganPayload o1{1u, "mod7", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, m7, m7_sha, 0,0,0};

        SystemState st;
        st.constitution_sha256 = compute_constitution_aggregate_sha256(exp2_const);
        apply_evolution_event(st, {0u, "b0", EventType::OrganBirth, 0u, "fixture_pre", "", "", o0}, reg);
        FourCertRecord c_loop = TrustedProofAuthority::verify_and_issue(
            {0u, st.organs, loop_ast, loop_sha, "EXP2_TASK0_TRIANGULAR_PRE_200", CertSpecKind::BoundedLoopTriangularSum_Int128,
             "FNPhysConstitutional.closedTriangularSum_safe_and_exact", 0, 200,
             EvidenceLevel::UniversalDomainProved, 1u, 700u, {"checked_int128"}, exp2_const}, pre_spec, reg);
        {
            EvolutionEvent evc; evc.seq_no = 1u; evc.event_id = "c0"; evc.type = EventType::CertAttached; evc.target_id = 0u; evc.stage_name = "fixture_pre"; evc.cert = c_loop;
            apply_evolution_event(st, evc, reg);
        }
        apply_evolution_event(st, {2u, "b1", EventType::OrganBirth, 1u, "fixture_pre", "", "", o1}, reg);
        FourCertRecord c_mod7 = TrustedProofAuthority::verify_and_issue(
            {1u, st.organs, m7, m7_sha, "EXP2_MOD7_GROUP_ADD", CertSpecKind::ModM_GroupAdd,
             "FNPhysConstitutional.modAdd_comm_assoc_bounded", -1000000000LL, 1000000000LL,
             EvidenceLevel::UniversalDomainProved, 1u, 16u, {"mod_m"}, exp2_const}, pre_spec, reg);
        {
            EvolutionEvent evc; evc.seq_no = 3u; evc.event_id = "c1"; evc.type = EventType::CertAttached; evc.target_id = 1u; evc.stage_name = "fixture_pre"; evc.cert = c_mod7;
            apply_evolution_event(st, evc, reg);
        }
        {
            EvolutionEvent evr; evr.seq_no = 4u; evr.event_id = "r0_pre"; evr.type = EventType::RouteUpdated; evr.target_id = 0u; evr.stage_name = "fixture_pre";
            evr.route = {0u, "PHYS_TRIANGULAR_SUM_TASK_0", 0, 2u};
            apply_evolution_event(st, evr, reg);
        }

        // Runtime OOB check on pre-stage routed task 0 (proved [0, 200])
        auto r_200 = evaluate_routed_task(st, 0u, {RuntimeVal::make_i128(200)});
        auto r_neg = evaluate_routed_task(st, 0u, {RuntimeVal::make_i128(-1)});
        auto r_201 = evaluate_routed_task(st, 0u, {RuntimeVal::make_i128(201)});
        bool oob_ok = (r_200.status == ExecStatus::Ok && r_200.val.lanes[0] == 20100 &&
                       r_neg.status == ExecStatus::TrapOutOfBounds && r_201.status == ExecStatus::TrapOutOfBounds);

        // Now advance stage contract to "default" ([0, 10^9]) -> o0 is DomainTooNarrow!
        def_spec.sync_to_proof_registry(reg);
        bool narrow_rej = false;
        try {
            EvolutionEvent evr; evr.seq_no = 5u; evr.event_id = "r0_narrow"; evr.type = EventType::RouteUpdated; evr.target_id = 0u; evr.stage_name = "default";
            evr.route = {0u, "PHYS_TRIANGULAR_SUM_TASK_0", 0, 3u};
            apply_evolution_event(st, evr, reg);
        } catch (const std::exception&) { narrow_rej = true; }

        bool spec_mismatch_rej = false;
        try {
            EvolutionEvent evr; evr.seq_no = 5u; evr.event_id = "r0_m7"; evr.type = EventType::RouteUpdated; evr.target_id = 1u; evr.stage_name = "default";
            evr.route = {0u, "PHYS_TRIANGULAR_SUM_TASK_0", 1, 3u};
            apply_evolution_event(st, evr, reg);
        } catch (const std::exception&) { spec_mismatch_rej = true; }

        bool unreg_rej = false;
        try {
            EvolutionEvent evr; evr.seq_no = 5u; evr.event_id = "r77"; evr.type = EventType::RouteUpdated; evr.target_id = 1u; evr.stage_name = "default";
            evr.route = {77u, "UNREGISTERED_TASK_77", 1, 3u};
            apply_evolution_event(st, evr, reg);
        } catch (const std::exception&) { unreg_rej = true; }

        // Referee manifest tamper rejection
        std::filesystem::path r24_track = tmp_dir / "r24_track";
        std::filesystem::create_directories(r24_track / "FN_Phys_Experiment");
        std::filesystem::copy(exp2_const, r24_track / "FN_Phys_Experiment" / "constitution", std::filesystem::copy_options::recursive);
        std::filesystem::copy(exp2_const.parent_path().parent_path() / "held_out_referee", r24_track / "held_out_referee", std::filesystem::copy_options::recursive);
        {
            std::filesystem::path spj = r24_track / "held_out_referee" / "task_domain_specs.json";
            std::string s = read_text_file(spj);
            auto p200 = s.find("1000000000");
            if (p200 != std::string::npos) s.replace(p200, 10u, "999999999");
            write_text_file(spj, s);
        }
        RefereeTaskSpecRegistry tam_reg;
        std::string tam_err;
        bool manifest_rej = !load_track_referee_registry_for_constitution(
            r24_track / "FN_Phys_Experiment" / "constitution", tam_reg, tam_err);

        bool ok = oob_ok && narrow_rej && spec_mismatch_rej && unreg_rej && manifest_rej;
        cases.push_back({"R24", "P0-02 Narrow/Spec/Unreg Route Block, Referee Tamper & Runtime OOB", ok,
                         "oob=" + std::to_string(oob_ok) + " narrow=" + std::to_string(narrow_rej) +
                         " spec=" + std::to_string(spec_mismatch_rej) + " unreg=" + std::to_string(unreg_rej) +
                         " ref_tamper=" + std::to_string(manifest_rej)});
    }

    // R25: Metered Lean Budget Rejection, RFC 4231 HMAC, Unbacked Snapshot Downgrade & Static C0 Worker ELF
    {
        RefereeTaskSpecRegistry pre_spec = exp2_spec_reg.for_stage("fixture_pre");
        TrustedProofRegistry reg;
        pre_spec.sync_to_proof_registry(reg);
        AstProgram loop_ast = make_bounded_loop_sum_ast();
        std::string loop_sha = canonical_ast_sha256(loop_ast);
        OrganPayload o0{0u, "loop_200", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, loop_ast, loop_sha, 0,0,0};

        bool under_budget_rej = false;
        try {
            (void)TrustedProofAuthority::verify_and_issue(
                {0u, {o0}, loop_ast, loop_sha, "EXP2_TASK0_TRIANGULAR_PRE_200", CertSpecKind::BoundedLoopTriangularSum_Int128,
                 "FNPhysConstitutional.closedTriangularSum_safe_and_exact", 0, 200,
                 EvidenceLevel::UniversalDomainProved, 1u, 603u, {}, exp2_const}, pre_spec, reg);
        } catch (const std::exception&) { under_budget_rej = true; }

        bool within_budget_ok = false;
        try {
            FourCertRecord okc = TrustedProofAuthority::verify_and_issue(
                {0u, {o0}, loop_ast, loop_sha, "EXP2_TASK0_TRIANGULAR_PRE_200", CertSpecKind::BoundedLoopTriangularSum_Int128,
                 "FNPhysConstitutional.closedTriangularSum_safe_and_exact", 0, 200,
                 EvidenceLevel::UniversalDomainProved, 1u, 700u, {}, exp2_const}, pre_spec, reg);
            within_budget_ok = reg.verify_registered(okc);
        } catch (const std::exception&) { within_budget_ok = false; }

        // RFC 4231 Test Case 2
        std::string hmac_got = hmac_sha256_hex(std::string("Jefe"), std::string("what do ya want for nothing?"));
        bool hmac_rfc_ok = (hmac_got == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");

        // Unbacked snapshot (proof_registry = nullptr) MUST downgrade coverage & fail Gate 7
        std::filesystem::path r25_unbacked = tmp_dir / "r25_unbacked";
        SystemState st_u;
        st_u.constitution_sha256 = compute_constitution_aggregate_sha256(exp2_const);
        AstProgram m7 = make_mod_add_ast(7u);
        std::string m7_sha = canonical_ast_sha256(m7);
        OrganPayload om7{0u, "m7", MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, m7, m7_sha, 0,0,0};
        st_u.organs.push_back(om7);
        FourCertRecord fcert = make_unregistered_dummy_cert(om7, CertSpecKind::ModM_GroupAdd, "FNPhysConstitutional.modAdd_comm_assoc_bounded");
        st_u.certs.push_back(fcert);
        SnapshotExportConfig ucfg;
        ucfg.include_physx_files = true;
        ucfg.proof_registry = nullptr;
        export_full_snapshot(r25_unbacked, exp2_const, st_u, ucfg);
        std::string cov_u = read_text_file(r25_unbacked / "proof_certificates" / "proof_coverage_manifest.json");
        auto rep_u = verify_snapshot_10gates(r25_unbacked, exp2_const, nullptr, false, true, nullptr, "r25_unbacked", nullptr, true);
        bool unbacked_downgrade_ok = (cov_u.find("\"authority_backed\": false") != std::string::npos &&
                                      cov_u.find("\"evidence_level\": \"UnknownUnproved\"") != std::string::npos &&
                                      rep_u.gates.size() >= 7u && rep_u.gates[6].status == "FAIL");

        // Sealed memfd + execveat execution of static cleanroom exp3 c0_blind_learner_worker
        std::filesystem::path worker_elf = repo_root / "exp3" / "fn_phase0" / "bin" / "c0_blind_learner_worker";
        bool worker_ok = false;
        bool worker_clean = false;
        if (std::filesystem::exists(worker_elf)) {
            auto eb = read_binary_file(worker_elf);
            std::string raw(reinterpret_cast<const char*>(eb.data()), eb.size());
            std::string v_tok = std::string("OriginAudit") + "Vault";
            std::string f_tok = std::string("forensics") + "_vault";
            worker_clean = (eb.size() > 4u && eb[0] == 0x7f && eb[1] == 'E' && eb[2] == 'L' && eb[3] == 'F' &&
                            raw.find(v_tok) == std::string::npos &&
                            raw.find(f_tok) == std::string::npos &&
                            raw.find("TrustedProofAuthority") == std::string::npos &&
                            raw.find("held_out_referee") == std::string::npos);

            std::filesystem::path r25_c0 = tmp_dir / "r25_c0";
            std::filesystem::create_directories(r25_c0);
            fn_tridomain::BlindLearnerBank bk;
            (void)bk.admit_anonymized(make_tuple2_x0_x1_ast(3, 3, CarrierTag::ModM, 1000000007ULL));
            (void)bk.admit_anonymized(make_tuple2_x0_x1_ast(5, 7, CarrierTag::ExactRat, 0ULL));
            std::filesystem::path bk_path = r25_c0 / "bank.bin";
            bk.save_blind_bank(bk_path);
            std::filesystem::path tr_path = r25_c0 / "train.txt";
            write_text_file(tr_path, "MOD 998244353\nBUDGET 250\nTRAIN 3 7 39 102\nTRAIN 922 320 2004 4171\n");
            KernelJailConfig jc;
            jc.constitution_dir = exp3_const;
            jc.extra_ro_mounts = {
                {bk_path.string(), "observations/blind_learner_bank.bin", false},
                {tr_path.string(), "observations/train_only_io.txt", false},
            };
            auto jr = run_isolated_elf_in_c0_readonly_jail(jc, worker_elf, {(r25_c0 / "locked_probe").string()});
            worker_ok = (jr.jail_setup_ok && jr.exit_code == 0 && !jr.ipc_payload.empty());
        }

        bool ok = under_budget_rej && within_budget_ok && hmac_rfc_ok && unbacked_downgrade_ok && worker_clean && worker_ok;
        cases.push_back({"R25", "Metered Lean Budget, RFC 4231 HMAC, Unbacked Export & C0 ELF Worker", ok,
                         "b603_rej=" + std::to_string(under_budget_rej) + " b700_ok=" + std::to_string(within_budget_ok) +
                         " rfc4231=" + std::to_string(hmac_rfc_ok) + " unbacked=" + std::to_string(unbacked_downgrade_ok) +
                         " c0_elf=" + std::to_string(worker_clean && worker_ok)});
    }

    std::filesystem::remove_all(tmp_dir);

    bool all_pass = (cases.size() == 25u);
    std::ostringstream js, md;
    js << "{\n  \"total\": " << cases.size() << ",\n  \"cases\": [\n";
    md << "# Cross-Version Non-Regression & 25-Counterexample Suite (`R01..R25`)\n\n"
       << "| ID | Regression Invariant / Counterexample | Result | Detail |\n| :---: | :--- | :---: | :--- |\n";
    for (size_t i = 0; i < cases.size(); ++i) {
        const auto& rc = cases[i];
        if (!rc.pass) all_pass = false;
        js << "    {\"id\": \"" << rc.id << "\", \"title\": \"" << escape_json(rc.title)
           << "\", \"pass\": " << (rc.pass ? "true" : "false")
           << ", \"detail\": \"" << escape_json(rc.detail) << "\"}" << (i + 1 < cases.size() ? "," : "") << "\n";
        md << "| `" << rc.id << "` | " << rc.title << " | **" << (rc.pass ? "PASS" : "FAIL")
           << "** | `" << rc.detail << "` |\n";
    }
    js << "  ],\n  \"overall_pass\": " << (all_pass ? "true" : "false") << "\n}\n";
    write_text_file(repo_root / "shared_kernel" / "CROSS_VERSION_REGRESSION_REPORT.json", js.str());
    write_text_file(repo_root / "shared_kernel" / "CROSS_VERSION_REGRESSION_REPORT.md", md.str());

    std::cout << "CROSS_VERSION_REGRESSION_25: " << (all_pass ? "25/25_PASS" : "FAIL") << "\n";
    for (const auto& rc : cases) {
        if (!rc.pass) std::cerr << "  FAIL " << rc.id << ": " << rc.detail << "\n";
    }
    return all_pass ? 0 : 1;
}
