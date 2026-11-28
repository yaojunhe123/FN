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
    uint32_t           epoch{0};
    std::string        stage_name;
    std::string        description;
    std::string        prev_state_sha256;
    std::string        post_state_sha256;

    OrganPayload          payload_organ{};
    ProofCertRecord       payload_cert{};
    LearnedLaw            payload_law{};
    AlgebraicObjectRecord payload_algebra{};
    QuotientSpaceRecord   payload_quotient{};
    CounterexampleRecord  payload_counterexample{};
    ProvenanceRecord      payload_provenance{};
    int32_t               target_organ_id{-1};
    int32_t               replacement_organ_id{-1};
    uint32_t              target_task_idx{0};
    std::string           target_task_name;
    LearnerMechanismState payload_learner{};
    bool                  has_route_update{false};
};

inline std::string compute_state_canonical_sha256(const OrganomeState& st) {
    BitWriter bw;
    encode_organome(bw, st, false);
    std::ostringstream os;
    os << st.constitution_sha256 << "|ep=" << st.epoch << "|stage=" << st.stage_name
       << "|bits=" << sha256_bytes(bw.bits().data(), bw.bits().size())
       << "|certs=" << st.proof_certs.size()
       << "|lin=" << st.lineage.size()
       << "|alg=" << st.algebras.size()
       << "|quot=" << st.quotients.size()
       << "|ce=" << st.counterexamples.size()
       << "|prov=" << st.provenance.size() << "|";
    for (const auto& o : st.organs) os << o.payload_sha256 << ";";
    for (const auto& c : st.proof_certs) os << c.cert_id << ":" << c.ast_sha256 << ";";
    for (const auto& a : st.algebras) os << a.id << ":" << a.status << ";";
    for (const auto& q : st.quotients) os << q.id << ";";
    for (const auto& ce : st.counterexamples) os << ce.event_id << ":" << ce.target_id << ";";
    return sha256_str(os.str());
}

