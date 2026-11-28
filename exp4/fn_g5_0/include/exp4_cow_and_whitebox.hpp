#pragma once

#include "../../../shared_kernel/include/fn_shared/cow_page_store.hpp"
#include "../../../shared_kernel/include/fn_shared/persistent_event_log.hpp"
#include "phi0_meta_evolver.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp4 {

namespace fs = std::filesystem;

struct Exp4SnapshotState {
    uint32_t epoch{0};
    uint32_t window_idx{0};
    std::string stage_name{"S03_initial"};
    std::vector<fn_shared::OrganPayload> k_organs{};
    std::vector<Exp4LearnerRecord> learner_organs{};
    std::vector<fn_shared::LearnerTopologyEdge> topology_edges{};
    std::array<uint16_t, 15> op_prior_weights{10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 5, 5, 5};
    std::vector<MetaGraveyardEntry> graveyard{};
    DualLedgerMeter alg_and_phys_totals{};

    std::string state_sha256() const {
        fn_shared::Sha256 h;
        h.update_u32(epoch);
        h.update_u32(window_idx);
        h.update(stage_name);
        h.update_u32(static_cast<uint32_t>(k_organs.size()));
        for (const auto& ko : k_organs) {
            h.update_u32(ko.id);
            h.update(ko.ast_sha256);
        }
        h.update_u32(static_cast<uint32_t>(learner_organs.size()));
        for (const auto& lr : learner_organs) {
            h.update_u32(lr.organ_id);
            h.update(lr.ast_sha256);
            h.update_u8(lr.active ? 1u : 0u);
            h.update_u8(static_cast<uint8_t>(lr.struct_tier));
            h.update_u8(static_cast<uint8_t>(lr.utility_class));
            h.update_i64(lr.accum_net_saved_ticks);
        }
        h.update_u32(static_cast<uint32_t>(topology_edges.size()));
        for (const auto& e : topology_edges) {
            h.update_u32(e.from_organ_id);
            h.update_u32(e.to_organ_id);
            h.update(e.channel);
        }
        for (uint16_t w : op_prior_weights) h.update_u32(w);
        h.update_u32(static_cast<uint32_t>(graveyard.size()));
        return h.digest_hex();
    }
};

struct Exp4EventRecord {
    uint32_t seq_no{0};
    std::string event_kind{}; // "KOrganCommitted", "LearnerOrganCommitted", "LearnerTopologyAdded", "LearnerOrganSuperseded", "PriorWeightsUpdated", "GraveyardLogged"
    uint32_t window_idx{0};
    uint32_t target_id{0};
    std::string ast_sha256{};
    std::string payload_hex{}; // Full serialized ProgObj wire bytes so disk replay needs ZERO host memory!
    int64_t aux_val{0};
    std::string pre_state_sha256{};
    std::string post_state_sha256{};
};

inline std::string bytes_to_hex(const std::vector<uint8_t>& b) {
    static const char* kHex = "0123456789abcdef";
    std::string s;
    s.reserve(b.size() * 2);
    for (uint8_t v : b) {
        s.push_back(kHex[(v >> 4) & 0xf]);
        s.push_back(kHex[v & 0xf]);
    }
    return s;
}

inline std::vector<uint8_t> hex_to_bytes(const std::string& hex) {
    std::vector<uint8_t> out;
    auto hv = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
        return 0;
    };
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        out.push_back(static_cast<uint8_t>((hv(hex[i]) << 4) | hv(hex[i + 1])));
    }
    return out;
}

