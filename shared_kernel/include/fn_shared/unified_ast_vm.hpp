#pragma once

#include "carriers_and_wide256.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fn_shared {

enum class AstOp : uint8_t {
    Lit       = 0,
    Var       = 1,
    ArrLoad   = 2,
    Alu2      = 3,
    Tuple     = 4,
    Proj      = 5,
    Let       = 6,
    Select    = 7,
    ForRange  = 8,
    WhileLoop = 9,
    CallOrgan = 10,
    AllocBuf  = 11,
    BufLoad   = 12,
    Store     = 13,
    BufLen    = 14,
};

inline bool is_memory_op(AstOp op) noexcept {
    return static_cast<uint8_t>(op) >= static_cast<uint8_t>(AstOp::AllocBuf);
}

enum class AluOp : uint8_t {
    Add    = 0,
    Sub    = 1,
    Mul    = 2,
    Div    = 3,
    Mod    = 4,
    BitAnd = 5,
    BitXor = 6,
    Shr    = 7,
    Lt     = 8,
    Le     = 9,
    Eq     = 10,
    Ne     = 11,
};

enum class MutStage : uint8_t {
    Plastic    = 0,
    Ossified   = 1,
    Superseded = 2,
};

enum class KnowledgeStatus : uint8_t {
    Verified              = 0,
    ActiveWithBoundary    = 1,
    SupersededKeepHistory = 2,
    Refuted               = 3,
    CandidateUnverified   = 4,
};

enum class CertGrade : uint8_t {
    None        = 0,
    ScopedCheck = 1,
    LeanProved  = 2,
};

enum class EvidenceLevel : uint8_t {
    UnknownUnproved           = 0,
    UnverifiedOutOfScope      = 1,
    FiniteConformanceVerified = 2,
    UniversalDomainProved     = 3,
};

inline const char* evidence_level_name(EvidenceLevel lvl) noexcept {
    switch (lvl) {
        case EvidenceLevel::UnknownUnproved: return "UnknownUnproved";
        case EvidenceLevel::UnverifiedOutOfScope: return "UnverifiedOutOfScope";
        case EvidenceLevel::FiniteConformanceVerified: return "FiniteConformanceVerified";
        case EvidenceLevel::UniversalDomainProved: return "UniversalDomainProved";
    }
    return "UnknownUnproved";
}

enum class CertSpecKind : uint8_t {
    None                              = 0,
    BoundedLoopTriangularSum_Int128   = 1,
    ClosedTriangularSum_Int128        = 2,
    ModM_GroupAdd                     = 3,
    Rot345_Tuple2_RadiusSqInvariant   = 4,
    AffinePairCompose_Tuple2_R1       = 5,
    AffinePairParametricStep_Tuple2_R1 = 6,
    TwoBodyFullStep_Tuple2_R2         = 7,
    TwoBodyPiSort_Tuple2_R2           = 8,
    TwoBodyQuotStep_Tuple2_R2         = 9,
    TwoBodyObsPipeline_R2             = 10,
    ModM_AffineParametricStep         = 11,
    ExactRat_AffineParametricStep     = 12,
};

enum class TopoKind : uint8_t {
    QuotientNode  = 0,
    TensorCompose = 1,
    BranchSplit   = 2,
    Superseded    = 3,
    PolySchema    = 4,
};

enum class LearnerOrganRole : uint8_t {
    DiagnosticFeatureExtractor = 0,
    CandidateScoringPolicy     = 1,
    SubtermGeneratorMacro      = 2,
    PruningFilter              = 3,
};

inline const char* learner_role_name(LearnerOrganRole r) noexcept {
    switch (r) {
        case LearnerOrganRole::DiagnosticFeatureExtractor: return "DiagnosticFeatureExtractor";
        case LearnerOrganRole::CandidateScoringPolicy: return "CandidateScoringPolicy";
        case LearnerOrganRole::SubtermGeneratorMacro: return "SubtermGeneratorMacro";
        case LearnerOrganRole::PruningFilter: return "PruningFilter";
    }
    return "Unknown";
}

inline const char* cert_spec_name(CertSpecKind k) noexcept {
    switch (k) {
        case CertSpecKind::None: return "None";
        case CertSpecKind::BoundedLoopTriangularSum_Int128: return "BoundedLoopTriangularSum_Int128";
        case CertSpecKind::ClosedTriangularSum_Int128: return "ClosedTriangularSum_Int128";
        case CertSpecKind::ModM_GroupAdd: return "ModM_GroupAdd";
        case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: return "Rot345_Tuple2_RadiusSqInvariant";
        case CertSpecKind::AffinePairCompose_Tuple2_R1: return "AffinePairCompose_Tuple2_R1";
        case CertSpecKind::AffinePairParametricStep_Tuple2_R1: return "AffinePairParametricStep_Tuple2_R1";
        case CertSpecKind::TwoBodyFullStep_Tuple2_R2: return "TwoBodyFullStep_Tuple2_R2";
        case CertSpecKind::TwoBodyPiSort_Tuple2_R2: return "TwoBodyPiSort_Tuple2_R2";
        case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: return "TwoBodyQuotStep_Tuple2_R2";
        case CertSpecKind::TwoBodyObsPipeline_R2: return "TwoBodyObsPipeline_R2";
        case CertSpecKind::ModM_AffineParametricStep: return "ModM_AffineParametricStep";
        case CertSpecKind::ExactRat_AffineParametricStep: return "ExactRat_AffineParametricStep";
    }
    return "Unknown";
}

inline constexpr uint8_t kPatternHoleBase = 200u;

struct AstNode {
    AstOp op{AstOp::Lit};
    uint8_t subop{0};
    CarrierTag carrier{CarrierTag::Int128};
    DslTier node_tier{DslTier::Core11};
    int8_t region{0};
    int8_t bound_slot{-1};
    uint64_t modulus{0};
    int64_t imm{0};
    std::array<int32_t, 4> ch{-1, -1, -1, -1};

    bool operator==(const AstNode& o) const noexcept = default;
};

struct AstProgram {
    uint8_t param_argc{1};
    uint8_t return_arity{1};
    DslTier dsl_tier{DslTier::Core11};
    CarrierTag default_carrier{CarrierTag::Int128};
    uint64_t default_modulus{0};
    std::vector<AstNode> nodes{};
    int32_t root{-1};

    int32_t add(const AstNode& n) {
        int32_t id = static_cast<int32_t>(nodes.size());
        nodes.push_back(n);
        return id;
    }

    bool operator==(const AstProgram& o) const noexcept = default;
};

struct RuntimeVal {
    CarrierTag carrier{CarrierTag::Int128};
    uint64_t modulus{0};
    uint8_t arity{1};
    bool is_buf{false};
    std::array<__int128, 4> lanes{};
    ExactRat rat{ExactRat::zero()};
    IntervalQ64_64 iv{IntervalQ64_64::from_i64(0)};
    std::array<ExactRat, 4> rat_lanes{ExactRat::zero(), ExactRat::zero(), ExactRat::zero(), ExactRat::zero()};
    std::array<IntervalQ64_64, 4> iv_lanes{
        IntervalQ64_64::from_i64(0), IntervalQ64_64::from_i64(0),
        IntervalQ64_64::from_i64(0), IntervalQ64_64::from_i64(0)
    };
    uint32_t buf_id{0};

    static RuntimeVal make_i128(__int128 v) {
        RuntimeVal r;
        r.carrier = CarrierTag::Int128;
        r.lanes[0] = v;
        return r;
    }

    static RuntimeVal make_mod(__int128 v, uint64_t m) {
        RuntimeVal r;
        r.carrier = CarrierTag::ModM;
        r.modulus = m;
        auto nm = ModMOps::norm(v, m);
        r.lanes[0] = nm ? static_cast<__int128>(*nm) : 0;
        return r;
    }

    static RuntimeVal make_rat(const ExactRat& q) {
        RuntimeVal r;
        r.carrier = CarrierTag::ExactRat;
        r.rat = q;
        r.rat_lanes[0] = q;
        return r;
    }

    static RuntimeVal make_iv(const IntervalQ64_64& box) {
        RuntimeVal r;
        r.carrier = CarrierTag::IntervalQ64_64;
        r.iv = box;
        r.iv_lanes[0] = box;
        return r;
    }

    static RuntimeVal make_buf(uint32_t id) {
        RuntimeVal r;
        r.is_buf = true;
        r.buf_id = id;
        r.lanes[0] = static_cast<__int128>(id);
        return r;
    }
};

struct OrganPayload {
    uint32_t id{0};
    std::string name{};
    MutStage mut_stage{MutStage::Plastic};
    KnowledgeStatus knowledge{KnowledgeStatus::CandidateUnverified};
    TopoKind topo{TopoKind::TensorCompose};
    uint32_t birth_epoch{0};
    std::vector<uint32_t> parents{};
    AstProgram ast{};
    std::string ast_sha256{};
    uint64_t page_id{0};
    uint64_t l2_start_page{0};
    uint32_t l2_page_count{0};

