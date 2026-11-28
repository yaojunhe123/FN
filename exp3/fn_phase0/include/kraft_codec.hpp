#pragma once

#include "bare_ast_vm.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_exp {

class BitWriter {
public:
    void write_bit(uint32_t b) { bits_.push_back(static_cast<uint8_t>(b & 1u)); }
    void write_uint(uint64_t v, int width) {
        for (int i = width - 1; i >= 0; --i) write_bit(static_cast<uint32_t>((v >> i) & 1ULL));
    }
    void write_elias_gamma(uint64_t v) {
        if (v == 0) throw std::invalid_argument("Elias-gamma requires v >= 1");
        int k = 0;
        while ((1ULL << (k + 1)) <= v && k < 62) ++k;
        for (int i = 0; i < k; ++i) write_bit(0u);
        write_bit(1u);
        write_uint(v - (1ULL << k), k);
    }
    void write_nat0(uint64_t v) { write_elias_gamma(v + 1ULL); }
    void write_signed_int(int64_t v) {
        if (v == 0) { write_bit(0u); return; }
        write_bit(1u);
        write_bit(v < 0 ? 1u : 0u);
        uint64_t mag = (v < 0) ? (static_cast<uint64_t>(-(v + 1)) + 1ULL) : static_cast<uint64_t>(v);
        write_elias_gamma(mag);
    }
    void append_bits(const std::vector<uint8_t>& other) { bits_.insert(bits_.end(), other.begin(), other.end()); }
    const std::vector<uint8_t>& bits() const noexcept { return bits_; }
    uint64_t bit_length() const noexcept { return static_cast<uint64_t>(bits_.size()); }
    std::vector<uint8_t> to_packed_bytes() const {
        std::vector<uint8_t> out(8 + (bits_.size() + 7) / 8, 0u);
        uint64_t blen = static_cast<uint64_t>(bits_.size());
        for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>((blen >> (i * 8)) & 0xFFu);
        for (size_t i = 0; i < bits_.size(); ++i) if (bits_[i]) out[8 + i / 8] |= static_cast<uint8_t>(1u << (i % 8));
        return out;
    }
private:
    std::vector<uint8_t> bits_;
};

class BitReader {
public:
    explicit BitReader(const std::vector<uint8_t>& bits) : bits_(bits) {}
    uint32_t read_bit() {
        if (pos_ >= bits_.size()) throw std::runtime_error("BitReader EOF");
        return bits_[pos_++];
    }
    uint64_t read_uint(int width) {
        uint64_t v = 0;
        for (int i = 0; i < width; ++i) v = (v << 1) | read_bit();
        return v;
    }
    uint64_t read_elias_gamma() {
        int k = 0;
        while (read_bit() == 0u) { if (++k > 63) throw std::runtime_error("Gamma overflow"); }
        uint64_t lo = read_uint(k);
        return (1ULL << k) + lo;
    }
    uint64_t read_nat0() { return read_elias_gamma() - 1ULL; }
    int64_t read_signed_int() {
        if (read_bit() == 0u) return 0;
        uint32_t neg = read_bit();
        uint64_t mag = read_elias_gamma();
        if (neg) {
            if (mag == static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + 1ULL) return std::numeric_limits<int64_t>::min();
            return -static_cast<int64_t>(mag);
        }
        return static_cast<int64_t>(mag);
    }
    std::vector<uint8_t> remaining_bits() const {
        return std::vector<uint8_t>(bits_.begin() + static_cast<ptrdiff_t>(pos_), bits_.end());
    }
    bool at_end() const noexcept { return pos_ == bits_.size(); }
private:
    const std::vector<uint8_t>& bits_;
    size_t pos_{0};
};

struct LearnedLaw {
    uint32_t    id{0};
    std::string name;
    bool        active{true};
    uint8_t     num_holes{1};
    std::string origin{"phase0"};
    std::string lean_theorem;
    AstProgram  guard_ast;
    AstProgram  pattern_ast;
    AstProgram  replacement_ast;
    uint64_t    code_bits{0};
};

struct StatusEntry {
    uint32_t       organ_id{0};
    LifecycleState state{LifecycleState::Active};
    int32_t        superseded_by{-1};
};

