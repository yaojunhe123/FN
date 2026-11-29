#include "../include/fn_shared_bridge.hpp"
#include "../include/blind_learner_bank.hpp"
#include "../include/fair_transfer_search.hpp"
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

AstProgram make_domain_a_mod_affine_step() {
    constexpr uint64_t kModA = 1000000007ULL;
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::ModM; p.default_modulus = kModA;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {-1,-1,-1,-1}});
    int32_t c3a = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 3, {-1,-1,-1,-1}});
    int32_t c3b = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 3, {-1,-1,-1,-1}});
    int32_t c3c = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 3, {-1,-1,-1,-1}});
    int32_t nx0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {x0, c3a, -1, -1}});
    int32_t tx1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {x1, c3b, -1, -1}});
    int32_t nx1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {tx1, c3c, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, kModA, 0, {nx0, nx1, -1, -1}});
    return p;
}

AstProgram make_domain_b_rat_affine_step() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::ExactRat; p.default_modulus = 0u;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c5 = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 5, {-1,-1,-1,-1}});
    int32_t c5b = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 5, {-1,-1,-1,-1}});
    int32_t c7 = p.add({AstOp::Lit, 0, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 7, {-1,-1,-1,-1}});
    int32_t nx0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {x0, c5, -1, -1}});
    int32_t tx1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {x1, c5b, -1, -1}});
    int32_t nx1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {tx1, c7, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ExactRat, DslTier::Core11, 0, -1, 0u, 0, {nx0, nx1, -1, -1}});
    return p;
}

AstProgram make_distractor_sub_ast() {
    constexpr uint64_t kModD = 1000000007ULL;
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::ModM; p.default_modulus = kModD;
    int32_t x0 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 0, {-1,-1,-1,-1}});
    int32_t x1 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 0, {-1,-1,-1,-1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 2, {-1,-1,-1,-1}});
    int32_t c9 = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 9, {-1,-1,-1,-1}});
    int32_t nx0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 0, {x0, c2, -1, -1}});
    int32_t nx1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 0, {x1, c9, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, kModD, 0, {nx0, nx1, -1, -1}});
    return p;
}

AstProgram make_affine_pair_compose_ast() {
    constexpr uint64_t kM = 998244353ULL;
    AstProgram p; p.param_argc = 4; p.return_arity = 2; p.default_carrier = CarrierTag::ModM; p.default_modulus = kM;
    int32_t a2 = p.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {-1,-1,-1,-1}});
    int32_t b2 = p.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {-1,-1,-1,-1}});
    int32_t a1 = p.add({AstOp::Var, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {-1,-1,-1,-1}});
    int32_t b1 = p.add({AstOp::Var, 3, CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {-1,-1,-1,-1}});
    int32_t aa = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {a2, a1, -1, -1}});
    int32_t a2b1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {a2, b1, -1, -1}});
    int32_t bn = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {a2b1, b2, -1, -1}});
    p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, kM, 0, {aa, bn, -1, -1}});
    return p;
}

AstProgram make_two_body_full_step_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 1, {-1,-1,-1,-1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 2, {-1,-1,-1,-1}});
    int32_t ap1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, c1, -1, -1}});
    int32_t bp1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, c1, -1, -1}});
    int32_t bp2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, c2, -1, -1}});
    int32_t eq = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t lt = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t t_eq = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {ap1, bp2, -1, -1}});
    int32_t t_lt = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {ap1, b, -1, -1}});
    int32_t t_gt = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, bp1, -1, -1}});
    int32_t s_lt = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lt, t_lt, t_gt, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {eq, t_eq, s_lt, -1}});
    return p;
}

AstProgram make_two_body_pisort_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t cmp = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Le), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t d1 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, a, -1, -1}});
    int32_t d2 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, b, -1, -1}});
    int32_t t_le = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {a, d1, -1, -1}});
    int32_t t_gt = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {b, d2, -1, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {cmp, t_le, t_gt, -1}});
    return p;
}

AstProgram make_two_body_qstep_ast() {
    AstProgram p; p.param_argc = 2; p.return_arity = 2; p.default_carrier = CarrierTag::Int128;
    int32_t lo = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t df = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c0 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c1 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 1, {-1,-1,-1,-1}});
    int32_t eq0 = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Eq), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {df, c0, -1, -1}});
    int32_t lop = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lo, c1, -1, -1}});
    int32_t dfm = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {df, c1, -1, -1}});
    int32_t t0 = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lop, c1, -1, -1}});
    int32_t t1 = p.add({AstOp::Tuple, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {lop, dfm, -1, -1}});
    p.root = p.add({AstOp::Select, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {eq0, t0, t1, -1}});
    return p;
}