inline void apply_evolution_event(OrganomeState& st, const EvolutionEvent& ev) {
    st.epoch = ev.epoch;
    if (!ev.stage_name.empty()) st.stage_name = ev.stage_name;

    switch (ev.type) {
        case EvolutionEventType::HypothesisCreated:
            st.algebras.push_back(ev.payload_algebra);
            break;
        case EvolutionEventType::CounterexampleFound:
            st.counterexamples.push_back(ev.payload_counterexample);
            break;
        case EvolutionEventType::QuotientCreated:
            st.quotients.push_back(ev.payload_quotient);
            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            break;
        case EvolutionEventType::ClosureDiscovered:
            st.algebras.push_back(ev.payload_algebra);
            if (!ev.payload_law.name.empty()) {
                LearnedLaw law = ev.payload_law;
                law.birth_epoch = ev.epoch;
                law.birth_event_id = ev.event_id;
                law.code_bits = ast_bit_length(law.guard_ast) + ast_bit_length(law.pattern_ast) + ast_bit_length(law.replacement_ast);
                st.laws.push_back(std::move(law));
            }
            break;
        case EvolutionEventType::OperatorSynthesized:
        case EvolutionEventType::OrganCommitted: {
            OrganPayload op = ev.payload_organ;
            op.birth_epoch = ev.epoch;
            op.birth_stage = ev.stage_name;
            op.birth_event_id = ev.event_id;
            op.ast_sha256 = compute_ast_sha256(op.ast);
            op.payload_sha256 = compute_organ_payload_sha256(op);
            op.code_bits = ast_bit_length(op.ast);
            st.organs.push_back(op);

            ActiveStatusEntry se;
            se.organ_id = op.id;
            se.state = LifecycleState::Active;
            se.superseded_by = -1;
            se.updated_epoch = ev.epoch;
            se.updated_by_event_id = ev.event_id;
            st.status_index.push_back(std::move(se));

            LineageEdge le;
            le.seq_no = static_cast<uint32_t>(st.lineage.size());
            le.event_id = ev.event_id;
            le.parent_organ_id = ev.target_organ_id;
            le.child_organ_id = static_cast<int32_t>(op.id);
            le.relation = "born";
            le.epoch = ev.epoch;
            st.lineage.push_back(std::move(le));

            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            if (ev.has_route_update) {
                bool found = false;
                for (auto& rt : st.routing_table) {
                    if (rt.task_idx == ev.target_task_idx) {
                        rt.fallback_organ_id = rt.active_organ_id;
                        rt.active_organ_id = static_cast<int32_t>(op.id);
                        rt.updated_epoch = ev.epoch;
                        rt.updated_by_event_id = ev.event_id;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    TaskRouteEntry rt;
                    rt.task_idx = ev.target_task_idx;
                    rt.task_name = ev.target_task_name;
                    rt.active_organ_id = static_cast<int32_t>(op.id);
                    rt.fallback_organ_id = -1;
                    rt.updated_epoch = ev.epoch;
                    rt.updated_by_event_id = ev.event_id;
                    st.routing_table.push_back(std::move(rt));
                }
            }
            break;
        }
        case EvolutionEventType::ProofAccepted: {
            ProofCertRecord pc = ev.payload_cert;
            pc.issued_epoch = ev.epoch;
            std::ostringstream cos;
            cos << pc.cert_id << "|" << pc.ast_sha256 << "|" << pc.semantic_cert
                << pc.safety_cert << pc.termination_cert << pc.resource_cert << "|" << pc.lean_theorem;
            pc.cert_sha256 = sha256_str(cos.str());
            st.proof_certs.push_back(std::move(pc));
            break;
        }
        case EvolutionEventType::StructureRejected:
            st.algebras.push_back(ev.payload_algebra);
            if (!ev.payload_counterexample.event_id.empty()) {
                st.counterexamples.push_back(ev.payload_counterexample);
            }
            break;
        case EvolutionEventType::StructureSuperseded: {
            if (ev.target_organ_id >= 0) {
                if (auto* se = st.find_status_mut(static_cast<uint32_t>(ev.target_organ_id))) {
                    se->state = LifecycleState::Superseded;
                    se->superseded_by = ev.replacement_organ_id;
                    se->updated_epoch = ev.epoch;
                    se->updated_by_event_id = ev.event_id;
                }
            }
            for (auto& rt : st.routing_table) {
                if (rt.task_idx == ev.target_task_idx) {
                    rt.fallback_organ_id = rt.active_organ_id;
                    rt.active_organ_id = ev.replacement_organ_id;
                    rt.updated_epoch = ev.epoch;
                    rt.updated_by_event_id = ev.event_id;
                }
            }
            LineageEdge le;
            le.seq_no = static_cast<uint32_t>(st.lineage.size());
            le.event_id = ev.event_id;
            le.parent_organ_id = ev.target_organ_id;
            le.child_organ_id = ev.replacement_organ_id;
            le.relation = "superseded_by";
            le.epoch = ev.epoch;
            st.lineage.push_back(std::move(le));
            break;
        }
        case EvolutionEventType::LearningPolicyChanged:
            st.learner = ev.payload_learner;
            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            break;
    }
}

struct EventReplayCheck {
    uint32_t    seq_no{0};
    std::string event_id;
    std::string type_name;
    bool        prev_hash_match{false};
    bool        post_hash_match{false};
    bool        kraft_ok{false};
    std::string actual_post_sha256;
};

inline std::vector<EventReplayCheck> verify_event_chain_replay(
    const OrganomeState& initial_s00,
    std::vector<EvolutionEvent>& events) {
    OrganomeState cur = initial_s00;
    std::vector<EventReplayCheck> checks;
    checks.reserve(events.size());

    for (auto& ev : events) {
        std::string pre_hash = compute_state_canonical_sha256(cur);
        bool pre_ok = (pre_hash == ev.prev_state_sha256);

        apply_evolution_event(cur, ev);
        std::string post_hash = compute_state_canonical_sha256(cur);
        bool post_ok = (post_hash == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(cur);

        checks.push_back(EventReplayCheck{
            ev.seq_no,
            ev.event_id,
            event_type_name(ev.type),
            pre_ok,
            post_ok,
            mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok,
            post_hash
        });
    }
    return checks;
}

} // namespace fn_exp
