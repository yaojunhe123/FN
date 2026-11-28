#pragma once

#include "carriers_and_wide256.hpp"

#include <array>
#include <cstdint>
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
    // DSL-Memory extensions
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
};

enum class CertGrade : uint8_t {
    None        = 0,
    ScopedCheck = 1,
    LeanProved  = 2,
};

enum class TopoKind : uint8_t {
    QuotientNode  = 0,
    TensorCompose = 1,
    BranchSplit   = 2,
    Superseded    = 3,
    PolySchema    = 4,
};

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
        return r;
    }

    static RuntimeVal make_iv(const IntervalQ64_64& box) {
        RuntimeVal r;
        r.carrier = CarrierTag::IntervalQ64_64;
        r.iv = box;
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
    KnowledgeStatus knowledge{KnowledgeStatus::Verified};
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
    KnowledgeStatus knowledge{KnowledgeStatus::Verified};
    uint8_t active_flag{1};
    uint32_t updated_epoch{0};

    bool operator==(const StatusEntry& o) const noexcept = default;
};

struct RoutingEntry {
    uint32_t task_id{0};
    int32_t organ_id{-1};
    uint32_t updated_epoch{0};

    bool operator==(const RoutingEntry& o) const noexcept = default;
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
    std::vector<std::string> axioms{}; // e.g., ["associativity", "identity"]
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
    std::vector<std::string> cert_labels{}; // e.g. ["R1_ParametricSchema", "R2_NontrivialQuotientWithObsRecovery"]
    uint32_t bound_organ_id{0};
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

    bool operator==(const FourCertRecord& o) const noexcept = default;
};

struct ProvenanceRecord {
    uint32_t seq_no{0};
    std::string artifact_kind{};
    uint32_t artifact_id{0};
    std::string origin{};
    std::string evidence_sha256{};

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

struct LearnerStateRecord {
    uint8_t learner_stage{0};
    uint32_t probe_mask{0};
    uint64_t total_steps{0};
    uint64_t mdl_bits_budget{0};
    std::string active_policy{"phase0_frozen"};

    bool operator==(const LearnerStateRecord& o) const noexcept = default;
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
    uint32_t schema_version{2};
    DslTier dsl_tier{DslTier::Core11};
    uint32_t epoch{0};
    std::string stage_name{"S00_initial"};
    std::string constitution_sha256{};

    std::vector<OrganPayload> organs{};
    std::vector<StatusEntry> status_index{};
    std::vector<RoutingEntry> routing_table{};
    std::vector<LearnedLaw> laws{};
    std::vector<AlgebraRecord> algebras{};
    std::vector<QuotientRecord> quotients{};
    std::vector<FourCertRecord> certs{};
    std::vector<CounterexampleRecord> counterexamples{};
    std::vector<ProvenanceRecord> provenance{};

    RngStateRecord rng_state{};
    SearchStateRecord search_state{};
    LearnerStateRecord learner_state{};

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
    h.update("FN_AST_CANON_V2");
    hash_ast_program(h, p);
    return h.digest_hex();
}

inline std::string compute_state_canonical_sha256(const SystemState& s) {
    Sha256 h;
    h.update("FN_STATE_CANON_V2");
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
        h.update_i64(re.organ_id);
        h.update_u32(re.updated_epoch);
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

    h.update_u8(s.learner_state.learner_stage);
    h.update_u32(s.learner_state.probe_mask);
    h.update_u64(s.learner_state.total_steps);
    h.update_u64(s.learner_state.mdl_bits_budget);
    h.update(s.learner_state.active_policy);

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
    size_t   max_buf_elems{1048576u}; // Supports N >= 100,000 cleanly!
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
                out = RuntimeVal::make_i128(static_cast<int64_t>(av) & static_cast<int64_t>(bv));
                return ExecStatus::Ok;
            case AluOp::BitXor:
                out = RuntimeVal::make_i128(static_cast<int64_t>(av) ^ static_cast<int64_t>(bv));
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
        __int128 av = (a.carrier == CarrierTag::ModM) ? a.lanes[0] : a.lanes[0];
        __int128 bv = (b.carrier == CarrierTag::ModM) ? b.lanes[0] : b.lanes[0];
        auto na = ModMOps::norm(av, mod_m);
        auto nb = ModMOps::norm(bv, mod_m);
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

    // Strict DSL tier enforcement (Core11 cannot execute Memory15 operations)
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
                IntervalQ64_64 box = IntervalQ64_64::from_i64(n.imm);
                out = RuntimeVal::make_iv(box);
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
            }
            out = tup;
            return ExecStatus::Ok;
        }
        case AstOp::Proj: {
            RuntimeVal t{};
            ExecStatus st = eval_node(ctx, n.ch[0], t);
            if (st != ExecStatus::Ok) return st;
            if (n.subop >= t.arity) return ExecStatus::TrapInvalid;
            out = RuntimeVal::make_i128(t.lanes[n.subop]);
            out.carrier = t.carrier;
            out.modulus = t.modulus;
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
            // IntervalQ64_64 indeterminate branch code (2) -> evaluate both & HullJoin!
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
            // ch[0]=cond, ch[1]=init, ch[2]=step, ch[3]=decreasing non-negative variant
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

} // namespace fn_shared