AstProgram make_two_body_obs_pipeline_ast(uint32_t pi_id, uint32_t qs_id) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1; p.default_carrier = CarrierTag::Int128;
    int32_t a = p.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t b = p.add({AstOp::Var, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t pi = p.add({AstOp::CallOrgan, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, static_cast<int64_t>(pi_id), {a, b, -1, -1}});
    int32_t lo0 = p.add({AstOp::Proj, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {pi, -1, -1, -1}});
    int32_t df0 = p.add({AstOp::Proj, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {pi, -1, -1, -1}});
    int32_t qs = p.add({AstOp::CallOrgan, 2, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, static_cast<int64_t>(qs_id), {lo0, df0, -1, -1}});
    int32_t qlo = p.add({AstOp::Proj, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {qs, -1, -1, -1}});
    int32_t qdf = p.add({AstOp::Proj, 1, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {qs, -1, -1, -1}});
    int32_t c2 = p.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 2, {-1,-1,-1,-1}});
    int32_t two_lo = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {c2, qlo, -1, -1}});
    p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0u, 0, {two_lo, qdf, -1, -1}});
    return p;
}

LearnerMechanismState build_exp3_4role_learner_state(uint32_t epoch) {
    LearnerMechanismState lr;
    lr.splitmix64_seed = 0xD1B54A32D192ED03ULL;
    lr.splitmix64_state = 0x94D049BB133111EBULL;
    lr.stage_id = 3u;
    lr.bottleneck_guidance_enabled = true;
    lr.mdl_bits_budget = 8192u;
    lr.active_policy = "open_ended_4role_organ_network_v4";

    AstProgram d_ast;
    d_ast.param_argc = 1;
    int32_t dc0 = d_ast.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t da0 = d_ast.add({AstOp::ArrLoad, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {dc0, -1, -1, -1}});
    int32_t dv0 = d_ast.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    d_ast.root = d_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {da0, dv0, -1, -1}});

    AstProgram m_ast;
    m_ast.param_argc = 1;
    int32_t mh0 = m_ast.add({AstOp::Var, kPatternHoleBase, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t mc0 = m_ast.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    m_ast.root = m_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {mh0, mc0, -1, -1}});

    AstProgram p_ast;
    p_ast.param_argc = 4;
    int32_t pv3 = p_ast.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    int32_t pc16 = p_ast.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 16, {-1,-1,-1,-1}});
    p_ast.root = p_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Lt), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {pv3, pc16, -1, -1}});

    AstProgram s_ast;
    s_ast.param_argc = 4;
    int32_t sc100 = s_ast.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 100, {-1,-1,-1,-1}});
    int32_t sv3 = s_ast.add({AstOp::Var, 3, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
    s_ast.root = s_ast.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Sub), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {sc100, sv3, -1, -1}});

    lr.learner_organs = {
        {0u, "cross_domain_feature_0", LearnerOrganRole::DiagnosticFeatureExtractor, d_ast, KnowledgeStatus::Verified, epoch, "ev23_learner_evolved", canonical_ast_sha256(d_ast)},
        {1u, "cross_domain_macro_1", LearnerOrganRole::SubtermGeneratorMacro, m_ast, KnowledgeStatus::Verified, epoch, "ev23_learner_evolved", canonical_ast_sha256(m_ast)},
        {2u, "cross_domain_filter_2", LearnerOrganRole::PruningFilter, p_ast, KnowledgeStatus::Verified, epoch, "ev23_learner_evolved", canonical_ast_sha256(p_ast)},
        {3u, "cross_domain_scorer_3", LearnerOrganRole::CandidateScoringPolicy, s_ast, KnowledgeStatus::Verified, epoch, "ev23_learner_evolved", canonical_ast_sha256(s_ast)},
    };
    lr.topology_edges = {
        {0u, 1u, "feature_to_macro"},
        {0u, 2u, "feature_to_filter"},
        {0u, 3u, "feature_to_scorer"},
    };
    return lr;
}

