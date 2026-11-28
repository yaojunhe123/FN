#pragma once

#include "cow_page_store.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

enum class EventType : uint8_t {
    OrganBirth          = 0,
    OrganOssified       = 1,
    OrganSuperseded     = 2,
    LawLearned          = 3,
    LawBoundaryAdded    = 4,
    AlgebraRegistered   = 5,
    QuotientRegistered  = 6,
    CertAttached        = 7,
    CounterexampleAdded = 8,
    RouteUpdated        = 9,
    RngSearchAdvanced   = 10,
    LearnerEvolved      = 11,
    CrossDomainMerged   = 12,
    TransferBound       = 13,
};

inline const char* event_type_name(EventType t) noexcept {
    switch (t) {
        case EventType::OrganBirth: return "OrganBirth";
        case EventType::OrganOssified: return "OrganOssified";
        case EventType::OrganSuperseded: return "OrganSuperseded";
        case EventType::LawLearned: return "LawLearned";
        case EventType::LawBoundaryAdded: return "LawBoundaryAdded";
        case EventType::AlgebraRegistered: return "AlgebraRegistered";
        case EventType::QuotientRegistered: return "QuotientRegistered";
        case EventType::CertAttached: return "CertAttached";
        case EventType::CounterexampleAdded: return "CounterexampleAdded";
        case EventType::RouteUpdated: return "RouteUpdated";
        case EventType::RngSearchAdvanced: return "RngSearchAdvanced";
        case EventType::LearnerEvolved: return "LearnerEvolved";
        case EventType::CrossDomainMerged: return "CrossDomainMerged";
        case EventType::TransferBound: return "TransferBound";
    }
    return "Unknown";
}

struct EvolutionEvent {
    uint32_t seq_no{0};
    std::string event_id{};
    EventType type{EventType::OrganBirth};
    uint32_t target_id{0};
    std::string stage_name{};
    std::string prev_state_sha256{};
    std::string post_state_sha256{};

    // Typed full payloads so disk replay alone reconstructs every micro-state!
    OrganPayload organ{};
    LearnedLaw law{};
    AlgebraRecord algebra{};
    QuotientRecord quotient{};
    FourCertRecord cert{};
    CounterexampleRecord counterexample{};
    ProvenanceRecord provenance{};
    bool has_provenance{false};

    RoutingEntry route{};
    RngStateRecord rng_state{};
    SearchStateRecord search_state{};
    LearnerStateRecord learner_state{};
    CrossDomainMergeRecord cross_merge{};
    TransferBindingRecord transfer_binding{};
};