    bool operator==(const OrganPayload& o) const noexcept = default;
};

struct StatusEntry {
    uint32_t organ_id{0};
    MutStage mut_stage{MutStage::Plastic};
    KnowledgeStatus knowledge{KnowledgeStatus::CandidateUnverified};
    uint8_t active_flag{0};
    uint32_t updated_epoch{0};

    bool operator==(const StatusEntry& o) const noexcept = default;
};

struct RoutingEntry {
    uint32_t task_id{0};
    std::string task_name{};
    int32_t organ_id{-1};
    uint32_t updated_epoch{0};

    bool operator==(const RoutingEntry& o) const noexcept = default;
};

struct CanonicalCertBinding {
    uint32_t task_id{0};
    std::string task_spec_id{};
    std::string spec_fn_name{};
    std::string spec_sha256{};
    int64_t domain_lo{0};
    int64_t domain_hi{0};
    uint64_t resource_tick_bound{0};
    std::string semantics_sha16{};

    bool operator==(const CanonicalCertBinding& o) const noexcept = default;
};

inline std::string format_canonical_cert_domain_guard(const CanonicalCertBinding& b) {
    return "tidx=" + std::to_string(b.task_id) +
           "|spec=" + b.task_spec_id + ":" + b.spec_fn_name +
           "|spec_sha256=" + b.spec_sha256 +
           "|lo=" + std::to_string(b.domain_lo) +
           "|hi=" + std::to_string(b.domain_hi) +
           "|ticks<=" + std::to_string(b.resource_tick_bound) +
           "|sem=" + b.semantics_sha16;
}

inline bool parse_canonical_cert_domain_guard(const std::string& s, CanonicalCertBinding& out) {
    auto parse_u64 = [](const std::string& tok, uint64_t& val) -> bool {
        if (tok.empty()) return false;
        for (char c : tok) {
            if (c < '0' || c > '9') return false;
        }
        try {
            size_t idx = 0;
            val = std::stoull(tok, &idx, 10);
            return idx == tok.size();
        } catch (...) {
            return false;
        }
    };
    auto parse_i64 = [](const std::string& tok, int64_t& val) -> bool {
        if (tok.empty()) return false;
        size_t start = (tok[0] == '-') ? 1u : 0u;
        if (start >= tok.size()) return false;
        for (size_t i = start; i < tok.size(); ++i) {
            if (tok[i] < '0' || tok[i] > '9') return false;
        }
        try {
            size_t idx = 0;
            val = std::stoll(tok, &idx, 10);
            return idx == tok.size();
        } catch (...) {
            return false;
        }
    };
    auto is_lower_hex_exact = [](const std::string& tok, size_t nbytes) -> bool {
        if (tok.size() != nbytes) return false;
        for (char c : tok) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        }
        return true;
    };

    std::array<std::string, 7> parts{};
    size_t start = 0u;
    for (size_t i = 0u; i < 6u; ++i) {
        size_t sep = s.find('|', start);
        if (sep == std::string::npos) return false;
        parts[i] = s.substr(start, sep - start);
        start = sep + 1u;
    }
    if (s.find('|', start) != std::string::npos) return false;
    parts[6] = s.substr(start);

    if (parts[0].rfind("tidx=", 0) != 0) return false;
    uint64_t tidx64 = 0u;
    if (!parse_u64(parts[0].substr(5), tidx64) ||
        tidx64 > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max())) {
        return false;
    }
    out.task_id = static_cast<uint32_t>(tidx64);

    if (parts[1].rfind("spec=", 0) != 0) return false;
    std::string spec_pair = parts[1].substr(5);
    size_t colon = spec_pair.find(':');
    if (colon == std::string::npos) return false;
    out.task_spec_id = spec_pair.substr(0u, colon);
    out.spec_fn_name = spec_pair.substr(colon + 1u);
    if (out.task_spec_id.empty() || out.spec_fn_name.empty()) return false;
    if (out.spec_fn_name.find(':') != std::string::npos) return false;

    if (parts[2].rfind("spec_sha256=", 0) != 0) return false;
    out.spec_sha256 = parts[2].substr(12);
    if (!is_lower_hex_exact(out.spec_sha256, 64u)) return false;

    if (parts[3].rfind("lo=", 0) != 0) return false;
    if (!parse_i64(parts[3].substr(3), out.domain_lo)) return false;

    if (parts[4].rfind("hi=", 0) != 0) return false;
    if (!parse_i64(parts[4].substr(3), out.domain_hi)) return false;
    if (out.domain_lo > out.domain_hi) return false;

    if (parts[5].rfind("ticks<=", 0) != 0) return false;
    if (!parse_u64(parts[5].substr(7), out.resource_tick_bound) || out.resource_tick_bound == 0u) return false;

    if (parts[6].rfind("sem=", 0) != 0) return false;
    out.semantics_sha16 = parts[6].substr(4);
    if (!is_lower_hex_exact(out.semantics_sha16, 16u)) return false;
    return true;
}

struct LineageEdge {
    uint32_t seq_no{0};
    std::string event_id{};
    int32_t parent_organ_id{-1};
    int32_t child_organ_id{0};
    std::string relation{"born"};
    uint32_t epoch{0};

    bool operator==(const LineageEdge& o) const noexcept = default;
};

struct LearnedLaw {
    uint32_t id{0};
    std::string name{};
    bool active{true};
    uint8_t num_holes{0};
    std::string origin{};
    std::string lean_theorem{};
    AstProgram guard_ast{};
    AstProgram pattern_ast{};
    AstProgram replacement_ast{};

    bool operator==(const LearnedLaw& o) const noexcept = default;
};

struct AlgebraRecord {
    uint32_t id{0};
    std::string name{};
    std::string carrier_name{};
    uint64_t modulus{0};
    std::vector<std::string> axioms{};
    bool verified_in_lean{false};
    std::string lean_theorem{};
    std::vector<uint32_t> source_organs{};

    bool operator==(const AlgebraRecord& o) const noexcept = default;
};

struct QuotientRecord {
    uint32_t id{0};
    std::string name{};
    std::string projection_desc{};
    std::string induced_dynamics_desc{};
    std::string observable_desc{};
    bool non_trivial{true};
    bool surjective{true};
    std::vector<std::string> cert_labels{};
    uint32_t bound_organ_id{0};
    uint32_t full_dynamics_organ_id{0};
    uint32_t projection_organ_id{0};
    uint32_t quotient_dynamics_organ_id{0};
    std::string lean_theorem{};

    bool operator==(const QuotientRecord& o) const noexcept = default;
};

struct FourCertRecord {
    uint32_t organ_id{0};
    std::string target_ast_sha256{};
    CertGrade semantic{CertGrade::None};
    CertGrade safety{CertGrade::None};
    CertGrade termination{CertGrade::None};
    CertGrade resource{CertGrade::None};
    std::string lean_theorem{};
    uint64_t max_nodes_checked{0};
    uint64_t max_ticks_bound{0};
    std::vector<std::string> multiset_tags{};
    CertSpecKind spec_kind{CertSpecKind::None};
    std::string domain_guard{"none"};
    std::string cert_id{};
    EvidenceLevel evidence_level{EvidenceLevel::UnknownUnproved};
    uint32_t issued_epoch{0};
    bool lean_verified{false};
    bool cpp_diff_verified{false};
    std::string referee_receipt_sha256{};

    bool operator==(const FourCertRecord& o) const noexcept = default;
};

struct ProvenanceRecord {
    uint32_t seq_no{0};
    std::string artifact_kind{};
    uint32_t artifact_id{0};
    std::string origin{};
    std::string evidence_sha256{};
    std::string source_event_id{};
    std::vector<uint32_t> parent_artifact_ids{};

    bool operator==(const ProvenanceRecord& o) const noexcept = default;
};

struct CounterexampleRecord {
    uint32_t id{0};
    uint32_t law_or_organ_id{0};
    std::string description{};
    std::vector<int64_t> witness_inputs{};
    std::string expected_str{};
    std::string observed_str{};
    bool resolved{false};

    bool operator==(const CounterexampleRecord& o) const noexcept = default;
};

struct RngStateRecord {
    uint64_t seed{0};
    uint64_t s0{0};
    uint64_t s1{0};
    uint64_t draws{0};

    bool operator==(const RngStateRecord& o) const noexcept = default;
};

struct SearchStateRecord {
    uint32_t frontier_size{0};
    uint32_t hypotheses_tested{0};
    uint32_t active_max_nodes{26};
    uint32_t active_lambda{32};
    std::vector<std::string> frontier_items{};

    bool operator==(const SearchStateRecord& o) const noexcept = default;
};