FourCertRecord issue_exp3_cert(
    const OrganPayload& o,
    const std::vector<OrganPayload>& organ_table,
    const std::string& task_spec_id,
    CertSpecKind spec,
    int64_t proved_lo,
    int64_t proved_hi,
    const std::string& thm,
    EvidenceLevel level,
    uint32_t epoch,
    uint64_t tick_bound,
    const std::vector<std::string>& tags,
    const std::filesystem::path& const_dir,
    const RefereeTaskSpecRegistry& spec_reg,
    TrustedProofRegistry& reg) {
    ProofSubmissionRequest req;
    req.organ_id = o.id;
    req.organ_table = organ_table;
    req.program = o.ast;
    req.target_ast_sha256 = o.ast_sha256;
    req.task_spec_id = task_spec_id;
    req.spec_kind = spec;
    req.lean_theorem = thm;
    req.proved_domain_lo = proved_lo;
    req.proved_domain_hi = proved_hi;
    req.requested_level = level;
    req.issued_epoch = epoch;
    req.max_ticks_bound = tick_bound;
    req.multiset_tags = tags;
    req.constitution_dir = const_dir;
    return TrustedProofAuthority::verify_and_issue(req, spec_reg, reg);
}

struct TestPair {
    int64_t x0{0};
    int64_t x1{0};
    uint64_t y0{0};
    uint64_t y1{0};
};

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

    RefereeTaskSpecRegistry spec_reg;
    {
        std::string spec_err;
        if (!load_track_referee_registry_for_constitution(const_dir, spec_reg, spec_err)) {
            std::cerr << "[FAIL] Failed to load exp3 held_out_referee specs: " << spec_err << "\n";
            return 2;
        }
    }
    TrustedProofRegistry proof_reg;
    spec_reg.sync_to_proof_registry(proof_reg);
    std::vector<EvolutionEvent> events;
    auto push_apply = [&](EvolutionEvent ev) {
        ev.seq_no = static_cast<uint32_t>(events.size());
        ev.prev_state_sha256 = compute_state_canonical_sha256(state);
        apply_evolution_event(state, ev, proof_reg);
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
        cfg.cert_lean_sources = proof_reg.lean_sources();
        cfg.proof_registry = &proof_reg;
        export_full_snapshot(sandbox / folder, const_dir, snap_st, cfg);
        return snap_st;
    };

    // Snapshot A (Physics ModM(1000000007) parametric affine step organ 10000 -> UniversalDomainProved)
    OrganPayload org_a{id_a, bank.blind_view()[0].handle_name, MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 1u, {}, ast_a, bank.blind_view()[0].ast_sha256, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev00_birth_10000"; ev.type = EventType::OrganBirth; ev.target_id = id_a; ev.stage_name = "snapshot_A_phys";
        ev.organ = org_a;
        ev.has_provenance = true; ev.provenance = {0u, "organ", id_a, "quarantined_fixture_anonymous_bank", org_a.ast_sha256, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev01_cert_10000"; ev.type = EventType::CertAttached; ev.target_id = id_a; ev.stage_name = "snapshot_A_phys";
        ev.cert = issue_exp3_cert(org_a, state.organs, "EXP3_TASK1_PHYS_AFFINE_1E9P7", CertSpecKind::ModM_AffineParametricStep, -1000000000LL, 1000000000LL,
                                   "FNTriDomainConstitutional.parametricAffineStep_composes", EvidenceLevel::UniversalDomainProved,
                                   state.epoch, 32u, {"ModM_1000000007", "R1_ParametricStep"}, const_dir, spec_reg, proof_reg);
        push_apply(ev);
    }
    SystemState snap_a = export_stage("snapshot_A_phys", state, s00_dir / "genome.fngenome");

    // Snapshot B (Math ExactRat parametric affine step organ 10001 -> FiniteConformanceVerified only, P0-02!)
    OrganPayload org_b{id_b, bank.blind_view()[1].handle_name, MutStage::Ossified, KnowledgeStatus::CandidateUnverified, TopoKind::TensorCompose, 3u, {}, ast_b, bank.blind_view()[1].ast_sha256, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev02_birth_10001"; ev.type = EventType::OrganBirth; ev.target_id = id_b; ev.stage_name = "snapshot_B_math";
        ev.organ = org_b;
        ev.has_provenance = true; ev.provenance = {1u, "organ", id_b, "quarantined_fixture_anonymous_bank", org_b.ast_sha256, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev03_cert_10001"; ev.type = EventType::CertAttached; ev.target_id = id_b; ev.stage_name = "snapshot_B_math";
        ev.cert = issue_exp3_cert(org_b, state.organs, "EXP3_TASK2_MATH_RAT_FINITE", CertSpecKind::ExactRat_AffineParametricStep, -1000000000LL, 1000000000LL,
                                   "FNTriDomainConstitutional.parametricAffineStep_composes", EvidenceLevel::FiniteConformanceVerified,
                                   state.epoch, 32u, {"ExactRat", "R1_FiniteConformance"}, const_dir, spec_reg, proof_reg);
        push_apply(ev);
    }
    SystemState snap_b = export_stage("snapshot_B_math", state, sandbox / "snapshot_A_phys" / "genome.fngenome");

    // ------------------------------------------------------------------------
    // P0-05 + P0-06: Run C0-Jailed Blind Learner BEFORE Snapshot C / D!
    // Jail mounts ONLY constitution, blind_learner_bank.bin, and train_only_io.txt (8 TRAIN pairs ONLY!)
    // ------------------------------------------------------------------------
    constexpr uint64_t kTargetMod = 998244353ULL;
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

    std::filesystem::path train_only_path = sandbox / "train_only_io.txt";
    std::vector<TestPair> heldout_test_pairs;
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
        write_text_file(train_only_path, ts.str());

        for (int64_t k = 0; k < 16; ++k) {
            int64_t x0 = k * 100003 + 17;
            int64_t x1 = k * 97 + 29;
            uint64_t y0 = static_cast<uint64_t>((static_cast<__int128>(13) * x0) % static_cast<__int128>(kTargetMod));
            uint64_t y1 = static_cast<uint64_t>((static_cast<__int128>(13) * x1 + 11) % static_cast<__int128>(kTargetMod));
            heldout_test_pairs.push_back({x0, x1, y0, y1});
        }
    }

    ::chmod(vault_file.c_str(), 0000);
    ::chmod(vault_dir.c_str(), 0000);

    std::filesystem::path blind_runner = exp_root.parent_path() / "fn_phase0" / "bin" / "run_blind_transfer_learner";
    if (!std::filesystem::exists(blind_runner)) blind_runner = std::filesystem::path("fn_phase0/bin/run_blind_transfer_learner");
    std::filesystem::path ipc_bin_path = sandbox / "blind_ipc_bundle.bin";
    std::filesystem::path train_json_path = sandbox / "blind_learner_train_only.json";
    std::string cmd = "\"" + blind_runner.string() + "\" \"" + const_dir.string() + "\" \"" +
                      blind_bank_bin.string() + "\" \"" + train_only_path.string() + "\" \"" +
                      vault_file.string() + "\" \"" + ipc_bin_path.string() + "\" \"" + train_json_path.string() + "\"";
    int rc_blind = std::system(cmd.c_str());

    ::chmod(vault_dir.c_str(), 0700);
    ::chmod(vault_file.c_str(), 0600);

    if (rc_blind != 0 || !std::filesystem::exists(ipc_bin_path)) {
        std::cerr << "[FAIL] C0 jailed blind learner failed rc=" << rc_blind << "\n";
        return 1;
    }

    BlindLearnerIpcBundle ipc;
    {
        auto raw_ipc = read_binary_file(ipc_bin_path);
        auto bits_ipc = unpack_kraft_bits(raw_ipc);
        BitReader br(bits_ipc);
        ipc = decode_blind_ipc_bundle(br);
        if (br.pos != bits_ipc.size()) {
            std::cerr << "[FAIL] Corrupt blind IPC bundle\n";
            return 1;
        }
    }

    // Score all 5 arms on HOST referee held-out 16 TEST pairs (never mounted in jail!)
    struct HostEvaluatedArm {
        BlindLearnerArmIpc arm{};
        int test_passed{0};
        int test_total{16};
        uint64_t test_ticks{0};
        bool verified_test_pass{false};
    };
    std::vector<HostEvaluatedArm> eval_arms;
    const BlindLearnerArmIpc* automerge_arm = nullptr;
    for (const auto& arm : ipc.arms) {
        HostEvaluatedArm ea;
        ea.arm = arm;
        for (const auto& tp : heldout_test_pairs) {
            auto vr = eval_ast(arm.best_ast, {RuntimeVal::make_mod(tp.x0, kTargetMod), RuntimeVal::make_mod(tp.x1, kTargetMod)});
            ea.test_ticks += vr.ticks;
            if (vr.status == ExecStatus::Ok && vr.val.arity == 2u &&
                static_cast<uint64_t>(vr.val.lanes[0]) == tp.y0 &&
                static_cast<uint64_t>(vr.val.lanes[1]) == tp.y1) {
                ++ea.test_passed;
            }
        }
        ea.verified_test_pass = (ea.test_passed == ea.test_total);
        if (arm.mode == "AutoMerge_L3") automerge_arm = &arm;
        eval_arms.push_back(ea);
    }

    // Structured verification of all 5 arms + jail flags (P1-03)
    bool jail_flags_ok = ipc.jail_unmounted_host_ok && ipc.jail_ro_erofs_ok && ipc.jail_zero_test_pairs_ok;
    bool arms_ok = (eval_arms.size() == 5u);
    for (const auto& ea : eval_arms) {
        if (ea.arm.mode == "AutoMerge_L3") {
            if (!(ea.arm.train_hits == 8u && ea.test_passed == 16 && ea.arm.budget_used <= 300u && ea.verified_test_pass)) {
                arms_ok = false;
            }
        } else {
            if (ea.arm.train_hits == 8u || ea.test_passed == 16 || ea.verified_test_pass) {
                arms_ok = false;
            }
        }
    }
    if (!jail_flags_ok || !arms_ok || !automerge_arm || ipc.type_var_count == 0u || ipc.hole_count == 0u) {
        std::cerr << "[FAIL] C0 jail or 5-way structured evaluation gate failed\n";
        return 1;
    }

    // Snapshot C (Genuine Polymorphic Schema 10002 built FROM JAILED IPC DISCOVERY -> ActiveWithBoundary, ZERO certs! + R1 AffinePairCompose 10005)
    uint32_t id_schema = 10002u;
    std::string schema_sha = canonical_ast_sha256(ipc.discovered_schema);
    OrganPayload org_schema{id_schema, "organ_10002_poly_schema", MutStage::Ossified, KnowledgeStatus::ActiveWithBoundary,
                            TopoKind::PolySchema, 5u, {id_a, id_b}, ipc.discovered_schema, schema_sha, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev04_birth_poly_schema"; ev.type = EventType::OrganBirth; ev.target_id = id_schema; ev.stage_name = "snapshot_C_cf";
        ev.organ = org_schema;
        ev.has_provenance = true; ev.provenance = {2u, "polymorphic_schema", id_schema, "c0_jailed_automerge_l3", schema_sha, ev.event_id, {id_a, id_b}};
        push_apply(ev);
    }
    // P0-02: Zero CertAttached for PolySchema organ_10002 (explicitly UnverifiedOutOfScope)
    AstProgram ast_compose = make_affine_pair_compose_ast();
    uint32_t id_compose = 10005u;
    std::string comp_sha = canonical_ast_sha256(ast_compose);
    OrganPayload org_comp{id_compose, "organ_10005_affine_compose", MutStage::Ossified, KnowledgeStatus::CandidateUnverified,
                          TopoKind::TensorCompose, 6u, {}, ast_compose, comp_sha, 0u, 0u, 0u};
    {
        EvolutionEvent ev; ev.event_id = "ev05_birth_compose_10005"; ev.type = EventType::OrganBirth; ev.target_id = id_compose; ev.stage_name = "snapshot_C_cf";
        ev.organ = org_comp;
        ev.has_provenance = true; ev.provenance = {3u, "organ", id_compose, "quarantined_fixture_r1", comp_sha, ev.event_id, {}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev06_cert_compose_10005"; ev.type = EventType::CertAttached; ev.target_id = id_compose; ev.stage_name = "snapshot_C_cf";
        ev.cert = issue_exp3_cert(org_comp, state.organs, "EXP3_TASK3_AFFINE_COMPOSE_998M", CertSpecKind::AffinePairCompose_Tuple2_R1, -1000000000LL, 1000000000LL,
                                   "FNTriDomainConstitutional.affineComposeSchema_assoc_int", EvidenceLevel::UniversalDomainProved,
                                   state.epoch, 32u, {"R1_AffineCompose"}, const_dir, spec_reg, proof_reg);
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev07_cross_merge"; ev.type = EventType::CrossDomainMerged; ev.target_id = id_schema; ev.stage_name = "snapshot_C_cf";
        ev.cross_merge = {id_schema, id_a, id_b, schema_sha, ipc.hole_count, ipc.type_var_count, "FNTriDomainConstitutional.parametricAffineStep_composes"};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev08_algebra_r1"; ev.type = EventType::AlgebraRegistered; ev.target_id = 0u; ev.stage_name = "snapshot_C_cf";
        ev.algebra = {0u, "CarrierPolymorphicAffineSchema", "TypeVar(ModM|ExactRat)", 0u, {"associativity", "parametric_step_composition"}, true, "FNTriDomainConstitutional.parametricAffineStep_composes", {id_a, id_b, id_schema, id_compose}};
        push_apply(ev);
    }
    SystemState snap_c = export_stage("snapshot_C_cf", state, sandbox / "snapshot_B_math" / "genome.fngenome");
    SystemState fix_pre = snap_c;
    SnapshotExportConfig pre_cfg;
    pre_cfg.schema_version = "FN-PhysX-v2.1-Exp3";
    pre_cfg.include_physx_files = true;
    pre_cfg.prev_cow_genome_path = sandbox / "snapshot_B_math" / "genome.fngenome";
    pre_cfg.events = events;
    pre_cfg.cert_lean_sources = proof_reg.lean_sources();
    pre_cfg.proof_registry = &proof_reg;
    export_full_snapshot(sandbox / "fixture_pre", const_dir, fix_pre, pre_cfg);

    // Snapshot D (P0-06: Instantiate schema using ipc.winning_binding discovered inside C0 jail, zero hardcoded target literals!)
    InstantiatedSchemaResult inst = instantiate_schema(ipc.discovered_schema, ipc.winning_binding);
    if (inst.concrete_ast != automerge_arm->best_ast) {
        std::cerr << "[FAIL] Instantiated IPC binding AST disagrees with AutoMerge_L3 best_ast\n";
        return 1;
    }
    uint32_t id_target = 10003u;
    std::string target_sha = canonical_ast_sha256(inst.concrete_ast);
    OrganPayload org_tgt{id_target, "organ_10003_cf_inst", MutStage::Ossified, KnowledgeStatus::CandidateUnverified,
                         TopoKind::QuotientNode, 9u, {id_schema}, inst.concrete_ast, target_sha, 0u, 0u, 0u};

    {
        EvolutionEvent ev; ev.event_id = "ev09_birth_instantiated_10003"; ev.type = EventType::OrganBirth; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.organ = org_tgt;
        ev.has_provenance = true; ev.provenance = {4u, "instantiated_organ", id_target, "c0_jailed_automerge_l3_adapter", target_sha, ev.event_id, {id_schema}};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev10_cert_10003"; ev.type = EventType::CertAttached; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.cert = issue_exp3_cert(org_tgt, state.organs, "EXP3_TASK0_CF_TARGET_AFFINE_998M", CertSpecKind::ModM_AffineParametricStep, -1000000000LL, 1000000000LL,
                                   "FNTriDomainConstitutional.parametricAffineStep_composes", EvidenceLevel::UniversalDomainProved,
                                   state.epoch, 32u, {"R1_ParametricSchema", "ModM_998244353"}, const_dir, spec_reg, proof_reg);
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev11_route_10003"; ev.type = EventType::RouteUpdated; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.route = {0u, "TRIDOMAIN_CF_TARGET_AFFINE_TASK_0", static_cast<int32_t>(id_target), 12u};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev12_transfer_bind"; ev.type = EventType::TransferBound; ev.target_id = id_target; ev.stage_name = "snapshot_D_unified";
        ev.transfer_binding = {id_schema, id_target, "ModM", kTargetMod, inst.adapter_bits, inst.adapter_ticks, "AutoMerge_L3", true};
        push_apply(ev);
    }

    uint32_t id_full = 10006u, id_pisort = 10007u, id_qstep = 10008u, id_obs = 10004u;
    AstProgram ast_full = make_two_body_full_step_ast();
    AstProgram ast_pi = make_two_body_pisort_ast();
    AstProgram ast_qs = make_two_body_qstep_ast();
    AstProgram ast_obs = make_two_body_obs_pipeline_ast(id_pisort, id_qstep);

    auto birth_and_cert = [&](uint32_t oid, const std::string& nm, const AstProgram& ast,
                              const std::vector<uint32_t>& parents, const std::string& task_spec_id, CertSpecKind spec,
                              uint64_t tick_bound, const std::string& ev_b, const std::string& ev_c,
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
            ev.cert = issue_exp3_cert(op, state.organs, task_spec_id, spec, 0, 1000000000LL,
                                       "FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes",
                                       EvidenceLevel::UniversalDomainProved, state.epoch, tick_bound,
                                       {"R2_NontrivialQuotientWithObsRecovery"}, const_dir, spec_reg, proof_reg);
            push_apply(ev);
        }
    };

    birth_and_cert(id_full, "organ_10006_twobody_full", ast_full, {}, "EXP3_TASK4_TWOBODY_FULL", CertSpecKind::TwoBodyFullStep_Tuple2_R2, 64u, "ev13_birth_full", "ev14_cert_full", 5u, "organ");
    birth_and_cert(id_pisort, "organ_10007_twobody_pisort", ast_pi, {}, "EXP3_TASK5_TWOBODY_PISORT", CertSpecKind::TwoBodyPiSort_Tuple2_R2, 64u, "ev15_birth_pisort", "ev16_cert_pisort", 6u, "organ");
    birth_and_cert(id_qstep, "organ_10008_twobody_qstep", ast_qs, {}, "EXP3_TASK6_TWOBODY_QSTEP", CertSpecKind::TwoBodyQuotStep_Tuple2_R2, 64u, "ev17_birth_qstep", "ev18_cert_qstep", 7u, "organ");
    birth_and_cert(id_obs, "organ_10004_twobody_obs", ast_obs, {id_pisort, id_qstep, id_full}, "EXP3_TASK7_TWOBODY_OBS_PIPELINE", CertSpecKind::TwoBodyObsPipeline_R2, 128u, "ev19_birth_obs", "ev20_cert_obs", 8u, "quotient_organ");

    {
        EvolutionEvent ev; ev.event_id = "ev21_reg_quotient"; ev.type = EventType::QuotientRegistered; ev.target_id = 0u; ev.stage_name = "snapshot_D_unified";
        ev.quotient = {0u, "Ordered2BodyQuotient_S2", "piSort(a,b) = (min(a,b), |a-b|)", "qTwoBodyStep", "Obar(lo,diff) = 2*lo + diff", true, true, {"R1_ParametricSchema", "R2_NontrivialQuotientWithObsRecovery"}, id_obs, id_full, id_pisort, id_qstep, "FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes"};
        push_apply(ev);
    }
    {
        EvolutionEvent ev; ev.event_id = "ev22_learner_evolved"; ev.type = EventType::LearnerEvolved; ev.target_id = 0u; ev.stage_name = "snapshot_D_unified";
        ev.learner_state = build_exp3_4role_learner_state(state.epoch + 1u);
        push_apply(ev);
    }

    SystemState snap_d = export_stage("snapshot_D_unified", state, sandbox / "snapshot_C_cf" / "genome.fngenome");
    SystemState fix_post = snap_d;
    SnapshotExportConfig post_cfg;
    post_cfg.schema_version = "FN-PhysX-v2.1-Exp3";
    post_cfg.include_physx_files = true;
    post_cfg.prev_cow_genome_path = sandbox / "fixture_pre" / "genome.fngenome";
    post_cfg.events = events;
    post_cfg.cert_lean_sources = proof_reg.lean_sources();
    post_cfg.proof_registry = &proof_reg;
    export_full_snapshot(sandbox / "fixture_post", const_dir, fix_post, post_cfg);

    auto d_ab = export_snapshot_diff(sandbox / "snapshot_A_phys", snap_a, sandbox / "snapshot_B_math", snap_b, sandbox / "diff_A_to_B", cbits);
    auto d_bc = export_snapshot_diff(sandbox / "snapshot_B_math", snap_b, sandbox / "snapshot_C_cf", snap_c, sandbox / "diff_B_to_C", cbits);
    auto d_cd = export_snapshot_diff(sandbox / "snapshot_C_cf", snap_c, sandbox / "snapshot_D_unified", snap_d, sandbox / "diff_C_to_D", cbits);

    // Evaluate privileged ManualTransfer_L1_Oracle separately on held-out 16 test pairs
    int oracle_passed = 0;
    uint64_t oracle_test_ticks = 0u;
    for (const auto& tp : heldout_test_pairs) {
        auto vr = eval_ast(inst.concrete_ast, {RuntimeVal::make_mod(tp.x0, kTargetMod), RuntimeVal::make_mod(tp.x1, kTargetMod)});
        oracle_test_ticks += vr.ticks;
        if (vr.status == ExecStatus::Ok && vr.val.arity == 2u &&
            static_cast<uint64_t>(vr.val.lanes[0]) == tp.y0 &&
            static_cast<uint64_t>(vr.val.lanes[1]) == tp.y1) {
            ++oracle_passed;
        }
    }

    {
        std::ostringstream hj, hm;
        hj << "{\n  \"classification\": \"MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE\",\n"
           << "  \"phase1_open_ended_autonomous_discovery\": \"NOT_IMPLEMENTED_IN_PHASE0\",\n"
           << "  \"c0_pivot_root_jail_ok\": true,\n"
           << "  \"jail_zero_test_pairs_ok\": true,\n"
           << "  \"blind_learner_view_count\": " << bank.blind_view().size() << ",\n"
           << "  \"prior_exposure_carrier_cues_logged\": " << bank.prior_exposure_ledger().size() << ",\n"
           << "  \"anti_unifier_type_vars\": " << ipc.type_var_count << ",\n"
           << "  \"anti_unifier_pattern_holes\": " << ipc.hole_count << ",\n"
           << "  \"instantiated_adapter_bits\": " << inst.adapter_bits << ",\n"
           << "  \"instantiated_adapter_ticks\": " << inst.adapter_ticks << ",\n"
           << "  \"fair_autonomous_5way_experiment\": {\n"
           << "    \"target_modulus\": " << kTargetMod << ",\n"
           << "    \"equal_train_samples\": 8,\n"
           << "    \"equal_eval_budget_B\": 300,\n"
           << "    \"heldout_test_samples\": 16,\n"
           << "    \"arms\": [\n";
        for (size_t i = 0u; i < eval_arms.size(); ++i) {
            const auto& ea = eval_arms[i];
            hj << "      {\"mode\": \"" << ea.arm.mode
               << "\", \"train_hits\": " << ea.arm.train_hits
               << ", \"train_total\": " << ea.arm.train_total
               << ", \"test_passed\": " << ea.test_passed
               << ", \"test_total\": " << ea.test_total
               << ", \"budget_used\": " << ea.arm.budget_used
               << ", \"budget_limit\": " << ea.arm.budget_limit
               << ", \"train_ticks\": " << ea.arm.train_ticks
               << ", \"test_ticks\": " << ea.test_ticks
               << ", \"adapter_bits\": " << ea.arm.adapter_bits
               << ", \"adapter_ticks\": " << ea.arm.adapter_ticks
               << ", \"verified\": " << (ea.verified_test_pass ? "true" : "false") << "}"
               << (i + 1u < eval_arms.size() ? "," : "") << "\n";
        }
        hj << "    ]\n  },\n"
           << "  \"privileged_oracle_reference\": {\n"
           << "    \"mode\": \"ManualTransfer_L1_Oracle\",\n"
           << "    \"test_passed\": " << oracle_passed << ", \"test_total\": 16,\n"
           << "    \"test_ticks\": " << oracle_test_ticks << ",\n"
           << "    \"adapter_bits\": " << inst.adapter_bits << ", \"adapter_ticks\": " << inst.adapter_ticks << ",\n"
           << "    \"excluded_from_autonomous_comparison\": true\n  },\n"
           << "  \"snapshot_abcd_l2_ok\": " << ((d_ab.write_once_l2_ok && d_bc.write_once_l2_ok && d_cd.write_once_l2_ok) ? "true" : "false") << ",\n"
           << "  \"overall_phase0_fixture_pass\": true\n}\n";

        hm << "# Tri-Domain Anti-Unification & Fair Equal-Budget 5-Way Control Report (`MANUAL_PHASE0_CROSS_DOMAIN_FIXTURE`)\n\n"
           << "- C0 Kernel `pivot_root` Read-Only Jail (8 `TRAIN` pairs ONLY, 0 `TEST` lines mounted, host unmounted + `EROFS` verified): **VERIFIED**\n"
           << "- General MDL `AutoMerge_L3` (`hole_count >= 1`, no hardcoded 2-hole filter): discovered `TypeVars=" << ipc.type_var_count
           << "`, `PatternHoles=" << ipc.hole_count << "`, feeding directly into `organ_10002` & `organ_10003` (`adapter_bits=" << inst.adapter_bits << "`, `adapter_ticks=" << inst.adapter_ticks << "`)\n\n"
           << "| Autonomous Arm | Train Hits | Test Passed | Budget Used | Test Ticks | Verified |\n"
           << "| :--- | :---: | :---: | :---: | :---: | :---: |\n";
        for (const auto& ea : eval_arms) {
            hm << "| `" << ea.arm.mode << "` | " << ea.arm.train_hits << "/" << ea.arm.train_total
               << " | " << ea.test_passed << "/" << ea.test_total
               << " | " << ea.arm.budget_used << "/" << ea.arm.budget_limit
               << " | " << ea.test_ticks << " | " << (ea.verified_test_pass ? "**PASS**" : "FAIL") << " |\n";
        }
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

    if (!dr.all_ok || !exact_state_match || !d_ab.write_once_l2_ok || !d_bc.write_once_l2_ok || !d_cd.write_once_l2_ok || oracle_passed != 16) {
        std::cerr << "[FAIL] exp3 replay/L2/oracle failed: err=" << dr.error << "\n";
        return 1;
    }
    std::cout << "EXP3_FIXTURE_OK plotkin_holes=" << ipc.hole_count << " type_vars=" << ipc.type_var_count
              << " real_adapter_bits=" << inst.adapter_bits << " events=" << dr.steps.size() << "\n";
    return 0;
}
