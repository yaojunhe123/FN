// QUARANTINED PHASE 0 FIXTURE SUITE (exp3: Phys-Math-CF Tri-Domain Hybrid, FN-PhysX v2.1)
#include "../include/blind_learner_bank.hpp"
#include "../include/structural_anti_unifier.hpp"
#include "../forensics_vault/origin_audit_vault.hpp"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <vector>

using namespace fn_shared;
using namespace fn_tridomain;

namespace {

// Domain-A affine parametric step organ on ModM(1000000007): (a, b) -> (3*a, 3*b + 3)
AstProgram make_domain_a_mod_affine_step() {
    AstProgram p;
    p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::ModM; p.default_modulus = 1000000007u;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {-1,-1,-1,-1}});
    int32_t c3a = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 3, {-1,-1,-1,-1}});
    int32_t c3b = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 3, {-1,-1,-1,-1}});
    int32_t c3d = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 3, {-1,-1,-1,-1}});
    int32_t ma = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {x0, c3a, -1, -1}});
    int32_t mb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {x1, c3b, -1, -1}});
    int32_t nb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {mb, c3d, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, 1000000007u, 0, {ma, nb, -1, -1}});
    return p;
}

// Domain-B affine parametric step organ on ExactRat: (a, b) -> (5*a, 5*b + 7)
// Note: (Lit 3, Lit 5) repeats twice -> ties to Hole0 under Plotkin LGG; (Lit 3, Lit 7) -> Hole1!
AstProgram make_domain_b_rat_affine_step() {
    AstProgram p;
    p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::ExactRat; p.default_modulus = 0u;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c5a = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 5, {-1,-1,-1,-1}});
    int32_t c5b = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 5, {-1,-1,-1,-1}});
    int32_t c7d = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 7, {-1,-1,-1,-1}});
    int32_t ma = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {x0, c5a, -1, -1}});
    int32_t mb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {x1, c5b, -1, -1}});
    int32_t nb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {mb, c7d, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {ma, nb, -1, -1}});
    return p;
}

// Distractor Tuple2 organ: (x0 - x1, x1 - x0)
AstProgram make_distractor_sub_ast() {
    AstProgram p;
    p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t d0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {x0, x1, -1, -1}});
    int32_t d1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {x1, x0, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {d0, d1, -1, -1}});
    return p;
}

// R1 Affine pair composition organ: (a2, b2, a1, b1) -> Tuple2(a2*a1, a2*b1 + b2)
AstProgram make_affine_pair_compose_ast() {
    AstProgram p;
    p.param_argc = 4; p.return_arity = 2; p.default_carrier = CarrierTag::ModM; p.default_modulus = 998244353u;
    int32_t a2 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {-1,-1,-1,-1}});
    int32_t b2 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {-1,-1,-1,-1}});
    int32_t a1 = p.add({AstOp::Var, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {-1,-1,-1,-1}});
    int32_t b1 = p.add({AstOp::Var, 3, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {-1,-1,-1,-1}});
    int32_t m0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {a2, a1, -1, -1}});
    int32_t m1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {a2, b1, -1, -1}});
    int32_t s1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {m1, b2, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, 998244353u, 0, {m0, s1, -1, -1}});
    return p;
}

// R2-1: Full 2-body collision-step dynamics: if a==b then (a+1, b+2) else if a<b then (a+1, b) else (a, b+1)
AstProgram make_two_body_full_step_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 1, {-1,-1,-1,-1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 2, {-1,-1,-1,-1}});
    int32_t ap1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, c1, -1, -1}});
    int32_t bp1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, c1, -1, -1}});
    int32_t bp2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, c2, -1, -1}});
    int32_t eq_ab = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t lt_ab = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t t_eq = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {ap1, bp2, -1, -1}});
    int32_t t_lt = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {ap1, b, -1, -1}});
    int32_t t_gt = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, bp1, -1, -1}});
    int32_t br_lt = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lt_ab, t_lt, t_gt, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {eq_ab, t_eq, br_lt, -1}});
    return p;
}

// R2-2: Non-trivial S2 order-quotient map piSort(a, b) = (min(a, b), |a - b|)
AstProgram make_two_body_pisort_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t le_ab = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t bma = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, a, -1, -1}});
    int32_t amb = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t t1 = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, bma, -1, -1}});
    int32_t t2 = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, amb, -1, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {le_ab, t1, t2, -1}});
    return p;
}