inline void encode_event(BitWriter& bw, const EvolutionEvent& ev) {
    bw.push_nat0(ev.seq_no);
    bw.push_string(ev.event_id);
    bw.push_uint(static_cast<uint64_t>(ev.type), 5u);
    bw.push_nat0(ev.target_id);
    bw.push_string(ev.stage_name);
    bw.push_string(ev.prev_state_sha256);
    bw.push_string(ev.post_state_sha256);

    bw.push_bool(ev.has_provenance);
    if (ev.has_provenance) {
        bw.push_nat0(ev.provenance.seq_no);
        bw.push_string(ev.provenance.artifact_kind);
        bw.push_nat0(ev.provenance.artifact_id);
        bw.push_string(ev.provenance.origin);
        bw.push_string(ev.provenance.evidence_sha256);
    }

    switch (ev.type) {
        case EventType::OrganBirth:
            encode_organ_payload(bw, ev.organ);
            break;
        case EventType::OrganOssified:
        case EventType::OrganSuperseded:
            break;
        case EventType::LawLearned:
            encode_law(bw, ev.law);
            break;
        case EventType::LawBoundaryAdded:
            bw.push_string(ev.law.name);
            encode_ast(bw, ev.law.guard_ast);
            break;
        case EventType::AlgebraRegistered:
            bw.push_nat0(ev.algebra.id);
            bw.push_string(ev.algebra.name);
            bw.push_string(ev.algebra.carrier_name);
            bw.push_u64_exact(ev.algebra.modulus);
            bw.push_nat0(ev.algebra.axioms.size());
            for (const auto& ax : ev.algebra.axioms) bw.push_string(ax);
            bw.push_bool(ev.algebra.verified_in_lean);
            bw.push_string(ev.algebra.lean_theorem);
            bw.push_nat0(ev.algebra.source_organs.size());
            for (uint32_t x : ev.algebra.source_organs) bw.push_nat0(x);
            break;
        case EventType::QuotientRegistered:
            bw.push_nat0(ev.quotient.id);
            bw.push_string(ev.quotient.name);
            bw.push_string(ev.quotient.projection_desc);
            bw.push_string(ev.quotient.induced_dynamics_desc);
            bw.push_string(ev.quotient.observable_desc);
            bw.push_bool(ev.quotient.non_trivial);
            bw.push_bool(ev.quotient.surjective);
            bw.push_nat0(ev.quotient.cert_labels.size());
            for (const auto& lbl : ev.quotient.cert_labels) bw.push_string(lbl);
            bw.push_nat0(ev.quotient.bound_organ_id);
            bw.push_string(ev.quotient.lean_theorem);
            break;
        case EventType::CertAttached:
            bw.push_nat0(ev.cert.organ_id);
            bw.push_string(ev.cert.target_ast_sha256);
            bw.push_uint(static_cast<uint64_t>(ev.cert.semantic), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.safety), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.termination), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.resource), 2u);
            bw.push_string(ev.cert.lean_theorem);
            bw.push_nat0(ev.cert.max_nodes_checked);
            bw.push_nat0(ev.cert.max_ticks_bound);
            bw.push_nat0(ev.cert.multiset_tags.size());
            for (const auto& t : ev.cert.multiset_tags) bw.push_string(t);
            break;
        case EventType::CounterexampleAdded:
            bw.push_nat0(ev.counterexample.id);
            bw.push_nat0(ev.counterexample.law_or_organ_id);
            bw.push_string(ev.counterexample.description);
            bw.push_nat0(ev.counterexample.witness_inputs.size());
            for (int64_t w : ev.counterexample.witness_inputs) bw.push_int64(w);
            bw.push_string(ev.counterexample.expected_str);
            bw.push_string(ev.counterexample.observed_str);
            bw.push_bool(ev.counterexample.resolved);
            break;
        case EventType::RouteUpdated:
            bw.push_nat0(ev.route.task_id);
            bw.push_int64(ev.route.organ_id);
            bw.push_nat0(ev.route.updated_epoch);
            break;
        case EventType::RngSearchAdvanced:
            bw.push_u64_exact(ev.rng_state.seed);
            bw.push_u64_exact(ev.rng_state.s0);
            bw.push_u64_exact(ev.rng_state.s1);
            bw.push_nat0(ev.rng_state.draws);
            bw.push_nat0(ev.search_state.frontier_size);
            bw.push_nat0(ev.search_state.hypotheses_tested);
            bw.push_nat0(ev.search_state.active_max_nodes);
            bw.push_nat0(ev.search_state.active_lambda);
            bw.push_nat0(ev.search_state.frontier_items.size());
            for (const auto& fi : ev.search_state.frontier_items) bw.push_string(fi);
            break;
        case EventType::LearnerEvolved:
            bw.push_uint(ev.learner_state.learner_stage, 6u);
            bw.push_u64_exact(ev.learner_state.probe_mask);
            bw.push_nat0(ev.learner_state.total_steps);
            bw.push_nat0(ev.learner_state.mdl_bits_budget);
            bw.push_string(ev.learner_state.active_policy);
            break;
        case EventType::CrossDomainMerged:
            bw.push_nat0(ev.cross_merge.parent_schema_id);
            bw.push_nat0(ev.cross_merge.parent_a_id);
            bw.push_nat0(ev.cross_merge.parent_b_id);
            bw.push_string(ev.cross_merge.unified_ast_sha256);
            bw.push_nat0(ev.cross_merge.num_holes);
            bw.push_nat0(ev.cross_merge.type_var_count);
            bw.push_string(ev.cross_merge.lean_theorem);
            break;
        case EventType::TransferBound:
            bw.push_nat0(ev.transfer_binding.schema_id);
            bw.push_nat0(ev.transfer_binding.target_organ_id);
            bw.push_string(ev.transfer_binding.target_carrier);
            bw.push_u64_exact(ev.transfer_binding.target_modulus);
            bw.push_nat0(ev.transfer_binding.adapter_bits);
            bw.push_nat0(ev.transfer_binding.adapter_ticks);
            bw.push_string(ev.transfer_binding.mode_name);
            bw.push_bool(ev.transfer_binding.verified);
            break;
    }
}