struct LearnerOrgan {
    uint32_t id{0};
    std::string label{};
    LearnerOrganRole role{LearnerOrganRole::DiagnosticFeatureExtractor};
    AstProgram ast{};
    KnowledgeStatus knowledge{KnowledgeStatus::Verified};
    uint32_t birth_epoch{0};
    std::string birth_event_id{};
    std::string ast_sha256{};

    bool operator==(const LearnerOrgan& o) const noexcept = default;
};

struct LearnerTopologyEdge {
    uint32_t from_organ_id{0};
    uint32_t to_organ_id{0};
    std::string channel{"feature_to_score"};

    bool operator==(const LearnerTopologyEdge& o) const noexcept = default;
};

struct LearnerMechanismState {
    bool innate_free_enumerator{true};
    bool innate_four_carrier_vm{true};
    bool innate_lean_verifier_gate{true};
    bool innate_anti_unifier{true};

    std::vector<LearnerOrgan> learner_organs{};
    std::vector<LearnerTopologyEdge> topology_edges{};

    uint64_t splitmix64_seed{0x9E3779B97F4A7C15ULL};
    uint64_t splitmix64_state{0x9E3779B97F4A7C15ULL};
    uint32_t enumerator_cursor{0};
    uint64_t evaluated_candidates{0};
    std::vector<std::string> explored_hashes{};
    std::vector<std::string> pending_hashes{};

    uint8_t stage_id{0};
    bool bottleneck_guidance_enabled{false};
    std::array<uint16_t, 15> op_prior_weights{10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 5, 5, 5};
    uint64_t mdl_bits_budget{0};
    std::string active_policy{"phase0_frozen"};

    uint64_t active_organ_count() const noexcept {
        uint64_t c = 0;
        for (const auto& lo : learner_organs) {
            if (lo.knowledge == KnowledgeStatus::Verified) ++c;
        }
        return c;
    }

    uint64_t topology_signature() const noexcept {
        return static_cast<uint64_t>(stage_id) |
               (bottleneck_guidance_enabled ? 16ULL : 0ULL) |
               (learner_organs.size() << 8) |
               (topology_edges.size() << 20);
    }

    bool operator==(const LearnerMechanismState& o) const noexcept = default;
};

struct BudgetLedgerEntry {
    uint32_t seq_no{0};
    std::string event_id{};
    uint32_t epoch{0};
    std::string stage_name{};
    uint64_t candidates_evaluated{0};
    uint64_t vm_ticks_spent{0};
    uint32_t lean_checks_run{0};
    uint64_t mdl_active_before{0};
    uint64_t mdl_active_after{0};

    bool operator==(const BudgetLedgerEntry& o) const noexcept = default;
};

struct NegativeTransferEntry {
    std::string event_id{};
    uint32_t epoch{0};
    std::string candidate_id{};
    std::string probe_id{};
    int64_t expected_value{0};
    int64_t observed_value{0};
    uint64_t ticks_before{0};
    uint64_t ticks_after{0};
    std::string action_taken{};

    bool operator==(const NegativeTransferEntry& o) const noexcept = default;
};

struct CrossDomainMergeRecord {
    uint32_t parent_schema_id{0};
    uint32_t parent_a_id{0};
    uint32_t parent_b_id{0};
    std::string unified_ast_sha256{};
    uint32_t num_holes{0};
    uint32_t type_var_count{0};
    std::string lean_theorem{};

    bool operator==(const CrossDomainMergeRecord& o) const noexcept = default;
};

struct TransferBindingRecord {
    uint32_t schema_id{0};
    uint32_t target_organ_id{0};
    std::string target_carrier{};
    uint64_t target_modulus{0};
    uint64_t adapter_bits{0};
    uint64_t adapter_ticks{0};
    std::string mode_name{};
    bool verified{false};

    bool operator==(const TransferBindingRecord& o) const noexcept = default;
};

struct SystemState {
    uint32_t schema_version{4};
    DslTier dsl_tier{DslTier::Core11};
    uint32_t epoch{0};
    std::string stage_name{"S00_initial"};
    std::string constitution_sha256{};

    std::vector<OrganPayload> organs{};
    std::vector<StatusEntry> status_index{};
    std::vector<RoutingEntry> routing_table{};
    std::vector<LineageEdge> lineage{};
    std::vector<LearnedLaw> laws{};
    std::vector<AlgebraRecord> algebras{};
    std::vector<QuotientRecord> quotients{};
    std::vector<FourCertRecord> certs{};
    std::vector<CounterexampleRecord> counterexamples{};
    std::vector<ProvenanceRecord> provenance{};

    RngStateRecord rng_state{};
    SearchStateRecord search_state{};
    LearnerMechanismState learner_state{};
    std::vector<BudgetLedgerEntry> budget_ledger{};
    std::vector<NegativeTransferEntry> negative_transfers{};

    std::vector<CrossDomainMergeRecord> cross_domain_merges{};
    std::vector<TransferBindingRecord> transfer_bindings{};

    bool operator==(const SystemState& o) const noexcept = default;
};

inline void hash_ast_program(Sha256& h, const AstProgram& p) noexcept {
    h.update_u8(p.param_argc);
    h.update_u8(p.return_arity);
    h.update_u8(static_cast<uint8_t>(p.dsl_tier));
    h.update_u8(static_cast<uint8_t>(p.default_carrier));
    h.update_u64(p.default_modulus);
    h.update_i64(p.root);
    h.update_u32(static_cast<uint32_t>(p.nodes.size()));
    for (const auto& n : p.nodes) {
        h.update_u8(static_cast<uint8_t>(n.op));
        h.update_u8(n.subop);
        h.update_u8(static_cast<uint8_t>(n.carrier));
        h.update_u8(static_cast<uint8_t>(n.node_tier));
        h.update_u8(static_cast<uint8_t>(n.region));
        h.update_u8(static_cast<uint8_t>(n.bound_slot));
        h.update_u64(n.modulus);
        h.update_i64(n.imm);
        for (int i = 0; i < 4; ++i) h.update_i64(n.ch[static_cast<size_t>(i)]);
    }
}

inline std::string canonical_ast_sha256(const AstProgram& p) {
    Sha256 h;
    h.update("FN_AST_CANON_V4");
    hash_ast_program(h, p);
    return h.digest_hex();
}

