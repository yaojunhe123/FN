#pragma once

#include "kraft_codec.hpp"

#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

enum class EvolutionEventType : uint8_t {
    HypothesisCreated     = 0,
    CounterexampleFound   = 1,
    QuotientCreated       = 2,
    ClosureDiscovered     = 3,
    OperatorSynthesized   = 4,
    ProofAccepted         = 5,
    OrganCommitted        = 6,
    StructureRejected     = 7,
    StructureSuperseded   = 8,
    LearningPolicyChanged = 9,
};

inline const char* event_type_name(EvolutionEventType t) noexcept {
    switch (t) {
        case EvolutionEventType::HypothesisCreated: return "HypothesisCreated";
        case EvolutionEventType::CounterexampleFound: return "CounterexampleFound";
        case EvolutionEventType::QuotientCreated: return "QuotientCreated";
        case EvolutionEventType::ClosureDiscovered: return "ClosureDiscovered";
        case EvolutionEventType::OperatorSynthesized: return "OperatorSynthesized";
        case EvolutionEventType::ProofAccepted: return "ProofAccepted";
        case EvolutionEventType::OrganCommitted: return "OrganCommitted";
        case EvolutionEventType::StructureRejected: return "StructureRejected";
        case EvolutionEventType::StructureSuperseded: return "StructureSuperseded";
        case EvolutionEventType::LearningPolicyChanged: return "LearningPolicyChanged";
    }
    return "Unknown";
}

struct EvolutionEvent {
    uint32_t           seq_no{0};
    std::string        event_id;
    EvolutionEventType type{EvolutionEventType::HypothesisCreated};
    uint64_t           epoch{0};
    std::string        stage_name;
    std::string        description;
    std::string        prev_state_sha256;
    std::string        post_state_sha256;

    OrganPayload        payload_organ;
    LearnedLaw          payload_law;
    ProofCertRecord     payload_cert;
    AlgebraicRecord     payload_algebra;
    QuotientRecord      payload_quotient;
    ProvenanceEntry     payload_provenance;
    CounterexampleEntry payload_counterexample;
    LearnerMechanismState payload_learner;

    int32_t     target_organ_id{-1};
    int32_t     replacement_organ_id{-1};
    bool        has_route_update{false};
    uint32_t    target_task_idx{0};
    std::string target_task_name;
};

inline void hash_ast_into(Sha256& h, const AstProgram& p) {
    h.update(&p.root, sizeof(p.root));
    h.update(&p.param_argc, 1);
    h.update(&p.return_arity, 1);
    uint8_t dt = static_cast<uint8_t>(p.dsl_tier);
    h.update(&dt, 1);
    for (const auto& n : p.nodes) {
        uint8_t op = static_cast<uint8_t>(n.op);
        uint8_t car = static_cast<uint8_t>(n.carrier);
        h.update(&op, 1); h.update(&n.aux, 1); h.update(&car, 1);
        h.update(&n.organ_id, sizeof(n.organ_id));
        h.update(&n.lit_val, sizeof(n.lit_val));
        h.update(n.ch.data(), sizeof(int32_t) * 4);
    }
}

inline std::string compute_state_canonical_sha256(const OrganomeState& st) {
    Sha256 h;
    h.update(st.constitution_sha256);
    h.update(&st.epoch, sizeof(st.epoch));
    h.update(&st.rng_state, sizeof(st.rng_state));
    uint64_t no = st.organs.size(); h.update(&no, sizeof(no));
    for (const auto& o : st.organs) { h.update(&o.id, sizeof(o.id)); hash_ast_into(h, o.ast); }
    uint64_t ns = st.status_index.size(); h.update(&ns, sizeof(ns));
    for (const auto& s : st.status_index) {
        uint8_t ls = static_cast<uint8_t>(s.state);
        h.update(&s.organ_id, sizeof(s.organ_id)); h.update(&ls, 1); h.update(&s.superseded_by, sizeof(s.superseded_by));
    }
    uint64_t nr = st.routing_table.size(); h.update(&nr, sizeof(nr));
    for (const auto& rt : st.routing_table) {
        h.update(&rt.task_idx, sizeof(rt.task_idx)); h.update(&rt.active_organ_id, sizeof(rt.active_organ_id));
    }
    uint64_t nl = st.laws.size(); h.update(&nl, sizeof(nl));
    for (const auto& l : st.laws) {
        uint8_t act = l.active ? 1u : 0u;
        h.update(&l.id, sizeof(l.id)); h.update(&act, 1);
        hash_ast_into(h, l.guard_ast); hash_ast_into(h, l.pattern_ast); hash_ast_into(h, l.replacement_ast);
    }
    uint64_t na = st.algebras.size(); h.update(&na, sizeof(na));
    for (const auto& a : st.algebras) { h.update(a.id); h.update(a.status); }
    uint64_t nq = st.quotients.size(); h.update(&nq, sizeof(nq));
    for (const auto& q : st.quotients) h.update(q.id);
    uint64_t nc = st.certs.size(); h.update(&nc, sizeof(nc));
    for (const auto& c : st.certs) { h.update(c.cert_id); h.update(c.ast_sha256); }
    h.update(&st.learner.stage_id, 1);
    uint8_t dt = static_cast<uint8_t>(st.learner.active_dsl_tier); h.update(&dt, 1);
    uint64_t pm = st.learner.probe_mask(); h.update(&pm, sizeof(pm));
    return h.digest_hex();
}