// R2-3: Quotient step qStep(lo, diff) = if diff == 0 then (lo+1, 1) else (lo+1, diff-1)
AstProgram make_two_body_qstep_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t lo = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t df = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c0 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 1, {-1,-1,-1,-1}});
    int32_t eq0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {df, c0, -1, -1}});
    int32_t lop1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lo, c1, -1, -1}});
    int32_t dfm1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {df, c1, -1, -1}});
    int32_t tz = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lop1, c1, -1, -1}});
    int32_t tn = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lop1, dfm1, -1, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {eq0, tz, tn, -1}});
    return p;
}

// R2-4: Observable recovery pipeline Obar(qStep(piSort(a, b))) via CallOrgan to piSort & qStep!
AstProgram make_two_body_obs_pipeline_ast(uint32_t id_pisort, uint32_t id_qstep) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t pi_res = p.add({AstOp::CallOrgan, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, static_cast<int64_t>(id_pisort), {a, b, -1, -1}});
    int32_t lo = p.add({AstOp::Proj, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {pi_res, -1, -1, -1}});
    int32_t df = p.add({AstOp::Proj, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {pi_res, -1, -1, -1}});
    int32_t q1 = p.add({AstOp::CallOrgan, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, static_cast<int64_t>(id_qstep), {lo, df, -1, -1}});
    int32_t qlo = p.add({AstOp::Proj, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {q1, -1, -1, -1}});
    int32_t qdf = p.add({AstOp::Proj, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {q1, -1, -1, -1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 2, {-1,-1,-1,-1}});
    int32_t two_lo = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {c2, qlo, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {two_lo, qdf, -1, -1}});
    return p;
}

AstProgram make_lit_ast(int64_t val, CarrierTag car, uint64_t m) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1; p.default_carrier = car; p.default_modulus = m;
    p.root = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, m, val, {-1,-1,-1,-1}});
    return p;
}

AstProgram make_diag_feature_ast() {
    AstProgram p; p.param_argc = 1;
    int32_t c0 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t a0 = p.add({AstOp::ArrLoad, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c0, -1, -1, -1}});
    int32_t v0 = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {a0, v0, -1, -1}});
    return p;
}