inline std::string compute_state_canonical_sha256(const SystemState& s) {
    Sha256 h;
    h.update("FN_STATE_CANON_V4");
    h.update_u32(s.schema_version);
    h.update_u8(static_cast<uint8_t>(s.dsl_tier));
    h.update_u32(s.epoch);
    h.update_u32(static_cast<uint32_t>(s.stage_name.size()));
    h.update(s.stage_name);
    h.update(s.constitution_sha256);

    h.update_u32(static_cast<uint32_t>(s.organs.size()));
    for (const auto& o : s.organs) {
        h.update_u32(o.id);
        h.update_u32(static_cast<uint32_t>(o.name.size()));
        h.update(o.name);
        h.update_u8(static_cast<uint8_t>(o.mut_stage));
        h.update_u8(static_cast<uint8_t>(o.knowledge));
        h.update_u8(static_cast<uint8_t>(o.topo));
        h.update_u32(o.birth_epoch);
        h.update_u32(static_cast<uint32_t>(o.parents.size()));
        for (uint32_t pid : o.parents) h.update_u32(pid);
        hash_ast_program(h, o.ast);
        h.update(o.ast_sha256);
        h.update_u64(o.page_id);
        h.update_u64(o.l2_start_page);
        h.update_u32(o.l2_page_count);
    }

    h.update_u32(static_cast<uint32_t>(s.status_index.size()));
    for (const auto& se : s.status_index) {
        h.update_u32(se.organ_id);
        h.update_u8(static_cast<uint8_t>(se.mut_stage));
        h.update_u8(static_cast<uint8_t>(se.knowledge));
        h.update_u8(se.active_flag);
        h.update_u32(se.updated_epoch);
    }

    h.update_u32(static_cast<uint32_t>(s.routing_table.size()));
    for (const auto& re : s.routing_table) {
        h.update_u32(re.task_id);
        h.update_u32(static_cast<uint32_t>(re.task_name.size()));
        h.update(re.task_name);
        h.update_i64(re.organ_id);
        h.update_u32(re.updated_epoch);
    }

    h.update_u32(static_cast<uint32_t>(s.lineage.size()));
    for (const auto& le : s.lineage) {
        h.update_u32(le.seq_no);
        h.update(le.event_id);
        h.update_i64(le.parent_organ_id);
        h.update_i64(le.child_organ_id);
        h.update(le.relation);
        h.update_u32(le.epoch);
    }

    h.update_u32(static_cast<uint32_t>(s.laws.size()));
    for (const auto& l : s.laws) {
        h.update_u32(l.id);
        h.update_u32(static_cast<uint32_t>(l.name.size()));
        h.update(l.name);
        h.update_u8(l.active ? 1u : 0u);
        h.update_u8(l.num_holes);
        h.update(l.origin);
        h.update(l.lean_theorem);
        hash_ast_program(h, l.guard_ast);
        hash_ast_program(h, l.pattern_ast);
        hash_ast_program(h, l.replacement_ast);
    }

    h.update_u32(static_cast<uint32_t>(s.algebras.size()));
    for (const auto& a : s.algebras) {
        h.update_u32(a.id);
        h.update_u32(static_cast<uint32_t>(a.name.size())); h.update(a.name);
        h.update_u32(static_cast<uint32_t>(a.carrier_name.size())); h.update(a.carrier_name);
        h.update_u64(a.modulus);
        h.update_u32(static_cast<uint32_t>(a.axioms.size()));
        for (const auto& ax : a.axioms) { h.update_u32(static_cast<uint32_t>(ax.size())); h.update(ax); }
        h.update_u8(a.verified_in_lean ? 1u : 0u);
        h.update(a.lean_theorem);
        h.update_u32(static_cast<uint32_t>(a.source_organs.size()));
        for (uint32_t x : a.source_organs) h.update_u32(x);
    }

    h.update_u32(static_cast<uint32_t>(s.quotients.size()));
    for (const auto& q : s.quotients) {
        h.update_u32(q.id);
        h.update_u32(static_cast<uint32_t>(q.name.size())); h.update(q.name);
        h.update_u32(static_cast<uint32_t>(q.projection_desc.size())); h.update(q.projection_desc);
        h.update_u32(static_cast<uint32_t>(q.induced_dynamics_desc.size())); h.update(q.induced_dynamics_desc);
        h.update_u32(static_cast<uint32_t>(q.observable_desc.size())); h.update(q.observable_desc);
        h.update_u8(q.non_trivial ? 1u : 0u);
        h.update_u8(q.surjective ? 1u : 0u);
        h.update_u32(static_cast<uint32_t>(q.cert_labels.size()));
        for (const auto& lbl : q.cert_labels) { h.update_u32(static_cast<uint32_t>(lbl.size())); h.update(lbl); }
        h.update_u32(q.bound_organ_id);
        h.update_u32(q.full_dynamics_organ_id);
        h.update_u32(q.projection_organ_id);
        h.update_u32(q.quotient_dynamics_organ_id);
        h.update(q.lean_theorem);
    }

    h.update_u32(static_cast<uint32_t>(s.certs.size()));
    for (const auto& c : s.certs) {
        h.update_u32(c.organ_id);
        h.update(c.target_ast_sha256);
        h.update_u8(static_cast<uint8_t>(c.semantic));
        h.update_u8(static_cast<uint8_t>(c.safety));
        h.update_u8(static_cast<uint8_t>(c.termination));
        h.update_u8(static_cast<uint8_t>(c.resource));
        h.update(c.lean_theorem);
        h.update_u64(c.max_nodes_checked);
        h.update_u64(c.max_ticks_bound);
        h.update_u32(static_cast<uint32_t>(c.multiset_tags.size()));
        for (const auto& t : c.multiset_tags) { h.update_u32(static_cast<uint32_t>(t.size())); h.update(t); }
        h.update_u8(static_cast<uint8_t>(c.spec_kind));
        h.update(c.domain_guard);
        h.update(c.cert_id);
        h.update_u8(static_cast<uint8_t>(c.evidence_level));
        h.update_u32(c.issued_epoch);
        h.update_u8(c.lean_verified ? 1u : 0u);
        h.update_u8(c.cpp_diff_verified ? 1u : 0u);
        h.update(c.referee_receipt_sha256);
    }

    h.update_u32(static_cast<uint32_t>(s.counterexamples.size()));
    for (const auto& ce : s.counterexamples) {
        h.update_u32(ce.id);
        h.update_u32(ce.law_or_organ_id);
        h.update_u32(static_cast<uint32_t>(ce.description.size())); h.update(ce.description);
        h.update_u32(static_cast<uint32_t>(ce.witness_inputs.size()));
        for (int64_t x : ce.witness_inputs) h.update_i64(x);
        h.update(ce.expected_str);
        h.update(ce.observed_str);
        h.update_u8(ce.resolved ? 1u : 0u);
    }

    h.update_u32(static_cast<uint32_t>(s.provenance.size()));
    for (const auto& pr : s.provenance) {
        h.update_u32(pr.seq_no);
        h.update(pr.artifact_kind);
        h.update_u32(pr.artifact_id);
        h.update(pr.origin);
        h.update(pr.evidence_sha256);
        h.update(pr.source_event_id);
        h.update_u32(static_cast<uint32_t>(pr.parent_artifact_ids.size()));
        for (uint32_t pa : pr.parent_artifact_ids) h.update_u32(pa);
    }

    h.update_u64(s.rng_state.seed);
    h.update_u64(s.rng_state.s0);
    h.update_u64(s.rng_state.s1);
    h.update_u64(s.rng_state.draws);

    h.update_u32(s.search_state.frontier_size);
    h.update_u32(s.search_state.hypotheses_tested);
    h.update_u32(s.search_state.active_max_nodes);
    h.update_u32(s.search_state.active_lambda);
    h.update_u32(static_cast<uint32_t>(s.search_state.frontier_items.size()));
    for (const auto& f : s.search_state.frontier_items) {
        h.update_u32(static_cast<uint32_t>(f.size())); h.update(f);
    }

    {
        const auto& lr = s.learner_state;
        h.update_u8(lr.innate_free_enumerator ? 1u : 0u);
        h.update_u8(lr.innate_four_carrier_vm ? 1u : 0u);
        h.update_u8(lr.innate_lean_verifier_gate ? 1u : 0u);
        h.update_u8(lr.innate_anti_unifier ? 1u : 0u);
        h.update_u32(static_cast<uint32_t>(lr.learner_organs.size()));
        for (const auto& lo : lr.learner_organs) {
            h.update_u32(lo.id);
            h.update(lo.label);
            h.update_u8(static_cast<uint8_t>(lo.role));
            hash_ast_program(h, lo.ast);
            h.update_u8(static_cast<uint8_t>(lo.knowledge));
            h.update_u32(lo.birth_epoch);
            h.update(lo.birth_event_id);
            h.update(lo.ast_sha256);
        }
        h.update_u32(static_cast<uint32_t>(lr.topology_edges.size()));
        for (const auto& te : lr.topology_edges) {
            h.update_u32(te.from_organ_id);
            h.update_u32(te.to_organ_id);
            h.update(te.channel);
        }
        h.update_u64(lr.splitmix64_seed);
        h.update_u64(lr.splitmix64_state);
        h.update_u32(lr.enumerator_cursor);
        h.update_u64(lr.evaluated_candidates);
        h.update_u32(static_cast<uint32_t>(lr.explored_hashes.size()));
        for (const auto& eh : lr.explored_hashes) h.update(eh);
        h.update_u32(static_cast<uint32_t>(lr.pending_hashes.size()));
        for (const auto& ph : lr.pending_hashes) h.update(ph);
        h.update_u8(lr.stage_id);
        h.update_u8(lr.bottleneck_guidance_enabled ? 1u : 0u);
        for (uint16_t wt : lr.op_prior_weights) h.update_u32(wt);
        h.update_u64(lr.mdl_bits_budget);
        h.update(lr.active_policy);
    }

    h.update_u32(static_cast<uint32_t>(s.budget_ledger.size()));
    for (const auto& bl : s.budget_ledger) {
        h.update_u32(bl.seq_no);
        h.update(bl.event_id);
        h.update_u32(bl.epoch);
        h.update(bl.stage_name);
        h.update_u64(bl.candidates_evaluated);
        h.update_u64(bl.vm_ticks_spent);
        h.update_u32(bl.lean_checks_run);
        h.update_u64(bl.mdl_active_before);
        h.update_u64(bl.mdl_active_after);
    }

    h.update_u32(static_cast<uint32_t>(s.negative_transfers.size()));
    for (const auto& nt : s.negative_transfers) {
        h.update(nt.event_id);
        h.update_u32(nt.epoch);
        h.update(nt.candidate_id);
        h.update(nt.probe_id);
        h.update_i64(nt.expected_value);
        h.update_i64(nt.observed_value);
        h.update_u64(nt.ticks_before);
        h.update_u64(nt.ticks_after);
        h.update(nt.action_taken);
    }

    h.update_u32(static_cast<uint32_t>(s.cross_domain_merges.size()));
    for (const auto& m : s.cross_domain_merges) {
        h.update_u32(m.parent_schema_id);
        h.update_u32(m.parent_a_id);
        h.update_u32(m.parent_b_id);
        h.update(m.unified_ast_sha256);
        h.update_u32(m.num_holes);
        h.update_u32(m.type_var_count);
        h.update(m.lean_theorem);
    }

    h.update_u32(static_cast<uint32_t>(s.transfer_bindings.size()));
    for (const auto& tb : s.transfer_bindings) {
        h.update_u32(tb.schema_id);
        h.update_u32(tb.target_organ_id);
        h.update(tb.target_carrier);
        h.update_u64(tb.target_modulus);
        h.update_u64(tb.adapter_bits);
        h.update_u64(tb.adapter_ticks);
        h.update(tb.mode_name);
        h.update_u8(tb.verified ? 1u : 0u);
    }
    return h.digest_hex();
}