inline void apply_evolution_event(OrganomeState& st, const EvolutionEvent& ev) {
    st.epoch = ev.epoch;
    st.stage_name = ev.stage_name;
    switch (ev.type) {
        case EvolutionEventType::HypothesisCreated:
            if (!ev.payload_algebra.id.empty()) st.algebras.push_back(ev.payload_algebra);
            break;
        case EvolutionEventType::CounterexampleFound:
            st.counterexamples.push_back(ev.payload_counterexample);
            break;
        case EvolutionEventType::QuotientCreated:
            st.quotients.push_back(ev.payload_quotient);
            break;
        case EvolutionEventType::ClosureDiscovered:
            st.algebras.push_back(ev.payload_algebra);
            break;
        case EvolutionEventType::OperatorSynthesized: {
            LearnedLaw l = ev.payload_law;
            l.code_bits = ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
            st.laws.push_back(std::move(l));
            break;
        }
        case EvolutionEventType::ProofAccepted:
            st.certs.push_back(ev.payload_cert);
            break;
        case EvolutionEventType::OrganCommitted: {
            OrganPayload op = ev.payload_organ;
            op.ast_sha256 = compute_ast_sha256(op.ast);
            op.payload_sha256 = compute_organ_payload_sha256(op);
            op.code_bits = ast_bit_length(op.ast);
            op.birth_epoch = ev.epoch;
            op.birth_stage = ev.stage_name;
            st.organs.push_back(op);
            st.status_index.push_back({op.id, LifecycleState::Active, -1});
            if (ev.has_route_update) {
                bool found = false;
                for (auto& rt : st.routing_table) {
                    if (rt.task_idx == ev.target_task_idx) {
                        rt.active_organ_id = static_cast<int32_t>(op.id);
                        rt.updated_epoch = ev.epoch;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    st.routing_table.push_back({ev.target_task_idx, ev.target_task_name,
                                                static_cast<int32_t>(op.id), static_cast<int32_t>(op.id), ev.epoch});
                }
            }
            if (!ev.payload_provenance.event_id.empty()) st.provenance.push_back(ev.payload_provenance);
            break;
        }
        case EvolutionEventType::StructureRejected:
            if (!ev.payload_counterexample.event_id.empty()) st.counterexamples.push_back(ev.payload_counterexample);
            for (auto& a : st.algebras) {
                if (!ev.payload_algebra.id.empty() && a.id == ev.payload_algebra.id) a.status = "Falsified";
            }
            break;
        case EvolutionEventType::StructureSuperseded:
            for (auto& s : st.status_index) {
                if (static_cast<int32_t>(s.organ_id) == ev.target_organ_id) {
                    s.state = LifecycleState::Superseded;
                    s.superseded_by = ev.replacement_organ_id;
                }
            }
            if (ev.has_route_update) {
                for (auto& rt : st.routing_table) {
                    if (rt.task_idx == ev.target_task_idx) {
                        rt.active_organ_id = ev.replacement_organ_id;
                        rt.updated_epoch = ev.epoch;
                    }
                }
            }
            break;
        case EvolutionEventType::LearningPolicyChanged:
            st.learner = ev.payload_learner;
            break;
    }
}

enum class SurgeryKind : uint8_t {
    OrganKnockout             = 0,
    OrganRestoration          = 1,
    RandomKnockoutControl     = 2,
    ShamInterventionControl   = 3,
    LearningMechanismRollback = 4,
};

inline OrganomeState apply_causal_surgery_clone(const OrganomeState& src, SurgeryKind kind, uint32_t target_organ_id) {
    OrganomeState dst = src;
    if (kind == SurgeryKind::OrganKnockout || kind == SurgeryKind::RandomKnockoutControl) {
        for (auto& s : dst.status_index) {
            if (s.organ_id == target_organ_id) s.state = LifecycleState::KnockedOut;
        }
        for (auto& rt : dst.routing_table) {
            if (rt.active_organ_id == static_cast<int32_t>(target_organ_id)) rt.active_organ_id = -1;
        }
    } else if (kind == SurgeryKind::OrganRestoration) {
        for (auto& s : dst.status_index) {
            if (s.organ_id == target_organ_id && s.state == LifecycleState::KnockedOut) s.state = LifecycleState::Active;
        }
        for (auto& rt : dst.routing_table) {
            if (rt.active_organ_id == -1 && rt.fallback_organ_id == static_cast<int32_t>(target_organ_id)) {
                rt.active_organ_id = static_cast<int32_t>(target_organ_id);
            }
        }
    } else if (kind == SurgeryKind::ShamInterventionControl) {
        // Insert an unreferenced inert identity organ matching target node budget without altering routing
        OrganPayload sham;
        sham.id = static_cast<uint32_t>(dst.organs.size() + 100);
        sham.name = "sham_noop_control";
        sham.ast.root = sham.ast.add({AstOp::Lit, 0, CarrierTag::Int128, dst.learner.active_dsl_tier, -1, 0, {-1,-1,-1,-1}});
        sham.ast_sha256 = compute_ast_sha256(sham.ast);
        sham.payload_sha256 = compute_organ_payload_sha256(sham);
        sham.code_bits = ast_bit_length(sham.ast);
        dst.organs.push_back(sham);
        dst.status_index.push_back({sham.id, LifecycleState::Active, -1});
    } else if (kind == SurgeryKind::LearningMechanismRollback) {
        dst.learner = LearnerMechanismState{};
    }
    return dst;
}

} // namespace fn_exp