inline EvolutionEvent decode_event(BitReader& br) {
    EvolutionEvent ev;
    ev.seq_no = static_cast<uint32_t>(br.read_nat0());
    ev.event_id = br.read_string();
    ev.type = static_cast<EventType>(br.read_uint(5u));
    ev.target_id = static_cast<uint32_t>(br.read_nat0());
    ev.stage_name = br.read_string();
    ev.prev_state_sha256 = br.read_string();
    ev.post_state_sha256 = br.read_string();

    ev.has_provenance = br.read_bool();
    if (ev.has_provenance) {
        ev.provenance.seq_no = static_cast<uint32_t>(br.read_nat0());
        ev.provenance.artifact_kind = br.read_string();
        ev.provenance.artifact_id = static_cast<uint32_t>(br.read_nat0());
        ev.provenance.origin = br.read_string();
        ev.provenance.evidence_sha256 = br.read_string();
    }

    switch (ev.type) {
        case EventType::OrganBirth:
            ev.organ = decode_organ_payload(br);
            break;
        case EventType::OrganOssified:
        case EventType::OrganSuperseded:
            break;
        case EventType::LawLearned:
            ev.law = decode_law(br);
            break;
        case EventType::LawBoundaryAdded:
            ev.law.name = br.read_string();
            ev.law.guard_ast = decode_ast(br);
            break;
        case EventType::AlgebraRegistered: {
            ev.algebra.id = static_cast<uint32_t>(br.read_nat0());
            ev.algebra.name = br.read_string();
            ev.algebra.carrier_name = br.read_string();
            ev.algebra.modulus = br.read_u64_exact();
            uint64_t nx = br.read_nat0();
            ev.algebra.axioms.resize(static_cast<size_t>(nx));
            for (uint64_t j = 0u; j < nx; ++j) ev.algebra.axioms[static_cast<size_t>(j)] = br.read_string();
            ev.algebra.verified_in_lean = br.read_bool();
            ev.algebra.lean_theorem = br.read_string();
            uint64_t ns = br.read_nat0();
            ev.algebra.source_organs.resize(static_cast<size_t>(ns));
            for (uint64_t j = 0u; j < ns; ++j) ev.algebra.source_organs[static_cast<size_t>(j)] = static_cast<uint32_t>(br.read_nat0());
            break;
        }
        case EventType::QuotientRegistered: {
            ev.quotient.id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.name = br.read_string();
            ev.quotient.projection_desc = br.read_string();
            ev.quotient.induced_dynamics_desc = br.read_string();
            ev.quotient.observable_desc = br.read_string();
            ev.quotient.non_trivial = br.read_bool();
            ev.quotient.surjective = br.read_bool();
            uint64_t ncl = br.read_nat0();
            ev.quotient.cert_labels.resize(static_cast<size_t>(ncl));
            for (uint64_t j = 0u; j < ncl; ++j) ev.quotient.cert_labels[static_cast<size_t>(j)] = br.read_string();
            ev.quotient.bound_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.lean_theorem = br.read_string();
            break;
        }
        case EventType::CertAttached: {
            ev.cert.organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.cert.target_ast_sha256 = br.read_string();
            ev.cert.semantic = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.safety = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.termination = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.resource = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.lean_theorem = br.read_string();
            ev.cert.max_nodes_checked = br.read_nat0();
            ev.cert.max_ticks_bound = br.read_nat0();
            uint64_t nmt = br.read_nat0();
            ev.cert.multiset_tags.resize(static_cast<size_t>(nmt));
            for (uint64_t j = 0u; j < nmt; ++j) ev.cert.multiset_tags[static_cast<size_t>(j)] = br.read_string();
            break;
        }
        case EventType::CounterexampleAdded: {
            ev.counterexample.id = static_cast<uint32_t>(br.read_nat0());
            ev.counterexample.law_or_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.counterexample.description = br.read_string();
            uint64_t nw = br.read_nat0();
            ev.counterexample.witness_inputs.resize(static_cast<size_t>(nw));
            for (uint64_t j = 0u; j < nw; ++j) ev.counterexample.witness_inputs[static_cast<size_t>(j)] = br.read_int64();
            ev.counterexample.expected_str = br.read_string();
            ev.counterexample.observed_str = br.read_string();
            ev.counterexample.resolved = br.read_bool();
            break;
        }
        case EventType::RouteUpdated:
            ev.route.task_id = static_cast<uint32_t>(br.read_nat0());
            ev.route.organ_id = static_cast<int32_t>(br.read_int64());
            ev.route.updated_epoch = static_cast<uint32_t>(br.read_nat0());
            break;
        case EventType::RngSearchAdvanced: {
            ev.rng_state.seed = br.read_u64_exact();
            ev.rng_state.s0 = br.read_u64_exact();
            ev.rng_state.s1 = br.read_u64_exact();
            ev.rng_state.draws = br.read_nat0();
            ev.search_state.frontier_size = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.hypotheses_tested = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.active_max_nodes = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.active_lambda = static_cast<uint32_t>(br.read_nat0());
            uint64_t nfi = br.read_nat0();
            ev.search_state.frontier_items.resize(static_cast<size_t>(nfi));
            for (uint64_t j = 0u; j < nfi; ++j) ev.search_state.frontier_items[static_cast<size_t>(j)] = br.read_string();
            break;
        }
        case EventType::LearnerEvolved:
            ev.learner_state.learner_stage = static_cast<uint8_t>(br.read_uint(6u));
            ev.learner_state.probe_mask = static_cast<uint32_t>(br.read_u64_exact());
            ev.learner_state.total_steps = br.read_nat0();
            ev.learner_state.mdl_bits_budget = br.read_nat0();
            ev.learner_state.active_policy = br.read_string();
            break;
        case EventType::CrossDomainMerged:
            ev.cross_merge.parent_schema_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.parent_a_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.parent_b_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.unified_ast_sha256 = br.read_string();
            ev.cross_merge.num_holes = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.type_var_count = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.lean_theorem = br.read_string();
            break;
        case EventType::TransferBound:
            ev.transfer_binding.schema_id = static_cast<uint32_t>(br.read_nat0());
            ev.transfer_binding.target_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.transfer_binding.target_carrier = br.read_string();
            ev.transfer_binding.target_modulus = br.read_u64_exact();
            ev.transfer_binding.adapter_bits = br.read_nat0();
            ev.transfer_binding.adapter_ticks = br.read_nat0();
            ev.transfer_binding.mode_name = br.read_string();
            ev.transfer_binding.verified = br.read_bool();
            break;
        default:
            throw std::runtime_error("Unknown EventType in binary stream");
    }
    return ev;
}