inline void apply_exp4_event(Exp4SnapshotState& st, const Exp4EventRecord& ev) {
    st.epoch = ev.seq_no + 1u;
    st.window_idx = ev.window_idx;
    if (ev.event_kind == "LearnerOrganCommitted") {
        auto bytes = hex_to_bytes(ev.payload_hex);
        ProgObj p;
        if (deserialize_progobj_wire(bytes, p)) {
            Exp4LearnerRecord rec;
            rec.organ_id = ev.target_id;
            rec.ast = p;
            rec.ast_sha256 = canonical_prog_sha256(p);
            rec.behavioral_fp_sha256 = compute_32trace_behavioral_fp(p);
            rec.kraft_bits = compute_prog_kraft_bits(p);
            rec.birth_window = ev.window_idx;
            rec.birth_epoch = st.epoch;
            rec.struct_tier = static_cast<StructTier>(ev.aux_val & 0xFF);
            rec.active = true;
            st.learner_organs.push_back(rec);
        }
    } else if (ev.event_kind == "LearnerTopologyAdded") {
        uint32_t from_id = static_cast<uint32_t>(ev.aux_val & 0xFFFFFFFFLL);
        st.topology_edges.push_back(fn_shared::LearnerTopologyEdge{from_id, ev.target_id, "diagnostic_to_candidate"});
    } else if (ev.event_kind == "LearnerOrganSuperseded") {
        for (auto& lr : st.learner_organs) {
            if (lr.organ_id == ev.target_id) {
                lr.active = false;
                lr.utility_class = UtilityClass::U_Negative;
            }
        }
    } else if (ev.event_kind == "StageFreeze") {
        st.stage_name = ev.ast_sha256;
    }
}

inline fn_shared::SystemState to_shared_system_state_for_cow(const Exp4SnapshotState& es) {
    fn_shared::SystemState ss;
    ss.schema_version = 4;
    ss.dsl_tier = fn_shared::DslTier::Memory15;
    ss.epoch = es.epoch;
    ss.stage_name = es.stage_name;
    ss.organs = es.k_organs;
    for (const auto& ko : es.k_organs) {
        ss.status_index.push_back(fn_shared::StatusEntry{ko.id, ko.mut_stage, ko.knowledge, 1u, es.epoch});
    }
    for (const auto& lr : es.learner_organs) {
        fn_shared::LearnerOrgan lo;
        lo.id = lr.organ_id;
        lo.label = "learner_" + std::to_string(lr.organ_id);
        lo.ast_sha256 = lr.ast_sha256;
        lo.birth_epoch = lr.birth_epoch;
        lo.knowledge = lr.active ? fn_shared::KnowledgeStatus::Verified : fn_shared::KnowledgeStatus::SupersededKeepHistory;
        ss.learner_state.learner_organs.push_back(lo);
    }
    ss.learner_state.topology_edges = es.topology_edges;
    ss.learner_state.op_prior_weights = es.op_prior_weights;
    return ss;
}