struct TaskRouteEntry {
    uint32_t    task_idx{0};
    std::string task_name;
    int32_t     active_organ_id{-1};
    int32_t     fallback_organ_id{-1};
    uint64_t    updated_epoch{0};
};

struct AlgebraicRecord {
    std::string id;
    std::string kind;
    int         dimension{0};
    int         mul_ops_per_step{0};
    std::string status{"Candidate"};
    std::string domain_guard;
    std::string discovered_at_event;
};

struct QuotientRecord {
    std::string id;
    std::string equivalence_relation;
    std::string quotient_space;
    int         num_classes{0};
};

struct ProofCertRecord {
    std::string cert_id;
    std::string target_kind;
    uint32_t    target_id{0};
    std::string ast_sha256;
    bool        semantic_cert{false};
    bool        safety_cert{false};
    bool        termination_cert{false};
    bool        resource_cert{false};
    uint64_t    resource_ticks_n1e4{0};
    std::string domain_bound;
    std::string lean_theorem;
    bool        zero_sorry_verified{false};
    bool        zero_import_verified{false};
    int         epistemic_tier{0};
    std::string axioms_printed;
};

struct LearnerMechanismState {
    uint8_t stage_id{0};
    DslTier active_dsl_tier{DslTier::Core11};
    bool    probe_self_comp_closure{false};
    bool    probe_finite_diff_monotone{false};
    bool    probe_quotient_fiber_step{false};
    bool    probe_finite_orbit_cycle{false};
    bool    probe_bilinear_separation{false};
    bool    bottleneck_guidance_enabled{false};
    std::array<uint16_t, 14> op_prior_weights{100,100,100,100,100,100,100,100,100,100,100,100,100,100};

    uint64_t probe_mask() const noexcept {
        uint64_t m = 0;
        if (probe_self_comp_closure) m |= 1ULL;
        if (probe_finite_diff_monotone) m |= 2ULL;
        if (probe_quotient_fiber_step) m |= 4ULL;
        if (probe_finite_orbit_cycle) m |= 8ULL;
        if (probe_bilinear_separation) m |= 16ULL;
        if (bottleneck_guidance_enabled) m |= 32ULL;
        return m;
    }
    bool operator==(const LearnerMechanismState& o) const {
        return stage_id == o.stage_id && active_dsl_tier == o.active_dsl_tier &&
               probe_mask() == o.probe_mask() && op_prior_weights == o.op_prior_weights;
    }
};

struct ProvenanceEntry {
    std::string entity_type;
    uint32_t    entity_id{0};
    std::string origin;
    std::string event_id;
    std::string parent_ref;
};

struct CounterexampleEntry {
    std::string event_id;
    std::string hypothesis;
    std::string witness_input;
    std::string rejection_reason;
};

struct OrganomeState {
    std::string constitution_sha256;
    uint64_t    epoch{0};
    std::string stage_name{"S00_initial"};
    uint64_t    rng_state{0x9E3779B97F4A7C15ULL};
    std::vector<OrganPayload>        organs;
    std::vector<StatusEntry>         status_index;
    std::vector<TaskRouteEntry>      routing_table;
    std::vector<LearnedLaw>          laws;
    std::vector<AlgebraicRecord>     algebras;
    std::vector<QuotientRecord>      quotients;
    std::vector<ProofCertRecord>     certs;
    std::vector<ProvenanceEntry>     provenance;
    std::vector<CounterexampleEntry> counterexamples;
    LearnerMechanismState            learner;

    const StatusEntry* find_status(uint32_t oid) const noexcept {
        for (const auto& s : status_index) if (s.organ_id == oid) return &s;
        return nullptr;
    }
};

inline void encode_ast_program(BitWriter& w, const AstProgram& p) {
    w.write_uint(p.param_argc & 0x0Fu, 4);
    w.write_uint(p.return_arity & 0x0Fu, 4);
    w.write_uint(static_cast<uint8_t>(p.dsl_tier) & 1u, 1);
    w.write_signed_int(p.root);
    w.write_nat0(p.nodes.size());
    for (const auto& nd : p.nodes) {
        w.write_uint(static_cast<uint8_t>(nd.op) & 0x0Fu, 4);
        w.write_uint(nd.aux, 8);
        w.write_uint(static_cast<uint8_t>(nd.carrier) & 0x03u, 2);
        w.write_uint(static_cast<uint8_t>(nd.dsl_tier) & 1u, 1);
        w.write_signed_int(nd.organ_id);
        w.write_signed_int(nd.lit_val);
        for (int i = 0; i < 4; ++i) w.write_signed_int(nd.ch[i]);
    }
}