inline void apply_evolution_event(SystemState& s, const EvolutionEvent& ev) {
    ++s.epoch;
    if (!ev.stage_name.empty()) s.stage_name = ev.stage_name;
    switch (ev.type) {
        case EventType::OrganBirth: {
            OrganPayload o = ev.organ;
            o.ast_sha256 = canonical_ast_sha256(o.ast);
            s.organs.push_back(o);
            s.status_index.push_back({o.id, o.mut_stage, o.knowledge, 1u, s.epoch});
            break;
        }
        case EventType::OrganOssified: {
            for (auto& o : s.organs) if (o.id == ev.target_id) o.mut_stage = MutStage::Ossified;
            for (auto& se : s.status_index) {
                if (se.organ_id == ev.target_id) {
                    se.mut_stage = MutStage::Ossified;
                    se.updated_epoch = s.epoch;
                }
            }
            break;
        }
        case EventType::OrganSuperseded: {
            for (auto& o : s.organs) {
                if (o.id == ev.target_id) {
                    o.mut_stage = MutStage::Superseded;
                    o.knowledge = KnowledgeStatus::SupersededKeepHistory;
                    o.topo = TopoKind::Superseded;
                }
            }
            for (auto& se : s.status_index) {
                if (se.organ_id == ev.target_id) {
                    se.mut_stage = MutStage::Superseded;
                    se.knowledge = KnowledgeStatus::SupersededKeepHistory;
                    se.active_flag = 0u;
                    se.updated_epoch = s.epoch;
                }
            }
            break;
        }
        case EventType::LawLearned: {
            s.laws.push_back(ev.law);
            break;
        }
        case EventType::LawBoundaryAdded: {
            for (auto& l : s.laws) {
                if (l.id == ev.target_id) {
                    if (!ev.law.name.empty()) l.name = ev.law.name;
                    l.guard_ast = ev.law.guard_ast;
                }
            }
            break;
        }
        case EventType::AlgebraRegistered: {
            s.algebras.push_back(ev.algebra);
            break;
        }
        case EventType::QuotientRegistered: {
            s.quotients.push_back(ev.quotient);
            break;
        }
        case EventType::CertAttached: {
            s.certs.push_back(ev.cert);
            break;
        }
        case EventType::CounterexampleAdded: {
            s.counterexamples.push_back(ev.counterexample);
            break;
        }
        case EventType::RouteUpdated: {
            bool found = false;
            for (auto& r : s.routing_table) {
                if (r.task_id == ev.route.task_id) {
                    r.organ_id = ev.route.organ_id;
                    r.updated_epoch = s.epoch;
                    found = true;
                    break;
                }
            }
            if (!found) {
                RoutingEntry re = ev.route;
                re.updated_epoch = s.epoch;
                s.routing_table.push_back(re);
            }
            break;
        }
        case EventType::RngSearchAdvanced: {
            s.rng_state = ev.rng_state;
            s.search_state = ev.search_state;
            break;
        }
        case EventType::LearnerEvolved: {
            s.learner_state = ev.learner_state;
            break;
        }
        case EventType::CrossDomainMerged: {
            s.cross_domain_merges.push_back(ev.cross_merge);
            break;
        }
        case EventType::TransferBound: {
            s.transfer_bindings.push_back(ev.transfer_binding);
            break;
        }
    }
    if (ev.has_provenance) s.provenance.push_back(ev.provenance);
}