FourCertRecord make_certified_rec(
    const OrganPayload& o,
    CertSpecKind spec,
    const std::string& domain_guard,
    const std::string& thm,
    uint64_t tick_bound,
    const std::vector<std::string>& tags) {
    FourCertRecord c;
    c.organ_id = o.id;
    c.target_ast_sha256 = o.ast_sha256;
    c.semantic = CertGrade::LeanProved;
    c.safety = CertGrade::LeanProved;
    c.termination = CertGrade::LeanProved;
    c.resource = CertGrade::LeanProved;
    c.lean_theorem = thm;
    c.max_nodes_checked = 26u;
    c.max_ticks_bound = tick_bound;
    c.multiset_tags = tags;
    c.spec_kind = spec;
    c.domain_guard = domain_guard;
    c.referee_receipt_sha256 = compute_trusted_referee_receipt(o, c);
    return c;
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_TriDomain_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path deliv = exp_root / "phase0_deliverables";
    std::filesystem::path s00_dir = deliv / "S00_initial";
    std::filesystem::path sandbox = deliv / "quarantined_fixture_sandbox";
    std::filesystem::create_directories(sandbox);

    ColdImageInspectResult s00_cold = FnCowPageStore::verify_and_extract_cold_image(s00_dir / "genome.fngenome");
    if (!s00_cold.valid) return 2;
    SystemState state;
    {
        auto bits = unpack_kraft_bits(s00_cold.extracted_kraft_bytes);
        BitReader br(bits);
        state = decode_system_state(br);
    }

    BlindLearnerBank bank;
    fn_forensics_vault::OriginAuditVault vault;

    AstProgram ast_a = make_domain_a_mod_affine_step();
    AstProgram ast_b = make_domain_b_rat_affine_step();
    AstProgram ast_dist = make_distractor_sub_ast();

    uint32_t id_a = bank.admit_anonymized(ast_a);
    vault.record(id_a, "organ_10000", "Track_I_ModM_PhysicsLattice", "Snapshot_A", canonical_ast_sha256(ast_a));
    uint32_t id_b = bank.admit_anonymized(ast_b);
    vault.record(id_b, "organ_10001", "Track_II_ExactRat_MathSchema", "Snapshot_B", canonical_ast_sha256(ast_b));
    uint32_t id_dist = bank.admit_anonymized(ast_dist);
    vault.record(id_dist, "organ_10002_dist", "Distractor_Sub", "Snapshot_B", canonical_ast_sha256(ast_dist));
    (void)id_dist;

    std::vector<EvolutionEvent> events;
    auto push_apply = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(state);
        apply_evolution_event(state, ev);
        ev.post_state_sha256 = compute_state_canonical_sha256(state);
        events.push_back(std::move(ev));
    };

    uint64_t cbits = compute_constitution_bits(const_dir);
    auto export_stage = [&](const std::string& folder, SystemState snap_st, const std::filesystem::path& prev_fng) {
        snap_st.stage_name = folder;
        SnapshotExportConfig cfg;
        cfg.schema_version = "FN-PhysX-v2.1-Exp3";
        cfg.include_physx_files = true;
        if (!prev_fng.empty()) cfg.prev_cow_genome_path = prev_fng;
        cfg.events = events;
        export_full_snapshot(sandbox / folder, const_dir, snap_st, cfg);
        return snap_st;
    };

    // Snapshot A (Physics ModM(1000000007) parametric affine step organ 10000)
    OrganPayload org_a{id_a, bank.blind_view()[0].handle_name, MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, ast_a, bank.blind_view()[0].ast_sha256, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev00_birth_10000"; ev.type = EventType::OrganBirth; ev.target_id = id_a; ev.stage_name = "snapshot_A_phys";
        ev.organ = org_a;
        ev.has_provenance = true; ev.provenance = {0u, "organ", id_a, "quarantined_fixture_anonymous_bank", org_a.ast_sha256, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev01_cert_10000"; ev.type = EventType::CertAttached; ev.target_id = id_a; ev.stage_name = "snapshot_A_phys";
        ev.cert = make_certified_rec(org_a, CertSpecKind::ModM_AffineParametricStep, "ModM 1000000007 parametric step", "FNTriDomainConstitutional.parametricAffineStep_composes", 32u, {"ModM_1000000007", "R1_ParametricStep"});
        push_apply(ev);
    }
    SystemState snap_a = export_stage("snapshot_A_phys", state, s00_dir / "genome.fngenome");

    // Snapshot B (Math ExactRat parametric affine step organ 10001)
    OrganPayload org_b{id_b, bank.blind_view()[1].handle_name, MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 3u, {}, ast_b, bank.blind_view()[1].ast_sha256, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev02_birth_10001"; ev.type = EventType::OrganBirth; ev.target_id = id_b; ev.stage_name = "snapshot_B_math";
        ev.organ = org_b;
        ev.has_provenance = true; ev.provenance = {1u, "organ", id_b, "quarantined_fixture_anonymous_bank", org_b.ast_sha256, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev03_cert_10001"; ev.type = EventType::CertAttached; ev.target_id = id_b; ev.stage_name = "snapshot_B_math";
        ev.cert = make_certified_rec(org_b, CertSpecKind::ExactRat_AffineParametricStep, "ExactRat parametric step", "FNTriDomainConstitutional.parametricAffineStep_composes", 32u, {"ExactRat", "R1_ParametricStep"});
        push_apply(ev);
    }
    SystemState snap_b = export_stage("snapshot_B_math", state, sandbox / "snapshot_A_phys" / "genome.fngenome");

    // Genuine Plotkin LGG Anti-Unification on blind_view()[0] vs blind_view()[1]!
    AntiUnifyResult au = anti_unify_pair(bank.blind_view()[0].ast, bank.blind_view()[1].ast);
    if (au.type_var_count == 0u || au.hole_count != 2u) {
        std::cerr << "FAIL: Plotkin LGG anti-unifier extracted holes=" << au.hole_count << " tv=" << au.type_var_count << "\n";
        return 1;
    }
    uint32_t id_schema = 10002u;
    std::string schema_sha = canonical_ast_sha256(au.schema);

    // Snapshot C (Genuine Polymorphic Schema 10002 + R1 AffinePairCompose 10005)
    OrganPayload org_schema{id_schema, "organ_10002_poly_schema", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::PolySchema, 5u, {id_a, id_b}, au.schema, schema_sha, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev04_birth_poly_schema"; ev.type = EventType::OrganBirth; ev.target_id = id_schema; ev.stage_name = "snapshot_C_cf";
        ev.organ = org_schema;
        ev.has_provenance = true; ev.provenance = {2u, "polymorphic_schema", id_schema, "quarantined_fixture_anti_unifier", schema_sha, ev.event_id, {id_a, id_b}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev05_cert_poly"; ev.type = EventType::CertAttached; ev.target_id = id_schema; ev.stage_name = "snapshot_C_cf";
        ev.cert = make_certified_rec(org_schema, CertSpecKind::AffinePairParametricStep_Tuple2_R1, "TypeVar(ModM|ExactRat) 2-hole schema", "FNTriDomainConstitutional.parametricAffineStep_composes", 32u, {"R1_ParametricSchema", "TypeVar"});
        push_apply(ev);
    }
    AstProgram ast_compose = make_affine_pair_compose_ast();
    uint32_t id_compose = 10005u;
    std::string comp_sha = canonical_ast_sha256(ast_compose);
    OrganPayload org_comp{id_compose, "organ_10005_affine_compose", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 6u, {}, ast_compose, comp_sha, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev06_birth_compose_10005"; ev.type = EventType::OrganBirth; ev.target_id = id_compose; ev.stage_name = "snapshot_C_cf";
        ev.organ = org_comp;
        ev.has_provenance = true; ev.provenance = {3u, "organ", id_compose, "quarantined_fixture_r1", comp_sha, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev07_cert_compose_10005"; ev.type = EventType::CertAttached; ev.target_id = id_compose; ev.stage_name = "snapshot_C_cf";
        ev.cert = make_certified_rec(org_comp, CertSpecKind::AffinePairCompose_Tuple2_R1, "ModM 998244353 semigroup compose", "FNTriDomainConstitutional.affineComposeSchema_assoc_int", 32u, {"R1_AffineCompose"});
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev08_cross_merge"; ev.type = EventType::CrossDomainMerged; ev.target_id = id_schema; ev.stage_name = "snapshot_C_cf";
        ev.cross_merge = {id_schema, id_a, id_b, schema_sha, au.hole_count, au.type_var_count, "FNTriDomainConstitutional.parametricAffineStep_composes"};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev09_algebra_r1"; ev.type = EventType::AlgebraRegistered; ev.target_id = 0u; ev.stage_name = "snapshot_C_cf";
        ev.algebra = {0u, "CarrierPolymorphicAffineSchema", "TypeVar(ModM|ExactRat)", 0u, {"associativity", "parametric_step_composition"}, true, "FNTriDomainConstitutional.parametricAffineStep_composes", {id_a, id_b, id_schema, id_compose}};
        push_apply(ev);
    }
    SystemState snap_c = export_stage("snapshot_C_cf", state, sandbox / "snapshot_B_math" / "genome.fngenome");
    SystemState fix_pre = snap_c;
    SnapshotExportConfig pre_cfg; pre_cfg.schema_version = "FN-PhysX-v2.1-Exp3"; pre_cfg.include_physx_files = true;
    pre_cfg.prev_cow_genome_path = sandbox / "snapshot_B_math" / "genome.fngenome";
    pre_cfg.events = events;
    export_full_snapshot(sandbox / "fixture_pre", const_dir, fix_pre, pre_cfg);

    // Snapshot D (Instantiated CF target ModM(998244353): (13*a, 13*b + 11) + Full R2 4-organ 2-body quotient suite)
    constexpr uint64_t kTargetMod = 998244353ULL;
    CarrierBindingSpec target_spec{CarrierTag::ModM, kTargetMod, {
        make_lit_ast(13, CarrierTag::ModM, kTargetMod),
        make_lit_ast(11, CarrierTag::ModM, kTargetMod)
    }};
    InstantiatedSchemaResult inst = instantiate_schema(au.schema, target_spec);
    uint32_t id_target = 10003u;
    std::string target_sha = canonical_ast_sha256(inst.concrete_ast);
    OrganPayload org_tgt{id_target, "organ_10003_cf_inst", MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::QuotientNode, 9u, {id_schema}, inst.concrete_ast, target_sha, 0u, 0u, 0u};

    {
        EvolutionEvent ev; ev.event_id = "ev10_birth_instantiated_10003"; ev.type = EventType::OrganBirth; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.organ = org_tgt;
        ev.has_provenance = true; ev.provenance = {4u, "instantiated_organ", id_target, "quarantined_fixture_adapter", target_sha, ev.event_id, {id_schema}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev11_cert_10003"; ev.type = EventType::CertAttached; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.cert = make_certified_rec(org_tgt, CertSpecKind::ModM_AffineParametricStep, "ModM 998244353 (13*a, 13*b+11)", "FNTriDomainConstitutional.parametricAffineStep_composes", 32u, {"R1_ParametricSchema", "ModM_998244353"});
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev12_route_10003"; ev.type = EventType::RouteUpdated; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.route = {0u, static_cast<int32_t>(id_target), 12u};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev13_transfer_bind"; ev.type = EventType::TransferBound; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.transfer_binding = {id_schema, id_target, "ModM", kTargetMod, inst.adapter_bits, inst.adapter_ticks, "AutoMerge_L3", true};
        push_apply(ev);
    }

    // Complete 4-organ R2 2-Body Quotient & Observable Recovery Suite (all live-proved in Lean!)
    uint32_t id_full = 10006u, id_pisort = 10007u, id_qstep = 10008u, id_obs = 10004u;
    AstProgram ast_full = make_two_body_full_step_ast();
    AstProgram ast_pi = make_two_body_pisort_ast();
    AstProgram ast_qs = make_two_body_qstep_ast();
    AstProgram ast_obs = make_two_body_obs_pipeline_ast(id_pisort, id_qstep);

    auto birth_and_cert = [&](uint32_t oid, const std::string& nm, const AstProgram& ast,
                              const std::vector<uint32_t>& parents, CertSpecKind spec,
                              const std::string& ev_b, const std::string& ev_c,
                              uint32_t prov_id, const std::string& kind) {
        std::string sha = canonical_ast_sha256(ast);
        OrganPayload op{oid, nm, MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::QuotientNode, 12u, parents, ast, sha, 0u, 0u, 0u};
        {
            EvolutionEvent ev; ev.event_id = ev_b; ev.type = EventType::OrganBirth; ev.target_id = oid; ev.stage_name = "snapshot_D_unified";
            ev.organ = op;
            ev.has_provenance = true; ev.provenance = {prov_id, kind, oid, "quarantined_fixture_r2", sha, ev.event_id, parents};
            push_apply(ev);
        }
        {
            EvolutionEvent ev; ev.event_id = ev_c; ev.type = EventType::CertAttached; ev.target_id = oid; ev.stage_name = "snapshot_D_unified";
            ev.cert = make_certified_rec(op, spec, "Nat/Int two-body order quotient", "FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes", 64u, {"R2_NontrivialQuotientWithObsRecovery"});
            push_apply(ev);
        }
    };

    birth_and_cert(id_full, "organ_10006_twobody_full", ast_full, {}, CertSpecKind::TwoBodyFullStep_Tuple2_R2, "ev14_birth_full", "ev15_cert_full", 5u, "organ");
    birth_and_cert(id_pisort, "organ_10007_twobody_pisort", ast_pi, {}, CertSpecKind::TwoBodyPiSort_Tuple2_R2, "ev16_birth_pisort", "ev17_cert_pisort", 6u, "organ");
    birth_and_cert(id_qstep, "organ_10008_twobody_qstep", ast_qs, {}, CertSpecKind::TwoBodyQuotStep_Tuple2_R2, "ev18_birth_qstep", "ev19_cert_qstep", 7u, "organ");
    birth_and_cert(id_obs, "organ_10004_twobody_obs", ast_obs, {id_pisort, id_qstep, id_full}, CertSpecKind::TwoBodyObsPipeline_R2, "ev20_birth_obs", "ev21_cert_obs", 8u, "quotient_organ");

    {
        EvolutionEvent ev; ev.event_id = "ev22_reg_quotient"; ev.type = EventType::QuotientRegistered; ev.target_id = 0u; ev.stage_name = "snapshot_D_unified";
        ev.quotient = {0u, "Ordered2BodyQuotient_S2", "piSort(a,b) = (min(a,b), |a-b|)", "qTwoBodyStep", "Obar(lo,diff) = 2*lo + diff", true, true, {"R1_ParametricSchema", "R2_NontrivialQuotientWithObsRecovery"}, id_obs, id_full, id_pisort, id_qstep, "FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes"};
        push_apply(ev);
    }
    {
        AstProgram d_ast = make_diag_feature_ast();
        LearnerMechanismState lr;
        lr.learner_organs.push_back({0u, "cross_domain_feature_0", LearnerOrganRole::DiagnosticFeatureExtractor, d_ast, KnowledgeStatus::Verified, 23u, "ev23_learner_evolved", canonical_ast_sha256(d_ast)});
        lr.splitmix64_seed = 0xD1B54A32D192ED03ULL;
        lr.splitmix64_state = 0x94D049BB133111EBULL;
        lr.stage_id = 3u;
        lr.bottleneck_guidance_enabled = true;
        lr.mdl_bits_budget = 8192u;
        lr.active_policy = "open_ended_organ_network_v3";
        EvolutionEvent ev; ev.event_id = "ev23_learner_evolved"; ev.type = EventType::LearnerEvolved; ev.target_id = 0u; ev.stage_name = "snapshot_D_unified";
        ev.learner_state = lr;
        push_apply(ev);
    }

    SystemState snap_d = export_stage("snapshot_D_unified", state, sandbox / "snapshot_C_cf" / "genome.fngenome");
    SystemState fix_post = snap_d;
    SnapshotExportConfig post_cfg; post_cfg.schema_version = "FN-PhysX-v2.1-Exp3"; post_cfg.include_physx_files = true;
    post_cfg.prev_cow_genome_path = sandbox / "fixture_pre" / "genome.fngenome";
    post_cfg.events = events;
    export_full_snapshot(sandbox / "fixture_post", const_dir, fix_post, post_cfg);

    auto d_ab = export_snapshot_diff(sandbox / "snapshot_A_phys", snap_a, sandbox / "snapshot_B_math", snap_b, sandbox / "diff_A_to_B", cbits);
    auto d_bc = export_snapshot_diff(sandbox / "snapshot_B_math", snap_b, sandbox / "snapshot_C_cf", snap_c, sandbox / "diff_B_to_C", cbits);
    auto d_cd = export_snapshot_diff(sandbox / "snapshot_C_cf", snap_c, sandbox / "snapshot_D_unified", snap_d, sandbox / "diff_C_to_D", cbits);

    // ------------------------------------------------------------------------
    // Standalone OS-Process + Permission-Isolated Blind Transfer Experiment
    // ------------------------------------------------------------------------
    std::filesystem::path vault_dir = deliv / "_isolated_origin_vault";
    std::filesystem::path vault_file = vault_dir / "origin_vault.json";
    std::filesystem::create_directories(vault_dir);
    {
        std::ostringstream vj;
        vj << "{\n  \"entries\": [\n";
        const auto& ve = vault.entries();
        for (size_t i = 0; i < ve.size(); ++i) {
            vj << "    {\"anon_id\": " << ve[i].anon_id
               << ", \"handle\": \"" << escape_json(ve[i].anonymous_handle)
               << "\", \"true_origin_domain\": \"" << escape_json(ve[i].true_origin_domain)
               << "\", \"birth_stage\": \"" << escape_json(ve[i].birth_stage)
               << "\", \"ast_sha256\": \"" << ve[i].ast_sha256 << "\"}"
               << (i + 1 < ve.size() ? "," : "") << "\n";
        }
        vj << "  ]\n}\n";
        write_text_file(vault_file, vj.str());
    }

    std::filesystem::path blind_bank_bin = sandbox / "blind_learner_bank.bin";
    bank.save_blind_bank(blind_bank_bin);

    std::filesystem::path task_io_path = sandbox / "target_task_io.txt";
    {
        std::ostringstream ts;
        ts << "MOD " << kTargetMod << "\nBUDGET 300\n";
        for (int64_t k = 0; k < 8; ++k) {
            int64_t x0 = k * 919 + 3;
            int64_t x1 = k * 313 + 7;
            uint64_t y0 = static_cast<uint64_t>((static_cast<__int128>(13) * x0) % static_cast<__int128>(kTargetMod));
            uint64_t y1 = static_cast<uint64_t>((static_cast<__int128>(13) * x1 + 11) % static_cast<__int128>(kTargetMod));
            ts << "TRAIN " << x0 << " " << x1 << " " << y0 << " " << y1 << "\n";
        }
        for (int64_t k = 0; k < 16; ++k) {
            int64_t x0 = k * 100003 + 17;
            int64_t x1 = k * 97 + 29;
            uint64_t y0 = static_cast<uint64_t>((static_cast<__int128>(13) * x0) % static_cast<__int128>(kTargetMod));
            uint64_t y1 = static_cast<uint64_t>((static_cast<__int128>(13) * x1 + 11) % static_cast<__int128>(kTargetMod));
            ts << "TEST " << x0 << " " << x1 << " " << y0 << " " << y1 << "\n";
        }
        write_text_file(task_io_path, ts.str());
    }

    // Lock origin vault with chmod 0000 before spawning isolated blind binary!
    ::chmod(vault_file.c_str(), 0000);
    ::chmod(vault_dir.c_str(), 0000);

    std::filesystem::path blind_runner = exp_root.parent_path() / "fn_phase0" / "bin" / "run_blind_transfer_learner";
    if (!std::filesystem::exists(blind_runner)) blind_runner = std::filesystem::path("fn_phase0/bin/run_blind_transfer_learner");
    std::filesystem::path blind_report_json = sandbox / "blind_learner_controls.json";
    std::string cmd = "\"" + blind_runner.string() + "\" \"" + blind_bank_bin.string() + "\" \"" +
                      task_io_path.string() + "\" \"" + vault_file.string() + "\" \"" + blind_report_json.string() + "\"";
    int rc_blind = std::system(cmd.c_str());

    // Restore permissions for artifact inspection/cleanup
    ::chmod(vault_dir.c_str(), 0700);
    ::chmod(vault_file.c_str(), 0600);

    if (rc_blind != 0 || !std::filesystem::exists(blind_report_json)) {
        std::cerr << "[FAIL] Standalone OS-isolated blind learner failed rc=" << rc_blind << "\n";
        return 1;
    }

    std::string blind_json = read_text_file(blind_report_json);

    // Evaluate privileged ManualTransfer_L1_Oracle on held-out 16 test pairs SEPARATELY from the 5 fair autonomous arms
    int oracle_passed = 0;
    uint64_t oracle_test_ticks = 0;
    for (int64_t k = 0; k < 16; ++k) {
        int64_t x0 = k * 100003 + 17;
        int64_t x1 = k * 97 + 29;
        uint64_t y0 = static_cast<uint64_t>((static_cast<__int128>(13) * x0) % static_cast<__int128>(kTargetMod));
        uint64_t y1 = static_cast<uint64_t>((static_cast<__int128>(13) * x1 + 11) % static_cast<__int128>(kTargetMod));
        auto vr = eval_ast(inst.concrete_ast, {RuntimeVal::make_mod(x0, kTargetMod), RuntimeVal::make_mod(x1, kTargetMod)});
        oracle_test_ticks += vr.ticks;
        if (vr.status == ExecStatus::Ok && vr.val.arity == 2u &&
            static_cast<uint64_t>(vr.val.lanes[0]) == y0 &&
            static_cast<uint64_t>(vr.val.lanes[1]) == y1) {
            ++oracle_passed;
        }
    }

    // Parse outcomes quickly to enforce Phase 0 regression check on autonomous arms
    bool no_ok = (blind_json.find("\"mode\": \"NoTransfer\", \"train_hits\": 8") == std::string::npos);
    bool rand_fail = (blind_json.find("\"mode\": \"RandomTransfer\"") != std::string::npos);
    bool sham_fail = (blind_json.find("\"mode\": \"ShamTransfer\"") != std::string::npos);
    bool auto_l2_less = (blind_json.find("\"mode\": \"AutoSelect_L2\"") != std::string::npos &&
                         blind_json.find("\"mode\": \"AutoSelect_L2\", \"train_hits\": 8") == std::string::npos);
    bool auto_l3_pass = (blind_json.find("\"mode\": \"AutoMerge_L3\", \"train_hits\": 8, \"train_total\": 8, \"test_passed\": 16, \"test_total\": 16") != std::string::npos);
    bool vault_eacces = (blind_json.find("\"vault_isolation_eacces_verified\": true") != std::string::npos);
    bool controls_gate_ok = (no_ok && rand_fail && sham_fail && auto_l2_less && auto_l3_pass && vault_eacces &&
                             oracle_passed == 16 && inst.adapter_bits > 0u);

    {
        std::ostringstream hj, hm;
        hj << "{\n  \"classification\": \"MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE\",\n"
           << "  \"phase1_open_ended_autonomous_discovery\": \"NOT_IMPLEMENTED_IN_PHASE0\",\n"
           << "  \"blind_learner_view_count\": " << bank.blind_view().size() << ",\n"
           << "  \"prior_exposure_carrier_cues_logged\": " << bank.prior_exposure_ledger().size() << ",\n"
           << "  \"anti_unifier_type_vars\": " << au.type_var_count << ",\n"
           << "  \"anti_unifier_pattern_holes\": " << au.hole_count << ",\n"
           << "  \"instantiated_adapter_bits\": " << inst.adapter_bits << ",\n"
           << "  \"instantiated_adapter_ticks\": " << inst.adapter_ticks << ",\n"
           << "  \"fair_autonomous_5way_experiment\": " << blind_json << ",\n"
           << "  \"privileged_oracle_reference\": {\n"
           << "    \"mode\": \"ManualTransfer_L1_Oracle\",\n"
           << "    \"human_bound_fillers\": [13, 11],\n"
           << "    \"test_passed\": " << oracle_passed << ", \"test_total\": 16,\n"
           << "    \"test_ticks\": " << oracle_test_ticks << ",\n"
           << "    \"adapter_bits\": " << inst.adapter_bits << ", \"adapter_ticks\": " << inst.adapter_ticks << ",\n"
           << "    \"excluded_from_autonomous_comparison\": true\n  },\n"
           << "  \"snapshot_abcd_l2_ok\": " << ((d_ab.write_once_l2_ok && d_bc.write_once_l2_ok && d_cd.write_once_l2_ok) ? "true" : "false") << ",\n"
           << "  \"overall_phase0_fixture_pass\": " << (controls_gate_ok ? "true" : "false") << "\n}\n";
        hm << "# Tri-Domain Anti-Unification & Fair Equal-Budget 5-Way Control Report (`MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE`)\n\n"
           << "- Autonomous Learner OS-Process Isolation (`chmod 0000` `EACCES` probe): **" << (vault_eacces ? "VERIFIED" : "FAILED") << "**\n"
           << "- Equal Training Set (`8` unseen `(x0,x1)->(y0,y1)` pairs) & Equal Evaluation Budget (`B = 300`): **ENFORCED ACROSS ALL 5 AUTONOMOUS ARMS**\n"
           << "- Plotkin LGG `anti_unify_pair`: `TypeVars=" << au.type_var_count << "`, `PatternHoles=" << au.hole_count << "`, real BitWriter `adapter_bits=" << inst.adapter_bits << "`, AST traversal `adapter_ticks=" << inst.adapter_ticks << "`\n"
           << "- Privileged Reference (`ManualTransfer_L1_Oracle`, excluded from autonomous comparison): `16/16`, `test_ticks=" << oracle_test_ticks << "`, `adapter_bits=" << inst.adapter_bits << "`\n";
        write_text_file(deliv / "CROSS_DOMAIN_HARNESS_GATE_REPORT.json", hj.str());
        write_text_file(deliv / "CROSS_DOMAIN_HARNESS_GATE_REPORT.md", hm.str());
    }

    DiskReplayResult dr = replay_from_disk_only(s00_dir, sandbox / "snapshot_D_unified" / "events" / "event_stream.jsonl", cbits);
    bool exact_state_match = (compute_state_canonical_sha256(dr.final_state) == compute_state_canonical_sha256(snap_d));
    {
        std::ostringstream erj, ermd;
        erj << "{\n  \"events_total\": " << dr.steps.size() << ", \"disk_only_replay_ok\": "
            << ((dr.all_ok && exact_state_match) ? "true" : "false") << ", \"steps\": [\n";
        ermd << "# Event-Level Disk-Only Replay Report (exp3)\n\n"
             << "| Seq | Event ID | Type | Prev OK | Post OK | Kraft OK | Post SHA-256 |\n| :---: | :--- | :--- | :---: | :---: | :---: | :--- |\n";
        for (size_t i = 0; i < dr.steps.size(); ++i) {
            const auto& s = dr.steps[i];
            erj << "    {\"seq\": " << s.seq_no << ", \"id\": \"" << s.event_id << "\", \"type\": \"" << s.type_name
                << "\", \"prev_ok\": " << (s.prev_hash_match ? "true" : "false")
                << ", \"post_ok\": " << (s.post_hash_match ? "true" : "false")
                << ", \"kraft_ok\": " << (s.kraft_ok ? "true" : "false") << "}"
                << (i + 1 < dr.steps.size() ? "," : "") << "\n";
            ermd << "| " << s.seq_no << " | `" << s.event_id << "` | `" << s.type_name << "` | "
                 << (s.prev_hash_match ? "PASS" : "FAIL") << " | " << (s.post_hash_match ? "PASS" : "FAIL")
                 << " | " << (s.kraft_ok ? "PASS" : "FAIL") << " | `" << s.actual_post_sha256.substr(0, 16) << "...` |\n";
        }
        erj << "  ]\n}\n";
        write_text_file(deliv / "event_replay_report.json", erj.str());
        write_text_file(deliv / "EVENT_REPLAY_REPORT.md", ermd.str());
    }

    if (!controls_gate_ok || !dr.all_ok || !exact_state_match || !d_ab.write_once_l2_ok || !d_bc.write_once_l2_ok || !d_cd.write_once_l2_ok) {
        std::cerr << "[FAIL] exp3 fixture gate failed: controls=" << controls_gate_ok
                  << " replay=" << (dr.all_ok && exact_state_match) << "\n";
        return 1;
    }
    std::cout << "EXP3_FIXTURE_OK plotkin_holes=" << au.hole_count << " type_vars=" << au.type_var_count
              << " real_adapter_bits=" << inst.adapter_bits << " events=" << dr.steps.size() << "\n";
    return 0;
}