inline AstProgram decode_ast_program(BitReader& r) {
    AstProgram p;
    p.param_argc = static_cast<uint8_t>(r.read_uint(4));
    p.return_arity = static_cast<uint8_t>(r.read_uint(4));
    p.dsl_tier = static_cast<DslTier>(r.read_uint(1));
    p.root = static_cast<int32_t>(r.read_signed_int());
    uint64_t n = r.read_nat0();
    p.nodes.resize(static_cast<size_t>(n));
    for (size_t i = 0; i < static_cast<size_t>(n); ++i) {
        AstNode nd;
        nd.op = static_cast<AstOp>(r.read_uint(4));
        nd.aux = static_cast<uint8_t>(r.read_uint(8));
        nd.carrier = static_cast<CarrierTag>(r.read_uint(2));
        nd.dsl_tier = static_cast<DslTier>(r.read_uint(1));
        nd.organ_id = static_cast<int32_t>(r.read_signed_int());
        nd.lit_val = r.read_signed_int();
        for (int k = 0; k < 4; ++k) nd.ch[k] = static_cast<int32_t>(r.read_signed_int());
        p.nodes[i] = nd;
    }
    return p;
}

inline uint64_t ast_bit_length(const AstProgram& p) {
    BitWriter w;
    encode_ast_program(w, p);
    return w.bit_length();
}

inline void encode_organome(BitWriter& w, const OrganomeState& st, bool active_only) {
    std::vector<const OrganPayload*> sel_organs;
    for (const auto& o : st.organs) {
        const auto* se = st.find_status(o.id);
        if (!active_only || !se || se->state == LifecycleState::Active) sel_organs.push_back(&o);
    }
    w.write_nat0(sel_organs.size());
    for (const auto* o : sel_organs) {
        w.write_nat0(o->id);
        encode_ast_program(w, o->ast);
    }
    w.write_nat0(st.status_index.size());
    for (const auto& s : st.status_index) {
        w.write_nat0(s.organ_id);
        w.write_uint(static_cast<uint8_t>(s.state) & 0x03u, 2);
        w.write_signed_int(s.superseded_by);
    }
    w.write_nat0(st.routing_table.size());
    for (const auto& rt : st.routing_table) {
        w.write_nat0(rt.task_idx);
        w.write_signed_int(rt.active_organ_id);
    }
    std::vector<const LearnedLaw*> sel_laws;
    for (const auto& l : st.laws) if (!active_only || l.active) sel_laws.push_back(&l);
    w.write_nat0(sel_laws.size());
    for (const auto* l : sel_laws) {
        w.write_nat0(l->id);
        w.write_uint(l->active ? 1u : 0u, 1);
        w.write_uint(l->num_holes & 0x0Fu, 4);
        encode_ast_program(w, l->guard_ast);
        encode_ast_program(w, l->pattern_ast);
        encode_ast_program(w, l->replacement_ast);
    }
    w.write_uint(st.learner.stage_id & 0x0Fu, 4);
    w.write_uint(static_cast<uint8_t>(st.learner.active_dsl_tier) & 1u, 1);
    w.write_uint(st.learner.probe_mask() & 0x3Fu, 6);
    for (uint16_t wt : st.learner.op_prior_weights) w.write_uint(wt & 0x3FFu, 10);
}