struct ReplayStepCheck {
    uint32_t seq_no{0};
    std::string event_id{};
    std::string type_name{};
    bool prev_hash_match{false};
    bool post_hash_match{false};
    bool kraft_ok{false};
    std::string actual_post_sha256{};
};

struct DiskReplayResult {
    bool all_ok{false};
    std::vector<ReplayStepCheck> steps{};
    SystemState final_state{};
    std::string error{};
};

inline void write_full_event_stream_jsonl(
    const std::filesystem::path& path,
    const std::vector<EvolutionEvent>& events) {
    std::ostringstream evs;
    for (const auto& ev : events) {
        BitWriter bw;
        encode_event(bw, ev);
        std::vector<uint8_t> packed = pack_kraft_bits(bw.bits);
        std::string payload_hex = bytes_to_hex(packed);
        evs << "{\"seq\": " << ev.seq_no
            << ", \"id\": \"" << escape_json(ev.event_id)
            << "\", \"type\": \"" << event_type_name(ev.type)
            << "\", \"prev\": \"" << ev.prev_state_sha256
            << "\", \"post\": \"" << ev.post_state_sha256
            << "\", \"payload_kraft_hex\": \"" << payload_hex << "\"}\n";
    }
    write_text_file(path, evs.str());
}

inline std::string extract_json_string_field(const std::string& line, const std::string& key) {
    std::string pat = "\"" + key + "\"";
    size_t p = line.find(pat);
    if (p == std::string::npos) return "";
    size_t colon = line.find(':', p + pat.size());
    if (colon == std::string::npos) return "";
    size_t q1 = line.find('"', colon + 1);
    if (q1 == std::string::npos) return "";
    size_t q2 = q1 + 1;
    while (q2 < line.size()) {
        if (line[q2] == '\\') { q2 += 2; continue; }
        if (line[q2] == '"') break;
        ++q2;
    }
    if (q2 >= line.size()) return "";
    return line.substr(q1 + 1, q2 - q1 - 1);
}