// ============================================================================
// Unified 4-Carrier + Memory AST Virtual Machine
// ============================================================================
struct VmExecOptions {
    uint64_t fuel{50000000u};
    size_t   max_buf_elems{1048576u};
    size_t   max_total_buf_elems{4194304u};
};

struct VmExecResult {
    ExecStatus status{ExecStatus::Ok};
    RuntimeVal val{};
    uint64_t ticks{0};
    std::vector<std::vector<__int128>> memory_buffers{};
};

namespace vm_detail {

struct EvalCtx {
    const AstProgram& prog;
    const std::vector<RuntimeVal>& params;
    const std::vector<__int128>& arr;
    const std::vector<OrganPayload>& organs;
    const VmExecOptions& opts;
    std::array<RuntimeVal, 16> slots{};
    std::vector<std::vector<__int128>> buffers{};
    size_t total_buf_elems{0};
    uint64_t ticks{0};
    uint32_t depth{0};
};

inline ExecStatus eval_alu2(
    AluOp op, CarrierTag car, uint64_t mod_m,
    const RuntimeVal& a, const RuntimeVal& b, RuntimeVal& out) {
    if (car == CarrierTag::Int128) {
        __int128 av = a.lanes[0];
        __int128 bv = b.lanes[0];
        switch (op) {
            case AluOp::Add: {
                auto s = checked_add_i128(av, bv);
                if (!s) return ExecStatus::TrapOverflow;
                out = RuntimeVal::make_i128(*s);
                return ExecStatus::Ok;
            }
            case AluOp::Sub: {
                auto s = checked_sub_i128(av, bv);
                if (!s) return ExecStatus::TrapOverflow;
                out = RuntimeVal::make_i128(*s);
                return ExecStatus::Ok;
            }
            case AluOp::Mul: {
                auto s = checked_mul_i128(av, bv);
                if (!s) return ExecStatus::TrapOverflow;
                out = RuntimeVal::make_i128(*s);
                return ExecStatus::Ok;
            }
            case AluOp::Div: {
                auto s = checked_ediv_i128(av, bv);
                if (!s) return ExecStatus::TrapOverflow;
                out = RuntimeVal::make_i128(*s);
                return ExecStatus::Ok;
            }
            case AluOp::Mod: {
                auto s = checked_emod_i128(av, bv);
                if (!s) return ExecStatus::TrapOverflow;
                out = RuntimeVal::make_i128(*s);
                return ExecStatus::Ok;
            }
            case AluOp::BitAnd:
                out = RuntimeVal::make_i128(static_cast<__int128>(
                    static_cast<unsigned __int128>(av) & static_cast<unsigned __int128>(bv)));
                return ExecStatus::Ok;
            case AluOp::BitXor:
                out = RuntimeVal::make_i128(static_cast<__int128>(
                    static_cast<unsigned __int128>(av) ^ static_cast<unsigned __int128>(bv)));
                return ExecStatus::Ok;
            case AluOp::Shr:
                out = RuntimeVal::make_i128(floor_shr_i128(av, bv));
                return ExecStatus::Ok;
            case AluOp::Lt: out = RuntimeVal::make_i128(av < bv ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Le: out = RuntimeVal::make_i128(av <= bv ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Eq: out = RuntimeVal::make_i128(av == bv ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Ne: out = RuntimeVal::make_i128(av != bv ? 1 : 0); return ExecStatus::Ok;
        }
        return ExecStatus::TrapInvalid;
    }

    if (car == CarrierTag::ModM) {
        if (mod_m == 0u) return ExecStatus::TrapInvalidModulus;
        auto na = ModMOps::norm(a.lanes[0], mod_m);
        auto nb = ModMOps::norm(b.lanes[0], mod_m);
        if (!na || !nb) return ExecStatus::TrapInvalidModulus;
        switch (op) {
            case AluOp::Add: out = RuntimeVal::make_mod(*ModMOps::add(*na, *nb, mod_m), mod_m); return ExecStatus::Ok;
            case AluOp::Sub: out = RuntimeVal::make_mod(*ModMOps::sub(*na, *nb, mod_m), mod_m); return ExecStatus::Ok;
            case AluOp::Mul: out = RuntimeVal::make_mod(*ModMOps::mul(*na, *nb, mod_m), mod_m); return ExecStatus::Ok;
            case AluOp::Div: {
                ExecStatus dst = ExecStatus::Ok;
                auto q = ModMOps::div(*na, *nb, mod_m, dst);
                if (!q) return dst;
                out = RuntimeVal::make_mod(*q, mod_m);
                return ExecStatus::Ok;
            }
            case AluOp::Eq: out = RuntimeVal::make_i128(*na == *nb ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Ne: out = RuntimeVal::make_i128(*na != *nb ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Lt: out = RuntimeVal::make_i128(*na < *nb ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Le: out = RuntimeVal::make_i128(*na <= *nb ? 1 : 0); return ExecStatus::Ok;
            default: return ExecStatus::TrapInvalid;
        }
    }

    if (car == CarrierTag::ExactRat) {
        ExactRat ra = (a.carrier == CarrierTag::ExactRat) ? a.rat : ExactRat::from_i128(a.lanes[0], 1);
        ExactRat rb = (b.carrier == CarrierTag::ExactRat) ? b.rat : ExactRat::from_i128(b.lanes[0], 1);
        switch (op) {
            case AluOp::Add: out = RuntimeVal::make_rat(ExactRat::add(ra, rb)); return ExecStatus::Ok;
            case AluOp::Sub: out = RuntimeVal::make_rat(ExactRat::sub(ra, rb)); return ExecStatus::Ok;
            case AluOp::Mul: out = RuntimeVal::make_rat(ExactRat::mul(ra, rb)); return ExecStatus::Ok;
            case AluOp::Div: {
                auto q = ExactRat::div(ra, rb);
                if (!q) return ExecStatus::TrapDivZero;
                out = RuntimeVal::make_rat(*q);
                return ExecStatus::Ok;
            }
            case AluOp::Lt: out = RuntimeVal::make_i128(ExactRat::cmp(ra, rb) < 0 ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Le: out = RuntimeVal::make_i128(ExactRat::cmp(ra, rb) <= 0 ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Eq: out = RuntimeVal::make_i128(ExactRat::cmp(ra, rb) == 0 ? 1 : 0); return ExecStatus::Ok;
            case AluOp::Ne: out = RuntimeVal::make_i128(ExactRat::cmp(ra, rb) != 0 ? 1 : 0); return ExecStatus::Ok;
            default: return ExecStatus::TrapInvalid;
        }
    }

    if (car == CarrierTag::IntervalQ64_64) {
        auto to_iv = [&](const RuntimeVal& x, IntervalQ64_64& dst) -> bool {
            if (x.carrier == CarrierTag::IntervalQ64_64) { dst = x.iv; return true; }
            dst = IntervalQ64_64::from_i128_exact(x.lanes[0]);
            return dst.status == IntervalStatus::Valid;
        };
        IntervalQ64_64 ia{}, ib{};
        if (!to_iv(a, ia) || !to_iv(b, ib)) return ExecStatus::TrapPrecisionExhausted;
        auto check_iv = [](const IntervalQ64_64& r) -> ExecStatus {
            if (r.status == IntervalStatus::Valid) return ExecStatus::Ok;
            if (r.status == IntervalStatus::TrapDivZero) return ExecStatus::TrapDivZero;
            return ExecStatus::TrapPrecisionExhausted;
        };
        switch (op) {
            case AluOp::Add: {
                IntervalQ64_64 r = IntervalQ64_64::add_outward(ia, ib);
                ExecStatus st = check_iv(r);
                if (st != ExecStatus::Ok) return st;
                out = RuntimeVal::make_iv(r);
                return ExecStatus::Ok;
            }
            case AluOp::Sub: {
                IntervalQ64_64 r = IntervalQ64_64::sub_outward(ia, ib);
                ExecStatus st = check_iv(r);
                if (st != ExecStatus::Ok) return st;
                out = RuntimeVal::make_iv(r);
                return ExecStatus::Ok;
            }
            case AluOp::Mul: {
                IntervalQ64_64 r = IntervalQ64_64::mul_wide256_outward(ia, ib);
                ExecStatus st = check_iv(r);
                if (st != ExecStatus::Ok) return st;
                out = RuntimeVal::make_iv(r);
                return ExecStatus::Ok;
            }
            case AluOp::Div: {
                IntervalQ64_64 r = IntervalQ64_64::div_outward(ia, ib);
                ExecStatus st = check_iv(r);
                if (st != ExecStatus::Ok) return st;
                out = RuntimeVal::make_iv(r);
                return ExecStatus::Ok;
            }
            case AluOp::Lt: {
                auto c = IntervalQ64_64::cmp_lt(ia, ib);
                out = RuntimeVal::make_i128(c == IntervalCmpOutcome::DefinitelyTrue ? 1 : (c == IntervalCmpOutcome::DefinitelyFalse ? 0 : 2));
                return ExecStatus::Ok;
            }
            case AluOp::Le: {
                auto c = IntervalQ64_64::cmp_le(ia, ib);
                out = RuntimeVal::make_i128(c == IntervalCmpOutcome::DefinitelyTrue ? 1 : (c == IntervalCmpOutcome::DefinitelyFalse ? 0 : 2));
                return ExecStatus::Ok;
            }
            case AluOp::Eq: {
                auto c = IntervalQ64_64::cmp_eq(ia, ib);
                out = RuntimeVal::make_i128(c == IntervalCmpOutcome::DefinitelyTrue ? 1 : (c == IntervalCmpOutcome::DefinitelyFalse ? 0 : 2));
                return ExecStatus::Ok;
            }
            case AluOp::Ne: {
                auto c = IntervalQ64_64::cmp_ne(ia, ib);
                out = RuntimeVal::make_i128(c == IntervalCmpOutcome::DefinitelyTrue ? 1 : (c == IntervalCmpOutcome::DefinitelyFalse ? 0 : 2));
                return ExecStatus::Ok;
            }
            default: return ExecStatus::TrapInvalid;
        }
    }

    return ExecStatus::TrapInvalid;
}

inline ExecStatus eval_node(EvalCtx& ctx, int32_t nid, RuntimeVal& out) {
    if (nid < 0 || static_cast<size_t>(nid) >= ctx.prog.nodes.size()) return ExecStatus::TrapInvalid;
    if (++ctx.ticks > ctx.opts.fuel) return ExecStatus::TrapFuel;
    const AstNode& n = ctx.prog.nodes[static_cast<size_t>(nid)];

    if (is_memory_op(n.op) && ctx.prog.dsl_tier == DslTier::Core11) {
        return ExecStatus::TrapTierViolation;
    }

    CarrierTag eff_car = n.carrier;
    uint64_t eff_mod = (n.modulus != 0) ? n.modulus : ctx.prog.default_modulus;

    switch (n.op) {
        case AstOp::Lit: {
            if (eff_car == CarrierTag::ModM) {
                if (eff_mod == 0u) return ExecStatus::TrapInvalidModulus;
                out = RuntimeVal::make_mod(n.imm, eff_mod);
                return ExecStatus::Ok;
            }
            if (eff_car == CarrierTag::ExactRat) {
                out = RuntimeVal::make_rat(ExactRat::from_i128(n.imm, 1));
                return ExecStatus::Ok;
            }
            if (eff_car == CarrierTag::IntervalQ64_64) {
                out = RuntimeVal::make_iv(IntervalQ64_64::from_i64(n.imm));
                return ExecStatus::Ok;
            }
            out = RuntimeVal::make_i128(n.imm);
            return ExecStatus::Ok;
        }
        case AstOp::Var: {
            uint8_t idx = n.subop;
            if (idx < ctx.params.size()) out = ctx.params[idx];
            else if (idx < 16u) out = ctx.slots[idx];
            else return ExecStatus::TrapInvalid;
            return ExecStatus::Ok;
        }
        case AstOp::ArrLoad: {
            RuntimeVal iv{};
            ExecStatus st = eval_node(ctx, n.ch[0], iv);
            if (st != ExecStatus::Ok) return st;
            __int128 idx = iv.lanes[0];
            __int128 v = (idx >= 0 && static_cast<size_t>(idx) < ctx.arr.size())
                ? ctx.arr[static_cast<size_t>(idx)]
                : __int128{0};
            out = RuntimeVal::make_i128(v);
            return ExecStatus::Ok;
        }
        case AstOp::Alu2: {
            RuntimeVal a{}, b{};
            ExecStatus st = eval_node(ctx, n.ch[0], a);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[1], b);
            if (st != ExecStatus::Ok) return st;
            return eval_alu2(static_cast<AluOp>(n.subop), eff_car, eff_mod, a, b, out);
        }
        case AstOp::Tuple: {
            uint8_t ar = n.subop;
            if (ar < 1u || ar > 4u) return ExecStatus::TrapInvalid;
            RuntimeVal tup{};
            tup.arity = ar;
            tup.carrier = eff_car;
            tup.modulus = eff_mod;
            for (uint8_t k = 0; k < ar; ++k) {
                RuntimeVal sub{};
                ExecStatus st = eval_node(ctx, n.ch[k], sub);
                if (st != ExecStatus::Ok) return st;
                tup.lanes[k] = sub.lanes[0];
                tup.rat_lanes[k] = (sub.carrier == CarrierTag::ExactRat) ? sub.rat : ExactRat::from_i128(sub.lanes[0], 1);
                tup.iv_lanes[k] = (sub.carrier == CarrierTag::IntervalQ64_64) ? sub.iv : IntervalQ64_64::from_i128_exact(sub.lanes[0]);
            }
            tup.rat = tup.rat_lanes[0];
            tup.iv = tup.iv_lanes[0];
            out = tup;
            return ExecStatus::Ok;
        }
        case AstOp::Proj: {
            RuntimeVal t{};
            ExecStatus st = eval_node(ctx, n.ch[0], t);
            if (st != ExecStatus::Ok) return st;
            if (n.subop >= t.arity) return ExecStatus::TrapInvalid;
            if (t.carrier == CarrierTag::ExactRat) {
                out = RuntimeVal::make_rat(t.rat_lanes[n.subop]);
            } else if (t.carrier == CarrierTag::IntervalQ64_64) {
                out = RuntimeVal::make_iv(t.iv_lanes[n.subop]);
            } else if (t.carrier == CarrierTag::ModM) {
                out = RuntimeVal::make_mod(t.lanes[n.subop], t.modulus);
            } else {
                out = RuntimeVal::make_i128(t.lanes[n.subop]);
            }
            return ExecStatus::Ok;
        }
        case AstOp::Let: {
            uint8_t slot = n.subop;
            if (slot >= 16u) return ExecStatus::TrapInvalid;
            RuntimeVal bound{};
            ExecStatus st = eval_node(ctx, n.ch[0], bound);
            if (st != ExecStatus::Ok) return st;
            RuntimeVal saved = ctx.slots[slot];
            ctx.slots[slot] = bound;
            st = eval_node(ctx, n.ch[1], out);
            ctx.slots[slot] = saved;
            return st;
        }
        case AstOp::Select: {
            RuntimeVal c{};
            ExecStatus st = eval_node(ctx, n.ch[0], c);
            if (st != ExecStatus::Ok) return st;
            const AstNode& cn = ctx.prog.nodes[static_cast<size_t>(n.ch[0])];
            if (cn.carrier == CarrierTag::IntervalQ64_64 && c.lanes[0] == 2) {
                RuntimeVal tv{}, fv{};
                st = eval_node(ctx, n.ch[1], tv);
                if (st != ExecStatus::Ok) return st;
                st = eval_node(ctx, n.ch[2], fv);
                if (st != ExecStatus::Ok) return st;
                IntervalQ64_64 it = (tv.carrier == CarrierTag::IntervalQ64_64) ? tv.iv : IntervalQ64_64::from_i128_exact(tv.lanes[0]);
                IntervalQ64_64 ifv = (fv.carrier == CarrierTag::IntervalQ64_64) ? fv.iv : IntervalQ64_64::from_i128_exact(fv.lanes[0]);
                IntervalQ64_64 joined = IntervalQ64_64::hull_join(it, ifv);
                if (joined.status != IntervalStatus::Valid) return ExecStatus::TrapPrecisionExhausted;
                out = RuntimeVal::make_iv(joined);
                return ExecStatus::Ok;
            }
            if (c.lanes[0] != 0) return eval_node(ctx, n.ch[1], out);
            return eval_node(ctx, n.ch[2], out);
        }
        case AstOp::ForRange: {
            uint8_t idx_slot = n.subop;
            uint8_t acc_slot = static_cast<uint8_t>(idx_slot + 1u);
            if (acc_slot >= 16u) return ExecStatus::TrapInvalid;
            RuntimeVal lo{}, hi{}, acc{};
            ExecStatus st = eval_node(ctx, n.ch[0], lo);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[1], hi);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[2], acc);
            if (st != ExecStatus::Ok) return st;

            RuntimeVal saved_i = ctx.slots[idx_slot];
            RuntimeVal saved_a = ctx.slots[acc_slot];
            for (__int128 i = lo.lanes[0]; i <= hi.lanes[0]; ++i) {
                if (ctx.ticks > ctx.opts.fuel) {
                    ctx.slots[idx_slot] = saved_i;
                    ctx.slots[acc_slot] = saved_a;
                    return ExecStatus::TrapFuel;
                }
                ctx.slots[idx_slot] = RuntimeVal::make_i128(i);
                ctx.slots[acc_slot] = acc;
                st = eval_node(ctx, n.ch[3], acc);
                if (st != ExecStatus::Ok) {
                    ctx.slots[idx_slot] = saved_i;
                    ctx.slots[acc_slot] = saved_a;
                    return st;
                }
            }
            ctx.slots[idx_slot] = saved_i;
            ctx.slots[acc_slot] = saved_a;
            out = acc;
            return ExecStatus::Ok;
        }
        case AstOp::WhileLoop: {
            uint8_t acc_slot = n.subop;
            if (acc_slot >= 16u || n.ch[3] < 0) return ExecStatus::TrapInvalid;
            RuntimeVal acc{};
            ExecStatus st = eval_node(ctx, n.ch[1], acc);
            if (st != ExecStatus::Ok) return st;
            RuntimeVal saved = ctx.slots[acc_slot];
            ctx.slots[acc_slot] = acc;

            RuntimeVal prev_v{};
            st = eval_node(ctx, n.ch[3], prev_v);
            if (st != ExecStatus::Ok) { ctx.slots[acc_slot] = saved; return st; }
            if (prev_v.lanes[0] < 0) { ctx.slots[acc_slot] = saved; return ExecStatus::TrapVariant; }

            while (true) {
                RuntimeVal cond{};
                st = eval_node(ctx, n.ch[0], cond);
                if (st != ExecStatus::Ok) { ctx.slots[acc_slot] = saved; return st; }
                if (cond.lanes[0] == 0) break;

                RuntimeVal nxt{};
                st = eval_node(ctx, n.ch[2], nxt);
                if (st != ExecStatus::Ok) { ctx.slots[acc_slot] = saved; return st; }
                ctx.slots[acc_slot] = nxt;

                RuntimeVal cur_v{};
                st = eval_node(ctx, n.ch[3], cur_v);
                if (st != ExecStatus::Ok) { ctx.slots[acc_slot] = saved; return st; }
                if (cur_v.lanes[0] < 0 || cur_v.lanes[0] >= prev_v.lanes[0]) {
                    ctx.slots[acc_slot] = saved;
                    return ExecStatus::TrapVariant;
                }
                prev_v = cur_v;
                acc = nxt;
            }
            ctx.slots[acc_slot] = saved;
            out = acc;
            return ExecStatus::Ok;
        }
        case AstOp::CallOrgan: {
            if (ctx.depth >= 32u) return ExecStatus::TrapFuel;
            uint32_t oid = static_cast<uint32_t>(n.imm);
            const OrganPayload* target = nullptr;
            for (const auto& o : ctx.organs) {
                if (o.id == oid) { target = &o; break; }
            }
            if (!target) return ExecStatus::TrapInvalid;
            std::vector<RuntimeVal> sub_params(target->ast.param_argc);
            for (uint8_t k = 0; k < target->ast.param_argc && k < 4u; ++k) {
                if (n.ch[k] >= 0) {
                    ExecStatus st = eval_node(ctx, n.ch[k], sub_params[k]);
                    if (st != ExecStatus::Ok) return st;
                }
            }
            EvalCtx sub_ctx{target->ast, sub_params, ctx.arr, ctx.organs, ctx.opts};
            sub_ctx.ticks = ctx.ticks;
            sub_ctx.depth = ctx.depth + 1u;
            sub_ctx.buffers = std::move(ctx.buffers);
            sub_ctx.total_buf_elems = ctx.total_buf_elems;
            ExecStatus st = eval_node(sub_ctx, target->ast.root, out);
            ctx.ticks = sub_ctx.ticks;
            ctx.buffers = std::move(sub_ctx.buffers);
            ctx.total_buf_elems = sub_ctx.total_buf_elems;
            return st;
        }
        case AstOp::AllocBuf: {
            RuntimeVal lv{}, initv{};
            ExecStatus st = eval_node(ctx, n.ch[0], lv);
            if (st != ExecStatus::Ok) return st;
            if (n.ch[1] >= 0) {
                st = eval_node(ctx, n.ch[1], initv);
                if (st != ExecStatus::Ok) return st;
            }
            if (lv.lanes[0] < 0 || lv.lanes[0] > static_cast<__int128>(ctx.opts.max_buf_elems)) {
                return ExecStatus::TrapOutOfBounds;
            }
            size_t req = static_cast<size_t>(lv.lanes[0]);
            if (ctx.total_buf_elems + req > ctx.opts.max_total_buf_elems) {
                return ExecStatus::TrapOutOfBounds;
            }
            uint32_t bid = static_cast<uint32_t>(ctx.buffers.size());
            ctx.buffers.emplace_back(req, initv.lanes[0]);
            ctx.total_buf_elems += req;
            out = RuntimeVal::make_buf(bid);
            return ExecStatus::Ok;
        }
        case AstOp::BufLoad: {
            RuntimeVal bv{}, iv{};
            ExecStatus st = eval_node(ctx, n.ch[0], bv);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[1], iv);
            if (st != ExecStatus::Ok) return st;
            __int128 bid = bv.is_buf ? static_cast<__int128>(bv.buf_id) : bv.lanes[0];
            if (bid < 0 || static_cast<size_t>(bid) >= ctx.buffers.size()) return ExecStatus::TrapOutOfBounds;
            const auto& buf = ctx.buffers[static_cast<size_t>(bid)];
            if (iv.lanes[0] < 0 || static_cast<size_t>(iv.lanes[0]) >= buf.size()) return ExecStatus::TrapOutOfBounds;
            out = RuntimeVal::make_i128(buf[static_cast<size_t>(iv.lanes[0])]);
            return ExecStatus::Ok;
        }
        case AstOp::Store: {
            RuntimeVal bv{}, iv{}, vv{};
            ExecStatus st = eval_node(ctx, n.ch[0], bv);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[1], iv);
            if (st != ExecStatus::Ok) return st;
            st = eval_node(ctx, n.ch[2], vv);
            if (st != ExecStatus::Ok) return st;
            __int128 bid = bv.is_buf ? static_cast<__int128>(bv.buf_id) : bv.lanes[0];
            if (bid < 0 || static_cast<size_t>(bid) >= ctx.buffers.size()) return ExecStatus::TrapOutOfBounds;
            auto& buf = ctx.buffers[static_cast<size_t>(bid)];
            if (iv.lanes[0] < 0 || static_cast<size_t>(iv.lanes[0]) >= buf.size()) return ExecStatus::TrapOutOfBounds;
            buf[static_cast<size_t>(iv.lanes[0])] = vv.lanes[0];
            out = vv;
            return ExecStatus::Ok;
        }
        case AstOp::BufLen: {
            RuntimeVal bv{};
            ExecStatus st = eval_node(ctx, n.ch[0], bv);
            if (st != ExecStatus::Ok) return st;
            __int128 bid = bv.is_buf ? static_cast<__int128>(bv.buf_id) : bv.lanes[0];
            if (bid < 0 || static_cast<size_t>(bid) >= ctx.buffers.size()) return ExecStatus::TrapOutOfBounds;
            out = RuntimeVal::make_i128(static_cast<__int128>(ctx.buffers[static_cast<size_t>(bid)].size()));
            return ExecStatus::Ok;
        }
    }
    return ExecStatus::TrapInvalid;
}

} // namespace vm_detail

inline VmExecResult eval_ast(
    const AstProgram& prog,
    const std::vector<RuntimeVal>& params,
    const std::vector<__int128>& arr = {},
    const std::vector<OrganPayload>& organs = {},
    const VmExecOptions& opts = {}) {
    vm_detail::EvalCtx ctx{prog, params, arr, organs, opts};
    RuntimeVal out{};
    ExecStatus st = vm_detail::eval_node(ctx, prog.root, out);
    return {st, out, ctx.ticks, std::move(ctx.buffers)};
}

inline VmExecResult evaluate_routed_task(
    const SystemState& st,
    uint32_t task_id,
    const std::vector<RuntimeVal>& params,
    const std::vector<__int128>& arr = {}) {
    const RoutingEntry* route = nullptr;
    for (const auto& rt : st.routing_table) {
        if (rt.task_id == task_id) { route = &rt; break; }
    }
    if (!route || route->organ_id < 0) return {ExecStatus::TrapInvalid, {}, 0u, {}};
    const OrganPayload* target_org = nullptr;
    for (const auto& o : st.organs) {
        if (static_cast<int32_t>(o.id) == route->organ_id) { target_org = &o; break; }
    }
    const StatusEntry* se = nullptr;
    for (const auto& s : st.status_index) {
        if (static_cast<int32_t>(s.organ_id) == route->organ_id) { se = &s; break; }
    }
    if (!target_org || !se || se->active_flag == 0u || target_org->knowledge != KnowledgeStatus::Verified) {
        return {ExecStatus::TrapInvalid, {}, 0u, {}};
    }
    CanonicalCertBinding bind;
    bool found_cert = false;
    for (const auto& c : st.certs) {
        if (c.organ_id == target_org->id &&
            c.target_ast_sha256 == target_org->ast_sha256 &&
            c.evidence_level == EvidenceLevel::UniversalDomainProved &&
            c.semantic == CertGrade::LeanProved &&
            parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
            bind.task_id == task_id) {
            found_cert = true;
            break;
        }
    }
    if (!found_cert) return {ExecStatus::TrapInvalid, {}, 0u, {}};
    for (const auto& p : params) {
        if (p.lanes[0] < static_cast<__int128>(bind.domain_lo) ||
            p.lanes[0] > static_cast<__int128>(bind.domain_hi)) {
            return {ExecStatus::TrapOutOfBounds, {}, 0u, {}};
        }
    }
    VmExecOptions opts;
    opts.fuel = bind.resource_tick_bound;
    return eval_ast(target_org->ast, params, arr, st.organs, opts);
}

// ============================================================================
// Hole Substitution & Graph-Wired 4-Role Learner Search Probe
// ============================================================================
inline AstProgram substitute_hole_0(const AstProgram& macro, const AstProgram& arg) {
    AstProgram out;
    out.param_argc = std::max(macro.param_argc, arg.param_argc);
    out.return_arity = macro.return_arity;
    out.dsl_tier = (static_cast<uint8_t>(macro.dsl_tier) >= static_cast<uint8_t>(arg.dsl_tier))
        ? macro.dsl_tier : arg.dsl_tier;
    out.default_carrier = macro.default_carrier;
    out.default_modulus = macro.default_modulus;

    auto clone_sub = [&](auto& self, const AstProgram& src, int32_t nid, bool expand_hole) -> int32_t {
        if (nid < 0 || static_cast<size_t>(nid) >= src.nodes.size()) return -1;
        const AstNode& n = src.nodes[static_cast<size_t>(nid)];
        if (expand_hole && n.op == AstOp::Var && n.subop == kPatternHoleBase) {
            return self(self, arg, arg.root, false);
        }
        AstNode copy = n;
        for (size_t i = 0; i < 4; ++i) {
            copy.ch[i] = (n.ch[i] >= 0) ? self(self, src, n.ch[i], expand_hole) : -1;
        }
        return out.add(copy);
    };

    out.root = clone_sub(clone_sub, macro, macro.root, true);
    return out;
}

inline uint64_t splitmix64_next(uint64_t& state) noexcept {
    state += 0x9E3779B97F4A7C15ULL;
    uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

struct DeterministicSearchProbeOutcome {
    uint64_t start_seed{0};
    uint64_t end_rng_state{0};
    int64_t extracted_feature{0};
    uint32_t wired_edges_traversed{0};
    uint32_t macros_applied{0};
    uint32_t candidates_pruned{0};
    uint32_t candidates_ranked{0};
    int64_t top_candidate_score{0};
    std::string top_candidate_ast_sha256{};
    std::vector<std::string> candidate_hashes{};
    uint64_t total_vm_ticks{0};
};

inline DeterministicSearchProbeOutcome run_deterministic_learner_search_probe(
    const LearnerMechanismState& learner,
    uint64_t seed,
    const std::vector<__int128>& trace,
    uint32_t num_candidates = 8) {
    DeterministicSearchProbeOutcome out;
    out.start_seed = seed;
    uint64_t rng = seed;

    std::map<uint32_t, const LearnerOrgan*> verified_by_id;
    std::map<uint32_t, int64_t> extractor_signals;
    int64_t feat_val = 0;
    for (const auto& lo : learner.learner_organs) {
        if (lo.knowledge != KnowledgeStatus::Verified) continue;
        verified_by_id[lo.id] = &lo;
        if (lo.role == LearnerOrganRole::DiagnosticFeatureExtractor) {
            std::vector<RuntimeVal> ps{RuntimeVal::make_i128(static_cast<__int128>(trace.size()))};
            auto r = eval_ast(lo.ast, ps, trace);
            out.total_vm_ticks += r.ticks;
            int64_t sig = (r.status == ExecStatus::Ok) ? static_cast<int64_t>(r.val.lanes[0]) : 0;
            extractor_signals[lo.id] = sig;
            feat_val += sig;
        }
    }
    out.extracted_feature = feat_val;

    // Route strictly along verified topology_edges! If topology_edges are missing/severed,
    // downstream Macro, Filter, and Scorer organs do NOT activate via graph wiring.
    std::map<uint32_t, int64_t> wired_node_signal = extractor_signals;
    const LearnerOrgan* wired_macro = nullptr;
    const LearnerOrgan* wired_filter = nullptr;
    const LearnerOrgan* wired_scorer = nullptr;

    for (const auto& edge : learner.topology_edges) {
        auto it_from = verified_by_id.find(edge.from_organ_id);
        auto it_to = verified_by_id.find(edge.to_organ_id);
        if (it_from == verified_by_id.end() || it_to == verified_by_id.end()) continue;
        if (wired_node_signal.find(edge.from_organ_id) == wired_node_signal.end()) continue;
        ++out.wired_edges_traversed;
        int64_t upstream_sig = wired_node_signal[edge.from_organ_id];
        wired_node_signal[edge.to_organ_id] += upstream_sig;
        const LearnerOrgan* dst = it_to->second;
        if (dst->role == LearnerOrganRole::SubtermGeneratorMacro && !wired_macro) wired_macro = dst;
        if (dst->role == LearnerOrganRole::PruningFilter && !wired_filter) wired_filter = dst;
        if (dst->role == LearnerOrganRole::CandidateScoringPolicy && !wired_scorer) wired_scorer = dst;
    }

    int64_t best_score = std::numeric_limits<int64_t>::min();
    for (uint32_t i = 0; i < num_candidates; ++i) {
        uint64_t rbits = splitmix64_next(rng);
        AluOp aop = static_cast<AluOp>(rbits % 4u);
        int64_t cval = static_cast<int64_t>((rbits >> 8) % 5u) + 1;
        AstProgram cand;
        cand.param_argc = 1;
        int32_t vp = cand.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        int32_t lc = cand.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, cval, {-1,-1,-1,-1}});
        cand.root = cand.add({AstOp::Alu2, static_cast<uint8_t>(aop), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {vp, lc, -1, -1}});

        if (wired_macro) {
            cand = substitute_hole_0(wired_macro->ast, cand);
            ++out.macros_applied;
        }
        std::string h = canonical_ast_sha256(cand);

        if (wired_filter) {
            std::vector<RuntimeVal> fp{
                RuntimeVal::make_i128(feat_val),
                RuntimeVal::make_i128(static_cast<int64_t>(aop)),
                RuntimeVal::make_i128(cval),
                RuntimeVal::make_i128(static_cast<int64_t>(cand.nodes.size()))
            };
            auto fr = eval_ast(wired_filter->ast, fp);
            out.total_vm_ticks += fr.ticks;
            if (fr.status == ExecStatus::Ok && fr.val.lanes[0] == 0) {
                ++out.candidates_pruned;
                continue;
            }
        }

        out.candidate_hashes.push_back(h);
        ++out.candidates_ranked;

        int64_t score = static_cast<int64_t>(learner.op_prior_weights[static_cast<size_t>(AstOp::Alu2)]);
        if (wired_scorer) {
            std::vector<RuntimeVal> sp{
                RuntimeVal::make_i128(feat_val),
                RuntimeVal::make_i128(static_cast<int64_t>(aop)),
                RuntimeVal::make_i128(cval),
                RuntimeVal::make_i128(static_cast<int64_t>(cand.nodes.size()))
            };
            auto sr = eval_ast(wired_scorer->ast, sp);
            out.total_vm_ticks += sr.ticks;
            if (sr.status == ExecStatus::Ok) score += static_cast<int64_t>(sr.val.lanes[0]);
        } else {
            score -= static_cast<int64_t>(cand.nodes.size()) * 2;
        }
        if (score > best_score) {
            best_score = score;
            out.top_candidate_ast_sha256 = h;
        }
    }
    out.top_candidate_score = (out.candidates_ranked > 0) ? best_score : 0;
    out.end_rng_state = rng;
    return out;
}

} // namespace fn_shared