inline OrganomeState decode_organome(BitReader& r) {
    OrganomeState st;
    uint64_t no = r.read_nat0();
    st.organs.resize(static_cast<size_t>(no));
    for (size_t i = 0; i < static_cast<size_t>(no); ++i) {
        OrganPayload o;
        o.id = static_cast<uint32_t>(r.read_nat0());
        o.ast = decode_ast_program(r);
        o.ast_sha256 = compute_ast_sha256(o.ast);
        o.code_bits = ast_bit_length(o.ast);
        st.organs[i] = std::move(o);
    }
    uint64_t ns = r.read_nat0();
    st.status_index.resize(static_cast<size_t>(ns));
    for (size_t i = 0; i < static_cast<size_t>(ns); ++i) {
        st.status_index[i].organ_id = static_cast<uint32_t>(r.read_nat0());
        st.status_index[i].state = static_cast<LifecycleState>(r.read_uint(2));
        st.status_index[i].superseded_by = static_cast<int32_t>(r.read_signed_int());
    }
    uint64_t nr = r.read_nat0();
    st.routing_table.resize(static_cast<size_t>(nr));
    for (size_t i = 0; i < static_cast<size_t>(nr); ++i) {
        st.routing_table[i].task_idx = static_cast<uint32_t>(r.read_nat0());
        st.routing_table[i].active_organ_id = static_cast<int32_t>(r.read_signed_int());
    }
    uint64_t nl = r.read_nat0();
    st.laws.resize(static_cast<size_t>(nl));
    for (size_t i = 0; i < static_cast<size_t>(nl); ++i) {
        LearnedLaw l;
        l.id = static_cast<uint32_t>(r.read_nat0());
        l.active = (r.read_uint(1) == 1u);
        l.num_holes = static_cast<uint8_t>(r.read_uint(4));
        l.guard_ast = decode_ast_program(r);
        l.pattern_ast = decode_ast_program(r);
        l.replacement_ast = decode_ast_program(r);
        l.code_bits = ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
        st.laws[i] = std::move(l);
    }
    st.learner.stage_id = static_cast<uint8_t>(r.read_uint(4));
    st.learner.active_dsl_tier = static_cast<DslTier>(r.read_uint(1));
    uint64_t pm = r.read_uint(6);
    st.learner.probe_self_comp_closure = (pm & 1ULL) != 0;
    st.learner.probe_finite_diff_monotone = (pm & 2ULL) != 0;
    st.learner.probe_quotient_fiber_step = (pm & 4ULL) != 0;
    st.learner.probe_finite_orbit_cycle = (pm & 8ULL) != 0;
    st.learner.probe_bilinear_separation = (pm & 16ULL) != 0;
    st.learner.bottleneck_guidance_enabled = (pm & 32ULL) != 0;
    for (uint16_t& wt : st.learner.op_prior_weights) wt = static_cast<uint16_t>(r.read_uint(10));
    return st;
}

struct MdlBreakdown {
    uint64_t l_active_bits{0};
    uint64_t l_archive_bits{0};
    uint64_t l_constitution_bits{0};
    uint64_t l_laws_bits{0};
    uint64_t l_learner_bits{0};
    bool     kraft_roundtrip_ok{false};
    bool     prefix_free_canary_ok{false};
};

inline MdlBreakdown compute_mdl_and_verify_kraft(
    const OrganomeState& st, uint64_t constitution_bits = 0) {
    MdlBreakdown b;
    b.l_constitution_bits = constitution_bits;
    BitWriter full_w, active_w;
    encode_organome(full_w, st, false);
    encode_organome(active_w, st, true);
    b.l_archive_bits = full_w.bit_length();
    b.l_active_bits = active_w.bit_length();
    for (const auto& l : st.laws) {
        if (l.active) b.l_laws_bits += ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
    }
    b.l_learner_bits = 4 + 1 + 6 + 14 * 10;
    try {
        BitReader br(full_w.bits());
        OrganomeState dec = decode_organome(br);
        BitWriter re_w;
        encode_organome(re_w, dec, false);
        b.kraft_roundtrip_ok = br.at_end() && (re_w.bits() == full_w.bits());
        static const std::vector<uint8_t> kCanary = {1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 1};
        BitWriter cw; cw.append_bits(full_w.bits()); cw.append_bits(kCanary);
        BitReader cbr(cw.bits());
        OrganomeState cdec = decode_organome(cbr);
        BitWriter cre_w; encode_organome(cre_w, cdec, false);
        b.prefix_free_canary_ok = (cre_w.bits() == full_w.bits()) && (cbr.remaining_bits() == kCanary);
    } catch (...) {
        b.kraft_roundtrip_ok = false;
        b.prefix_free_canary_ok = false;
    }
    return b;
}

} // namespace fn_exp