inline DiskReplayResult replay_from_disk_only(
    const std::filesystem::path& s00_dir,
    const std::filesystem::path& event_jsonl_path,
    uint64_t constitution_bits,
    int stop_after_n = -1) {
    DiskReplayResult out;
    ColdImageInspectResult cold = FnCowPageStore::verify_and_extract_cold_image(s00_dir / "genome.fngenome");
    if (!cold.valid) {
        out.error = "Cold S00 .fngenome invalid: " + cold.error_reason;
        return out;
    }
    SystemState st;
    try {
        auto bits = unpack_kraft_bits(cold.extracted_kraft_bytes);
        BitReader br(bits);
        st = decode_system_state(br);
    } catch (const std::exception& ex) {
        out.error = std::string("S00 state decode failed: ") + ex.what();
        return out;
    }

    if (!std::filesystem::exists(event_jsonl_path)) {
        out.final_state = st;
        out.all_ok = true;
        return out;
    }

    std::string text = read_text_file(event_jsonl_path);
    std::istringstream iss(text);
    std::string line;
    int idx = 0;
    bool ok = true;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        if (stop_after_n >= 0 && idx >= stop_after_n) break;
        std::string hex = extract_json_string_field(line, "payload_kraft_hex");
        std::vector<uint8_t> packed;
        if (hex.empty() || !hex_to_bytes(hex, packed)) {
            out.error = "Missing or invalid payload_kraft_hex at event line " + std::to_string(idx);
            out.all_ok = false;
            return out;
        }
        EvolutionEvent ev;
        try {
            auto bits = unpack_kraft_bits(packed);
            BitReader br(bits);
            ev = decode_event(br);
            if (br.pos != bits.size()) {
                out.error = "Trailing bytes in decoded event at seq " + std::to_string(idx);
                out.all_ok = false;
                return out;
            }
        } catch (const std::exception& ex) {
            out.error = std::string("Event decode failed: ") + ex.what();
            out.all_ok = false;
            return out;
        }

        std::string prev_actual = compute_state_canonical_sha256(st);
        bool prev_ok = (prev_actual == ev.prev_state_sha256);
        apply_evolution_event(st, ev);
        std::string post_actual = compute_state_canonical_sha256(st);
        bool post_ok = (post_actual == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(st, constitution_bits);
        bool kraft_ok = mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok;
        if (!prev_ok || !post_ok || !kraft_ok) ok = false;

        out.steps.push_back({
            ev.seq_no, ev.event_id, event_type_name(ev.type),
            prev_ok, post_ok, kraft_ok, post_actual
        });
        ++idx;
    }
    out.all_ok = ok;
    out.final_state = std::move(st);
    return out;
}

} // namespace fn_shared