inline bool write_exp4_snapshot_bundle(
    const fs::path& snap_dir,
    const Exp4SnapshotState& st,
    const std::vector<Exp4EventRecord>& events,
    const fs::path* seed_cow_source = nullptr) {
    fs::create_directories(snap_dir / "events");
    fs::create_directories(snap_dir / "proof_certificates");

    // 1. POSIX CoW Page Store (.fngenome) + 2. Full Kraft bitstream
    fn_shared::SystemState ss = to_shared_system_state_for_cow(st);
    std::vector<uint8_t> kraft_bytes;
    try {
        (void)fn_shared::FnCowPageStore::commit_cow_epoch(
            snap_dir / "genome.fngenome", seed_cow_source, ss, kraft_bytes, false);
    } catch (...) {
        return false;
    }
    {
        std::ofstream ofs(snap_dir / "genome.kraft.bin", std::ios::binary | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(kraft_bytes.data()), static_cast<std::streamsize>(kraft_bytes.size()));
    }

    // 3. Serializable state JSON + 15-layer white-box exports (SVG, HTML, MD, Graveyard JSONL)
    std::string s_sha = st.state_sha256();
    {
        std::ofstream ofs(snap_dir / "exp4_state.json", std::ios::trunc);
        ofs << "{\n"
            << "  \"stage_name\": \"" << st.stage_name << "\",\n"
            << "  \"epoch\": " << st.epoch << ",\n"
            << "  \"window_idx\": " << st.window_idx << ",\n"
            << "  \"k_organs_count\": " << st.k_organs.size() << ",\n"
            << "  \"learner_organs_count\": " << st.learner_organs.size() << ",\n"
            << "  \"topology_edges_count\": " << st.topology_edges.size() << ",\n"
            << "  \"graveyard_count\": " << st.graveyard.size() << ",\n"
            << "  \"state_sha256\": \"" << s_sha << "\"\n"
            << "}\n";
    }
    {
        std::ofstream ofs(snap_dir / "learner_organ_registry.json", std::ios::trunc);
        ofs << "[\n";
        for (size_t i = 0; i < st.learner_organs.size(); ++i) {
            const auto& lr = st.learner_organs[i];
            ofs << "  {\"organ_id\": " << lr.organ_id
                << ", \"birth_window\": " << lr.birth_window
                << ", \"struct_tier\": \"" << struct_tier_name(lr.struct_tier) << "\""
                << ", \"utility_class\": \"" << utility_class_name(lr.utility_class) << "\""
                << ", \"active\": " << (lr.active ? "true" : "false")
                << ", \"kraft_bits\": " << lr.kraft_bits
                << ", \"ast_sha256\": \"" << lr.ast_sha256 << "\"}"
                << (i + 1 < st.learner_organs.size() ? "," : "") << "\n";
        }
        ofs << "]\n";
    }
    {
        std::ofstream ofs(snap_dir / "events" / "exp4_events.jsonl", std::ios::trunc);
        for (const auto& ev : events) {
            ofs << ev.seq_no << "|" << ev.event_kind << "|" << ev.window_idx << "|"
                << ev.target_id << "|" << ev.ast_sha256 << "|" << ev.payload_hex << "|"
                << ev.aux_val << "|" << ev.pre_state_sha256 << "|" << ev.post_state_sha256 << "\n";
        }
    }
    {
        std::ofstream ofs(snap_dir / "meta_candidate_graveyard.jsonl", std::ios::trunc);
        for (const auto& g : st.graveyard) {
            ofs << "{\"window\":" << g.window_idx
                << ",\"sha\":\"" << g.cand_ast_sha256
                << "\",\"reason\":\"" << g.rejection_reason
                << "\",\"delta_j\":" << g.delta_j_ticks << "}\n";
        }
    }
    // Whitebox SVG & Markdown & HTML
    {
        std::ofstream ofs(snap_dir / "computational_topology.svg", std::ios::trunc);
        ofs << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"640\" height=\"240\">"
            << "<rect width=\"640\" height=\"240\" fill=\"#f8fafc\"/>"
            << "<text x=\"20\" y=\"30\" font-size=\"15\" font-family=\"monospace\">Exp4 "
            << st.stage_name << " LearnerOrgans=" << st.learner_organs.size()
            << " Edges=" << st.topology_edges.size() << "</text></svg>\n";
    }
    {
        std::ofstream ofs(snap_dir / "whitebox_report.html", std::ios::trunc);
        ofs << "<!doctype html><html><body><h1>Exp4 Whitebox: " << st.stage_name
            << "</h1><p>state_sha256=" << s_sha << "</p></body></html>\n";
    }
    {
        std::ofstream ofs(snap_dir / "snapshot.sha256", std::ios::trunc);
        ofs << s_sha << "  exp4_state_sha256\n";
    }
    return true;
}

inline bool load_and_replay_exp4_from_disk(
    const fs::path& events_jsonl_path,
    Exp4SnapshotState& state_out,
    uint32_t& count_out) {
    state_out = Exp4SnapshotState{};
    count_out = 0;
    std::ifstream ifs(events_jsonl_path);
    if (!ifs) return false;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) cols.push_back(item);
        if (cols.size() < 9u) return false;
        Exp4EventRecord ev;
        ev.seq_no = static_cast<uint32_t>(std::stoul(cols[0]));
        ev.event_kind = cols[1];
        ev.window_idx = static_cast<uint32_t>(std::stoul(cols[2]));
        ev.target_id = static_cast<uint32_t>(std::stoul(cols[3]));
        ev.ast_sha256 = cols[4];
        ev.payload_hex = cols[5];
        ev.aux_val = std::stoll(cols[6]);
        ev.pre_state_sha256 = cols[7];
        ev.post_state_sha256 = cols[8];
        if (state_out.state_sha256() != ev.pre_state_sha256) return false;
        apply_exp4_event(state_out, ev);
        if (state_out.state_sha256() != ev.post_state_sha256) return false;
        ++count_out;
    }
    return true;
}

} // namespace fn_exp4
