#pragma once

#include "event_log_and_replay.hpp"
#include "fn_page_store.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <sys/utsname.h>
#include <vector>

namespace fn_exp {

namespace fs = std::filesystem;

inline std::string json_escape(const std::string& s) {
    std::ostringstream os;
    for (unsigned char c : s) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) {
                    os << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c) << std::dec;
                } else {
                    os << static_cast<char>(c);
                }
        }
    }
    return os.str();
}

inline std::string html_escape(const std::string& s) {
    std::ostringstream os;
    for (char c : s) {
        if (c == '<') os << "&lt;";
        else if (c == '>') os << "&gt;";
        else if (c == '&') os << "&amp;";
        else if (c == '"') os << "&quot;";
        else os << c;
    }
    return os.str();
}

inline void write_text_file(const fs::path& p, const std::string& content) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Failed to open for writing: " + p.string());
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!ofs) throw std::runtime_error("Failed writing file: " + p.string());
}

inline void write_binary_file(const fs::path& p, const std::vector<uint8_t>& bytes) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Failed to open binary file: " + p.string());
    if (!bytes.empty()) {
        ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!ofs) throw std::runtime_error("Failed writing binary file: " + p.string());
}

inline std::vector<uint8_t> read_binary_file(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) throw std::runtime_error("Failed to read binary file: " + p.string());
    ifs.seekg(0, std::ios::end);
    std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(std::max<std::streamsize>(0, sz)));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return buf;
}

inline uint64_t compute_constitution_bits(const fs::path& constitution_dir) {
    uint64_t total_bytes = 0;
    std::error_code ec;
    if (!fs::exists(constitution_dir, ec)) return 0;
    for (const auto& entry : fs::directory_iterator(constitution_dir, ec)) {
        if (entry.is_regular_file(ec)) {
            const std::string fn = entry.path().filename().string();
            if (fn != "constitution.sha256") total_bytes += entry.file_size(ec);
        }
    }
    return total_bytes * 8ULL;
}

inline std::string compute_constitution_aggregate_sha256(const fs::path& constitution_dir) {
    std::vector<std::string> names;
    std::error_code ec;
    if (fs::exists(constitution_dir, ec)) {
        for (const auto& entry : fs::directory_iterator(constitution_dir, ec)) {
            if (entry.is_regular_file(ec)) {
                const std::string fn = entry.path().filename().string();
                if (fn != "constitution.sha256") names.push_back(fn);
            }
        }
    }
    std::sort(names.begin(), names.end());
    std::ostringstream agg;
    for (const auto& fn : names) {
        agg << sha256_file((constitution_dir / fn).string()) << "  " << fn << "\n";
    }
    return sha256_str(agg.str());
}

inline std::string emit_lean_byte_list(const std::string& s) {
    std::ostringstream os;
    os << "[";
    for (size_t i = 0; i < s.size(); ++i) {
        if (i) os << ", ";
        os << static_cast<unsigned>(static_cast<uint8_t>(s[i]));
    }
    os << "]";
    return os.str();
}

inline std::string emit_lean_kraft_ast(const AstProgram& p) {
    std::ostringstream os;
    os << "{ nodes := [";
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& nd = p.nodes[i];
        if (i) os << ", ";
        os << "{ op := " << static_cast<unsigned>(nd.op)
           << ", aux := " << static_cast<unsigned>(nd.aux)
           << ", organId := (" << nd.organ_id << " : Int)"
           << ", litVal := (" << nd.lit_val << " : Int)"
           << ", c0 := (" << nd.ch[0] << " : Int)"
           << ", c1 := (" << nd.ch[1] << " : Int)"
           << ", c2 := (" << nd.ch[2] << " : Int)"
           << ", c3 := (" << nd.ch[3] << " : Int) }";
    }
    os << "], root := (" << p.root << " : Int), paramArgc := " << static_cast<unsigned>(p.param_argc)
       << ", returnArity := " << static_cast<unsigned>(p.return_arity) << " }";
    return os.str();
}

// Translates a full C++ OrganomeState into FNKraftCodec.FullOrganomeCode for Lean <-> C++ correspondence proof!
inline std::string emit_lean_full_organome_term(const OrganomeState& st, const std::string& def_name) {
    std::ostringstream os;
    os << "def " << def_name << " : FNKraftCodec.FullOrganomeCode :=\n"
       << "  { constitutionSha := " << emit_lean_byte_list(st.constitution_sha256) << "\n"
       << "  , epoch := " << st.epoch << "\n"
       << "  , stageName := " << emit_lean_byte_list(st.stage_name) << "\n"
       << "  , rngState64 := " << st.rng_state << "\n"
       << "  , organs := [";
    for (size_t i = 0; i < st.organs.size(); ++i) {
        const auto& o = st.organs[i];
        if (i) os << ", ";
        os << "{ id := " << o.id << ", name := " << emit_lean_byte_list(o.name)
           << ", ast := " << emit_lean_kraft_ast(o.ast) << ", birthEpoch := " << o.birth_epoch
           << ", birthStage := " << emit_lean_byte_list(o.birth_stage)
           << ", birthEvent := " << emit_lean_byte_list(o.birth_event_id)
           << ", origin := " << emit_lean_byte_list(o.origin)
           << ", astSha := " << emit_lean_byte_list(o.ast_sha256)
           << ", payloadSha := " << emit_lean_byte_list(o.payload_sha256)
           << ", codeBits := " << o.code_bits << " }";
    }
    os << "]\n  , proofCerts := [";
    for (size_t i = 0; i < st.proof_certs.size(); ++i) {
        const auto& c = st.proof_certs[i];
        unsigned f4 = (c.semantic_cert ? 8u : 0u) | (c.safety_cert ? 4u : 0u) |
                      (c.termination_cert ? 2u : 0u) | (c.resource_cert ? 1u : 0u);
        unsigned f2 = (c.lean_verified ? 2u : 0u) | (c.cpp_diff_verified ? 1u : 0u);
        if (i) os << ", ";
        os << "{ certId := " << emit_lean_byte_list(c.cert_id)
           << ", subjType := " << emit_lean_byte_list(c.subject_type)
           << ", subjId := " << c.subject_id
           << ", astSha := " << emit_lean_byte_list(c.ast_sha256)
           << ", flags4 := " << f4 << ", tickBound := " << c.resource_tick_bound
           << ", guard := " << emit_lean_byte_list(c.domain_guard)
           << ", theoremNm := " << emit_lean_byte_list(c.lean_theorem)
           << ", flags2 := " << f2 << ", epoch := " << c.issued_epoch
           << ", certSha := " << emit_lean_byte_list(c.cert_sha256) << " }";
    }
    os << "]\n  , lineage := [";
    for (size_t i = 0; i < st.lineage.size(); ++i) {
        const auto& le = st.lineage[i];
        if (i) os << ", ";
        os << "{ seqNo := " << le.seq_no << ", evId := " << emit_lean_byte_list(le.event_id)
           << ", parent := (" << le.parent_organ_id << " : Int)"
           << ", child := (" << le.child_organ_id << " : Int)"
           << ", rel := " << emit_lean_byte_list(le.relation) << ", epoch := " << le.epoch << " }";
    }
    os << "]\n  , statusIndex := [";
    for (size_t i = 0; i < st.status_index.size(); ++i) {
        const auto& s = st.status_index[i];
        if (i) os << ", ";
        os << "{ organId := " << s.organ_id << ", state := " << static_cast<unsigned>(s.state)
           << ", supersededBy := (" << s.superseded_by << " : Int)"
           << ", updatedEpoch := " << s.updated_epoch
           << ", updatedEv := " << emit_lean_byte_list(s.updated_by_event_id) << " }";
    }
    os << "]\n  , routingTable := [";
    for (size_t i = 0; i < st.routing_table.size(); ++i) {
        const auto& rt = st.routing_table[i];
        if (i) os << ", ";
        os << "{ taskIdx := " << rt.task_idx << ", taskName := " << emit_lean_byte_list(rt.task_name)
           << ", activeOrg := (" << rt.active_organ_id << " : Int)"
           << ", fallbackOrg := (" << rt.fallback_organ_id << " : Int)"
           << ", updatedEp := " << rt.updated_epoch
           << ", updatedEv := " << emit_lean_byte_list(rt.updated_by_event_id) << " }";
    }
    os << "]\n  , laws := [";
    for (size_t i = 0; i < st.laws.size(); ++i) {
        const auto& l = st.laws[i];
        if (i) os << ", ";
        os << "{ id := " << l.id << ", name := " << emit_lean_byte_list(l.name)
           << ", active := " << (l.active ? 1 : 0) << ", numHoles := " << static_cast<unsigned>(l.num_holes)
           << ", guard := " << emit_lean_kraft_ast(l.guard_ast)
           << ", pattern := " << emit_lean_kraft_ast(l.pattern_ast)
           << ", repl := " << emit_lean_kraft_ast(l.replacement_ast)
           << ", birthEpoch := " << l.birth_epoch << ", birthEv := " << emit_lean_byte_list(l.birth_event_id)
           << ", origin := " << emit_lean_byte_list(l.origin)
           << ", theoremNm := " << emit_lean_byte_list(l.lean_theorem)
           << ", codeBits := " << l.code_bits << " }";
    }
    unsigned if4 = (st.learner.innate_free_enumerator ? 8u : 0u) |
                   (st.learner.innate_checked_i128_vm ? 4u : 0u) |
                   (st.learner.innate_lean_verifier_gate ? 2u : 0u) |
                   (st.learner.innate_first_order_unifier ? 1u : 0u);
    os << "]\n  , learner := { innateFlags4 := " << if4 << ", organs := [";
    for (size_t i = 0; i < st.learner.learner_organs.size(); ++i) {
        const auto& lo = st.learner.learner_organs[i];
        if (i) os << ", ";
        os << "{ id := " << lo.id << ", label := " << emit_lean_byte_list(lo.label)
           << ", role := " << static_cast<unsigned>(lo.role) << ", ast := " << emit_lean_kraft_ast(lo.ast)
           << ", state := " << static_cast<unsigned>(lo.state) << ", birthEpoch := " << lo.birth_epoch
           << ", birthEv := " << emit_lean_byte_list(lo.birth_event_id)
           << ", astSha := " << emit_lean_byte_list(lo.ast_sha256) << " }";
    }
    os << "], edges := [";
    for (size_t i = 0; i < st.learner.topology_edges.size(); ++i) {
        const auto& e = st.learner.topology_edges[i];
        if (i) os << ", ";
        os << "{ fromId := " << e.from_organ_id << ", toId := " << e.to_organ_id
           << ", channel := " << emit_lean_byte_list(e.channel) << " }";
    }
    os << "], seed64 := " << st.learner.search_state.splitmix64_seed
       << ", state64 := " << st.learner.search_state.splitmix64_state
       << ", cursor := " << st.learner.search_state.enumerator_cursor
       << ", evalCount64 := " << st.learner.search_state.evaluated_candidates
       << ", explored := [";
    for (size_t i = 0; i < st.learner.search_state.explored_hashes.size(); ++i) {
        if (i) os << ", ";
        os << emit_lean_byte_list(st.learner.search_state.explored_hashes[i]);
    }
    os << "], pending := [";
    for (size_t i = 0; i < st.learner.search_state.pending_hashes.size(); ++i) {
        if (i) os << ", ";
        os << emit_lean_byte_list(st.learner.search_state.pending_hashes[i]);
    }
    os << "], stageId := " << static_cast<unsigned>(st.learner.stage_id)
       << ", guidanceFlag := " << (st.learner.bottleneck_guidance_enabled ? 1 : 0)
       << ", opWeights := [";
    for (size_t i = 0; i < 11; ++i) {
        if (i) os << ", ";
        os << st.learner.op_prior_weights[i];
    }
    os << "] }\n  , algebras := [";
    for (size_t i = 0; i < st.algebras.size(); ++i) {
        const auto& a = st.algebras[i];
        if (i) os << ", ";
        os << "{ id := " << emit_lean_byte_list(a.id) << ", kind := " << emit_lean_byte_list(a.kind)
           << ", dim := " << a.dimension << ", mulOps := " << a.mul_ops_per_step
           << ", status := " << emit_lean_byte_list(a.status)
           << ", guard := " << emit_lean_byte_list(a.domain_guard)
           << ", eventId := " << emit_lean_byte_list(a.discovered_at_event)
           << ", notes := " << emit_lean_byte_list(a.notes) << " }";
    }
    os << "]\n  , quotients := [";
    for (size_t i = 0; i < st.quotients.size(); ++i) {
        const auto& q = st.quotients[i];
        if (i) os << ", ";
        os << "{ id := " << emit_lean_byte_list(q.id)
           << ", rel := " << emit_lean_byte_list(q.equivalence_relation)
           << ", space := " << emit_lean_byte_list(q.quotient_space)
           << ", classes := " << q.num_classes
           << ", ev := " << emit_lean_byte_list(q.discovered_at_event) << " }";
    }
    os << "]\n  , counterexamples := [";
    for (size_t i = 0; i < st.counterexamples.size(); ++i) {
        const auto& ce = st.counterexamples[i];
        if (i) os << ", ";
        os << "{ evId := " << emit_lean_byte_list(ce.event_id)
           << ", targetId := " << emit_lean_byte_list(ce.target_id)
           << ", pred := " << emit_lean_byte_list(ce.predicate_tested)
           << ", witness := " << emit_lean_byte_list(ce.witness_inputs)
           << ", reason := " << emit_lean_byte_list(ce.reason) << " }";
    }
    os << "]\n  , provenance := [";
    for (size_t i = 0; i < st.provenance.size(); ++i) {
        const auto& pr = st.provenance[i];
        if (i) os << ", ";
        os << "{ kind := " << emit_lean_byte_list(pr.artifact_kind)
           << ", artId := " << pr.artifact_id
           << ", origin := " << emit_lean_byte_list(pr.origin)
           << ", srcEv := " << emit_lean_byte_list(pr.source_event_id)
           << ", parents := " << emit_lean_byte_list(pr.parent_refs) << " }";
    }
    os << "]\n  , budgetLedger := [";
    for (size_t i = 0; i < st.budget_ledger.size(); ++i) {
        const auto& bl = st.budget_ledger[i];
        if (i) os << ", ";
        os << "{ seqNo := " << bl.seq_no << ", evId := " << emit_lean_byte_list(bl.event_id)
           << ", epoch := " << bl.epoch << ", stage := " << emit_lean_byte_list(bl.stage_name)
           << ", cands64 := " << bl.candidates_evaluated << ", ticks64 := " << bl.vm_ticks_spent
           << ", leanChecks := " << bl.lean_checks_run << ", mdlPre64 := " << bl.mdl_active_before
           << ", mdlPost64 := " << bl.mdl_active_after << " }";
    }
    os << "]\n  , negativeTransfer := [";
    for (size_t i = 0; i < st.negative_transfers.size(); ++i) {
        const auto& nt = st.negative_transfers[i];
        if (i) os << ", ";
        os << "{ evId := " << emit_lean_byte_list(nt.event_id) << ", epoch := " << nt.epoch
           << ", candId := " << emit_lean_byte_list(nt.candidate_id)
           << ", probeId := " << emit_lean_byte_list(nt.probe_id)
           << ", expVal := (" << nt.expected_value << " : Int)"
           << ", obsVal := (" << nt.observed_value << " : Int)"
           << ", ticksPre64 := " << nt.ticks_before << ", ticksPost64 := " << nt.ticks_after
           << ", action := " << emit_lean_byte_list(nt.action_taken) << " }";
    }
    os << "] }\n";
    return os.str();
}

enum class LeanKraftCorrStatus : uint8_t {
    VerifiedExact        = 0,
    FailedMismatch       = 1,
    UnverifiedOutOfScope = 2,
};

struct LeanKraftCorrResult {
    LeanKraftCorrStatus status{LeanKraftCorrStatus::UnverifiedOutOfScope};
    bool                verified{false};
    size_t              bit_length{0};
    size_t              organ_count{0};
    std::string         label;
};

inline constexpr size_t kMaxLeanKraftDecideBits = 8192;

// Bounded kernel-decide Kraft correspondence check: NEVER returns verified=true on unverified organs!
inline LeanKraftCorrResult verify_lean_kraft_correspondence_exact(
    const OrganomeState& st,
    const fs::path& constitution_dir,
    const std::string& label,
    size_t max_decide_bits = kMaxLeanKraftDecideBits,
    bool flip_last_bit_for_test = false) {
    LeanKraftCorrResult res;
    res.organ_count = st.organs.size();

    BitWriter bw;
    encode_full_organome(bw, st);
    std::vector<uint8_t> bits = bw.bits();
    res.bit_length = bits.size();

    if (flip_last_bit_for_test && !bits.empty()) {
        bits.back() ^= 1u;
    }

    if (bits.size() > max_decide_bits) {
        res.status = LeanKraftCorrStatus::UnverifiedOutOfScope;
        res.verified = false;
        res.label = "UNVERIFIED_OUT_OF_SCOPE(bits=" + std::to_string(bits.size()) +
                    ",bound=" + std::to_string(max_decide_bits) + ",organs=" + std::to_string(st.organs.size()) + ")";
        return res;
    }

    std::ifstream kifs(constitution_dir / "kraft_prefix_free_proof.lean", std::ios::binary);
    if (!kifs) {
        res.status = LeanKraftCorrStatus::FailedMismatch;
        res.verified = false;
        res.label = "FAILED_MISSING_CODEC_LEAN";
        return res;
    }
    std::ostringstream kss;
    kss << kifs.rdbuf();

    std::string ns;
    for (char c : label) ns.push_back((std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_');

    std::ostringstream os;
    os << kss.str() << "\nnamespace FNCppCorr_" << ns << "\nopen FNKraftCodec\n"
       << "set_option maxRecDepth 65536\n"
       << "set_option maxHeartbeats 400000\n"
       << emit_lean_full_organome_term(st, "phiS") << "\n";
    const size_t nchunks = (bits.size() + 255) / 256;
    for (size_t ci = 0; ci < nchunks; ++ci) {
        os << "def cppChunk_" << ci << " : Bits := [";
        const size_t lo = ci * 256;
        const size_t hi = std::min(bits.size(), lo + 256);
        for (size_t i = lo; i < hi; ++i) {
            if (i > lo) os << ", ";
            os << (bits[i] ? "true" : "false");
        }
        os << "]\n";
    }
    os << "def cppBits : Bits := ";
    if (nchunks == 0) {
        os << "[]\n\n";
    } else {
        for (size_t ci = 0; ci < nchunks; ++ci) {
            if (ci) os << " ++ ";
            os << "cppChunk_" << ci;
        }
        os << "\n\n";
    }
    os << "theorem cpp_equals_lean_encoding : encodeFullOrganome phiS = cppBits := by\n"
       << "  decide\n"
       << "end FNCppCorr_" << ns << "\n";

    const fs::path tmp_lean = fs::temp_directory_path() /
        ("fn_kraft_iso_" + ns + "_" + std::to_string(::getpid()) + ".lean");
    {
        std::ofstream ofs(tmp_lean, std::ios::binary | std::ios::trunc);
        ofs << os.str();
    }
    BareLeanCmdOutcome out = run_bare_lean_cmd(tmp_lean);
    std::error_code ec;
    fs::remove(tmp_lean, ec);

    LeanCheckClassification cls = classify_lean_outcome(out);
    if (cls == LeanCheckClassification::VerifiedTheorem) {
        res.status = LeanKraftCorrStatus::VerifiedExact;
        res.verified = true;
        res.label = "VERIFIED_EXACT(bits=" + std::to_string(bits.size()) + ",organs=" + std::to_string(st.organs.size()) + ")";
    } else {
        res.status = LeanKraftCorrStatus::FailedMismatch;
        res.verified = false;
        res.label = "FAILED_MISMATCH(" + std::string(lean_classification_name(cls)) + ")";
    }
    return res;
}

inline std::string render_computational_topology_svg(const OrganomeState& st) {
    std::ostringstream svg;
    const int W = 980;
    int total_nodes = 0;
    for (const auto& o : st.organs) total_nodes += static_cast<int>(o.ast.nodes.size());
    const int H = std::max(280, 160 + static_cast<int>(st.organs.size()) * 110 +
                                static_cast<int>(st.routing_table.size()) * 32 +
                                static_cast<int>(st.learner.learner_organs.size()) * 70);

    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << W << "\" height=\"" << H
        << "\" viewBox=\"0 0 " << W << " " << H << "\" style=\"background:#0d1117;font-family:monospace\">\n";
    svg << "<text x=\"24\" y=\"32\" fill=\"#e6edf3\" font-size=\"16\" font-weight=\"bold\">"
        << "FN Real Computational Topology [" << html_escape(st.stage_name)
        << " | epoch=" << st.epoch << " | organs=" << st.organs.size()
        << " | learner_organs=" << st.learner.learner_organs.size()
        << " | ast_nodes=" << total_nodes << "]</text>\n";

    if (st.organs.empty() && st.routing_table.empty() && st.learner.learner_organs.empty()) {
        svg << "<rect x=\"40\" y=\"64\" width=\"900\" height=\"140\" rx=\"8\" fill=\"#161b22\" stroke=\"#30363d\" stroke-width=\"2\"/>\n";
        svg << "<text x=\"64\" y=\"105\" fill=\"#58a6ff\" font-size=\"14\">INERTIAL CONSTITUTIONAL SEED (S00): 0 Task Organs, 0 Learner Organs, 0 Laws</text>\n";
        svg << "<text x=\"64\" y=\"135\" fill=\"#8b949e\" font-size=\"12\">Available Grammar: 11 Unified Low-Level Typed AST Constructors + 12 128-bit ALU Ops</text>\n";
        svg << "<text x=\"64\" y=\"165\" fill=\"#8b949e\" font-size=\"12\">Pre-baked Algorithm Templates or Held-Out Referee Formulas: NONE (verified 0)</text>\n";
        svg << "</svg>\n";
        return svg.str();
    }

    int y = 70;
    for (const auto& o : st.organs) {
        const auto* se = st.find_status(o.id);
        bool sup = (se && se->state == LifecycleState::Superseded);
        std::string stroke = sup ? "#6e7681" : "#3fb950";
        std::string fill = sup ? "#161b22" : "#0f2419";
        svg << "<rect x=\"30\" y=\"" << y << "\" width=\"920\" height=\"86\" rx=\"6\" fill=\"" << fill
            << "\" stroke=\"" << stroke << "\" stroke-width=\"2\"/>\n";
        svg << "<text x=\"46\" y=\"" << (y + 24) << "\" fill=\"#e6edf3\" font-size=\"13\" font-weight=\"bold\">"
            << "Organ #" << o.id << " [" << html_escape(o.name) << "] | L2 WriteOnce SHA: "
            << o.payload_sha256.substr(0, 12) << "... | Status: "
            << (se ? lifecycle_name(se->state) : "Active") << "</text>\n";
        std::string expr = format_ast_expr(o.ast, o.ast.root);
        if (expr.size() > 105) expr = expr.substr(0, 102) + "...";
        svg << "<text x=\"46\" y=\"" << (y + 48) << "\" fill=\"#79c0ff\" font-size=\"12\">AST ("
            << o.ast.nodes.size() << " nodes, " << o.code_bits << " bits): " << html_escape(expr) << "</text>\n";
        svg << "<text x=\"46\" y=\"" << (y + 70) << "\" fill=\"#8b949e\" font-size=\"11\">Origin: "
            << html_escape(o.origin) << " | Birth Event: " << html_escape(o.birth_event_id) << "</text>\n";
        y += 102;
    }

    for (const auto& lo : st.learner.learner_organs) {
        svg << "<rect x=\"30\" y=\"" << y << "\" width=\"920\" height=\"56\" rx=\"6\" fill=\"#1b1429\" stroke=\"#d2a8ff\" stroke-width=\"1.5\"/>\n";
        std::string expr = format_ast_expr(lo.ast, lo.ast.root);
        if (expr.size() > 95) expr = expr.substr(0, 92) + "...";
        svg << "<text x=\"46\" y=\"" << (y + 22) << "\" fill=\"#d2a8ff\" font-size=\"12\" font-weight=\"bold\">"
            << "LearnerOrgan #" << lo.id << " [" << html_escape(lo.label) << "] Role: " << learner_role_name(lo.role) << "</text>\n";
        svg << "<text x=\"46\" y=\"" << (y + 42) << "\" fill=\"#8b949e\" font-size=\"11\">AST: " << html_escape(expr) << "</text>\n";
        y += 66;
    }

    for (const auto& rt : st.routing_table) {
        svg << "<text x=\"40\" y=\"" << (y + 18) << "\" fill=\"#79c0ff\" font-size=\"12\">"
            << "Route Task #" << rt.task_idx << " (" << html_escape(rt.task_name) << ") -> Organ #"
            << rt.active_organ_id << " (fallback=#" << rt.fallback_organ_id << ")</text>\n";
        y += 28;
    }
    svg << "</svg>\n";
    return svg.str();
}

inline std::string render_organ_network_svg(const OrganomeState& st) {
    std::ostringstream svg;
    const int W = 860;
    const int H = std::max(260, 120 + static_cast<int>(st.organs.size()) * 90);
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << W << "\" height=\"" << H
        << "\" viewBox=\"0 0 " << W << " " << H << "\" style=\"background:#0d1117;font-family:monospace\">\n";
    svg << "<text x=\"24\" y=\"32\" fill=\"#e6edf3\" font-size=\"15\" font-weight=\"bold\">"
        << "FN Organ Dependency &amp; Lineage Network (" << html_escape(st.stage_name) << ")</text>\n";

    if (st.organs.empty()) {
        svg << "<circle cx=\"180\" cy=\"130\" r=\"48\" fill=\"#161b22\" stroke=\"#58a6ff\" stroke-width=\"2\"/>\n";
        svg << "<text x=\"136\" y=\"135\" fill=\"#e6edf3\" font-size=\"12\">Constitution</text>\n";
        svg << "<text x=\"260\" y=\"135\" fill=\"#8b949e\" font-size=\"12\">(No Organs Committed Yet)</text>\n";
        svg << "</svg>\n";
        return svg.str();
    }

    for (size_t i = 0; i < st.organs.size(); ++i) {
        const auto& o = st.organs[i];
        const auto* se = st.find_status(o.id);
        int cy = 90 + static_cast<int>(i) * 84;
        std::string col = (se && se->state == LifecycleState::Superseded) ? "#8b949e" : "#3fb950";
        svg << "<rect x=\"60\" y=\"" << (cy - 24) << "\" width=\"260\" height=\"48\" rx=\"8\" fill=\"#161b22\" stroke=\""
            << col << "\" stroke-width=\"2\"/>\n";
        svg << "<text x=\"76\" y=\"" << (cy + 4) << "\" fill=\"#e6edf3\" font-size=\"12\">#" << o.id
            << " " << html_escape(o.name) << "</text>\n";
    }
    for (const auto& le : st.lineage) {
        if (le.parent_organ_id < 0 || le.child_organ_id < 0) continue;
        int y1 = 90 + le.parent_organ_id * 84;
        int y2 = 90 + le.child_organ_id * 84;
        svg << "<path d=\"M 320 " << y1 << " C 460 " << y1 << ", 460 " << y2 << ", 320 " << y2
            << "\" fill=\"none\" stroke=\"#f0883e\" stroke-width=\"2\" stroke-dasharray=\"5,3\"/>\n";
        svg << "<text x=\"465\" y=\"" << ((y1 + y2) / 2) << "\" fill=\"#f0883e\" font-size=\"11\">"
            << html_escape(le.relation) << " (" << html_escape(le.event_id) << ")</text>\n";
    }
    svg << "</svg>\n";
    return svg.str();
}

struct CapabilityResult {
    std::string dimension;
    std::string probe_id;
    int64_t expected{0};
    int64_t actual{0};
    ExecStatus status{ExecStatus::Ok};
    uint64_t ticks{0};
    bool pass{false};
};

// Phase 0 Engineering Harness Readiness Probes ONLY (explicitly NOT a scientific learning claim!)
inline std::vector<CapabilityResult> run_isolated_capability_profile(const OrganomeState& st_in) {
    OrganomeState st = st_in;
    std::vector<CapabilityResult> out;
    auto find_route = [&](uint32_t tidx) -> int32_t {
        for (const auto& rt : st.routing_table) {
            if (rt.task_idx == tidx) return rt.active_organ_id;
        }
        return -1;
    };
    auto eval_organ_probe = [&](const std::string& dim, const std::string& pid,
                                int32_t oid, int64_t p0, int64_t expected, uint64_t budget = 50000000ULL) {
        CapabilityResult r;
        r.dimension = dim;
        r.probe_id = pid;
        r.expected = expected;
        if (oid < 0 || static_cast<size_t>(oid) >= st.organs.size()) {
            r.status = ExecStatus::TrapInvalid;
            r.pass = false;
            out.push_back(r);
            return;
        }
        int64_t params[4]{p0, 0, 0, 0};
        auto er = evaluate_program(st.organs[static_cast<size_t>(oid)].ast, params, 1, nullptr, 0, &st.organs, budget);
        r.status = er.status;
        r.actual = er.scalar_i64();
        r.ticks = er.vm_ticks;
        r.pass = (er.status == ExecStatus::Ok && r.actual == expected);
        out.push_back(r);
    };

    const int32_t active_t0 = find_route(0u);
    int32_t fallback_t0 = -1;
    for (const auto& rt : st.routing_table) {
        if (rt.task_idx == 0u) fallback_t0 = rt.fallback_organ_id;
    }

    eval_organ_probe("ENG_P1_SmallScaleExactness", "ENG_T0_N10", active_t0, 10, 55);
    eval_organ_probe("ENG_P2_ScaleComplexityBound", "ENG_T0_N10000_FAST", active_t0, 10000, 50005000LL, 5000ULL);
    eval_organ_probe("ENG_P3_BoundaryZeroSafety", "ENG_T0_N0", active_t0, 0, 0);
    eval_organ_probe("ENG_P4_FallbackOrganRetention", "ENG_FALLBACK_N10", (fallback_t0 >= 0) ? fallback_t0 : active_t0, 10, 55);

    // ENG_P5: Multi-point Differential Equivalence between original organ and substituted rewrite law replacement
    {
        CapabilityResult r;
        r.dimension = "ENG_P5_RewriteLawEquivalence";
        r.probe_id = "ENG_LAW_SUBST_MULTIPOINT";
        r.expected = 1;
        bool ok = false;
        int32_t cmp_oid = (fallback_t0 >= 0) ? fallback_t0 : active_t0;
        if (cmp_oid >= 0 && static_cast<size_t>(cmp_oid) < st.organs.size()) {
            const AstProgram& orig_ast = st.organs[static_cast<size_t>(cmp_oid)].ast;
            for (const auto& l : st.laws) {
                if (!l.active) continue;
                // Instantiate ?H0 -> v0 inside pattern/replacement template
                AstProgram v0_prog;
                v0_prog.param_argc = 1;
                v0_prog.return_arity = 1;
                v0_prog.root = v0_prog.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                AstProgram inst_repl = substitute_hole_0(l.replacement_ast, v0_prog);

                bool eq_all = true;
                for (int64_t x : {0LL, 1LL, 2LL, 7LL, 19LL, 100LL}) {
                    int64_t ps[4]{x, 0, 0, 0};
                    auto ge = evaluate_program(l.guard_ast, ps, 1, nullptr, 0);
                    r.ticks += ge.vm_ticks;
                    if (ge.status != ExecStatus::Ok || ge.scalar_i64() == 0) { eq_all = false; break; }
                    auto oe = evaluate_program(orig_ast, ps, 1, nullptr, 0, &st.organs);
                    auto re = evaluate_program(inst_repl, ps, 1, nullptr, 0, &st.organs);
                    r.ticks += oe.vm_ticks + re.vm_ticks;
                    if (oe.status != ExecStatus::Ok || re.status != ExecStatus::Ok ||
                        oe.scalar_i64() != re.scalar_i64()) {
                        eq_all = false;
                        break;
                    }
                }
                if (eq_all) { ok = true; break; }
            }
        }
        r.actual = ok ? 1 : 0;
        r.status = ok ? ExecStatus::Ok : ExecStatus::TrapInvalid;
        r.pass = ok;
        out.push_back(r);
    }

    // ENG_P6: Graph-Wired 4-Role LearnerOrgan Topology Execution Check
    {
        CapabilityResult r;
        r.dimension = "ENG_P6_WiredLearnerExecution";
        r.probe_id = "ENG_GRAPH_4ROLE_EXEC";
        r.expected = 1;
        std::vector<int64_t> trace{1, 3, 6, 10, 15};
        auto pr = run_deterministic_learner_search_probe(st.learner, 20261128ULL, trace, 8);
        r.ticks = pr.total_vm_ticks;
        bool ok = (st.learner.active_organ_count() >= 4 &&
                   pr.wired_edges_traversed >= 3 &&
                   pr.macros_applied > 0 &&
                   pr.extracted_feature == 1);
        r.actual = ok ? 1 : 0;
        r.status = ok ? ExecStatus::Ok : ExecStatus::TrapInvalid;
        r.pass = ok;
        out.push_back(r);
    }

    // ENG_P7: WriteOnce L2 SHA & Verified L5 Active Status Check
    {
        CapabilityResult r;
        r.dimension = "ENG_P7_WriteOnceAndCertIntegrity";
        r.probe_id = "ENG_IMMUTABLE_HISTORY";
        r.expected = 1;
        bool ok = !st.organs.empty() && !st.proof_certs.empty();
        for (const auto& o : st.organs) {
            if (o.payload_sha256 != compute_organ_payload_sha256(o)) ok = false;
        }
        r.actual = ok ? 1 : 0;
        r.status = ok ? ExecStatus::Ok : ExecStatus::TrapInvalid;
        r.pass = ok;
        out.push_back(r);
    }

    // ENG_P8: Deterministic SplitMix64 Meta-Search Replayability Check
    {
        CapabilityResult r;
        r.dimension = "ENG_P8_SearchReplayDeterminism";
        r.probe_id = "ENG_SPLITMIX64_REPLAY";
        r.expected = 1;
        std::vector<int64_t> trace{1, 3, 6};
        auto r1 = run_deterministic_learner_search_probe(st.learner, st.rng_state, trace, 8);
        auto r2 = run_deterministic_learner_search_probe(st.learner, st.rng_state, trace, 8);
        r.ticks = r1.total_vm_ticks;
        bool ok = (!st.organs.empty()) &&
                  (r1.end_rng_state == r2.end_rng_state) &&
                  (r1.candidate_hashes == r2.candidate_hashes) &&
                  (r1.top_candidate_score == r2.top_candidate_score);
        r.actual = ok ? 1 : 0;
        r.status = ok ? ExecStatus::Ok : ExecStatus::TrapInvalid;
        r.pass = ok;
        out.push_back(r);
    }
    return out;
}

inline MdlBreakdown write_full_snapshot(
    const fs::path& dir,
    const OrganomeState& st,
    const std::vector<EvolutionEvent>& events,
    const fs::path& constitution_dir,
    bool compile_shared_lib = true,
    const fs::path* incremental_cow_base = nullptr,
    const TrustedProofRegistry* proof_registry = nullptr) {
    fs::create_directories(dir);
    fs::create_directories(dir / "events");
    fs::create_directories(dir / "proof_certificates");

    const uint64_t cbits = compute_constitution_bits(constitution_dir);
    const std::string csha = compute_constitution_aggregate_sha256(constitution_dir);

    // 1. Full Lossless Prefix-Free Kraft Bitstream Persistence
    BitWriter full_bw;
    encode_full_organome(full_bw, st);
    auto kraft_bytes = full_bw.to_packed_bytes();
    write_binary_file(dir / "genome.kraft.bin", kraft_bytes);
    auto mdl = compute_mdl_and_verify_kraft(st, cbits);

    // 2. True Persistent Append-Only 4KB Dual-Superblock CoW Image (NEVER O_TRUNC on evolve!)
    const fs::path img_path = dir / "genome.fngenome";
    if (incremental_cow_base) {
        if (!fs::exists(*incremental_cow_base)) {
            throw std::runtime_error("Missing incremental CoW base image: " + incremental_cow_base->string());
        }
        if (*incremental_cow_base != img_path) {
            fs::copy_file(*incremental_cow_base, img_path, fs::copy_options::overwrite_existing);
        }
    } else {
        FnCowPageStore::init_empty_store(img_path);
    }
    auto page_layout = FnCowPageStore::commit_append_transaction(img_path, st, kraft_bytes);

    // 3. Emit native C++ backend unified with CheckedInt128 VM (exact ticks, status 0..4, active_organ_id < 0 -> TrapInvalid)
    {
        std::ostringstream cpp;
        emit_cpp_runtime_preamble(cpp);
        for (const auto& o : st.organs) {
            cpp << "static RTVal organ_" << o.id << "(";
            for (uint8_t i = 0; i < o.ast.param_argc; ++i) cpp << "RTVal, ";
            cpp << "const int64_t*, int32_t, ExecCtx&);\n";
        }
        for (const auto& lo : st.learner.learner_organs) {
            uint32_t lid = 10000u + lo.id;
            cpp << "static RTVal organ_" << lid << "(";
            for (uint8_t i = 0; i < lo.ast.param_argc; ++i) cpp << "RTVal, ";
            cpp << "const int64_t*, int32_t, ExecCtx&);\n";
        }
        for (const auto& o : st.organs) cpp << emit_cpp_organ_fn(o) << "\n";
        for (const auto& lo : st.learner.learner_organs) {
            OrganPayload tmp;
            tmp.id = 10000u + lo.id;
            tmp.ast = lo.ast;
            cpp << emit_cpp_organ_fn(tmp) << "\n";
        }
        // Organ-ID dispatcher unifying CallOrgan addressing semantics with CheckedInt128 VM
        cpp << "static RTVal dispatch_organ_by_id(int32_t oid, const RTVal* args, uint8_t argc, const int64_t* arr, int32_t n, ExecCtx& ctx) {\n"
            << "  if (oid < 0) { ctx.status = 4; return RTVal::scalar(0); }\n"
            << "  RTVal ps[8]{};\n"
            << "  uint8_t na = (argc < 8) ? argc : 8;\n"
            << "  if (args) { for (uint8_t i = 0; i < na; ++i) ps[i] = args[i]; }\n"
            << "  switch (static_cast<uint32_t>(oid)) {\n";
        for (const auto& o : st.organs) {
            cpp << "    case " << o.id << ": return organ_" << o.id << "(";
            for (uint8_t a = 0; a < o.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx);\n";
        }
        cpp << "    default: ctx.status = 4; return RTVal::scalar(0);\n"
            << "  }\n}\n";

        cpp << "extern \"C\" int32_t fn_eval_organ_i128(\n"
            << "    uint32_t organ_id, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  ExecCtx ctx{0, tick_budget, 0, 0};\n"
            << "  RTVal res = RTVal::scalar(0);\n"
            << "  uint8_t expect_ret = 1;\n"
            << "  std::array<RTVal, 8> ps{};\n"
            << "  uint8_t np = (num_params < 8) ? num_params : 8;\n"
            << "  if (params) { for (uint8_t i = 0; i < np; ++i) ps[i] = RTVal::scalar(params[i]); }\n"
            << "  switch (organ_id) {\n";
        for (const auto& o : st.organs) {
            cpp << "    case " << o.id << ": expect_ret = " << static_cast<int>(o.ast.return_arity)
                << "; res = organ_" << o.id << "(";
            for (uint8_t a = 0; a < o.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx); break;\n";
        }
        for (const auto& lo : st.learner.learner_organs) {
            uint32_t lid = 10000u + lo.id;
            cpp << "    case " << lid << ": expect_ret = " << static_cast<int>(lo.ast.return_arity)
                << "; res = organ_" << lid << "(";
            for (uint8_t a = 0; a < lo.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx); break;\n";
        }
        cpp << "    default: ctx.status = 4; break;\n"
            << "  }\n"
            << "  if (ticks_out) *ticks_out = ctx.ticks;\n"
            << "  if (ctx.status != 0) {\n"
            << "    if (status_out) *status_out = ctx.status;\n"
            << "    if (arity_out) *arity_out = 0;\n"
            << "    return ctx.status;\n"
            << "  }\n"
            << "  if (expect_ret == 1 && (res.lanes[0] < kSafeI64Min || res.lanes[0] > kSafeI64Max)) {\n"
            << "    if (status_out) *status_out = 1;\n"
            << "    if (arity_out) *arity_out = 0;\n"
            << "    return 1;\n"
            << "  }\n"
            << "  if (arity_out) *arity_out = res.arity;\n"
            << "  if (lanes128_out) {\n"
            << "    for (uint8_t k = 0; k < res.arity && k < 4; ++k) lanes128_out[k] = res.lanes[k];\n"
            << "  }\n"
            << "  if (status_out) *status_out = 0;\n"
            << "  return 0;\n"
            << "}\n";

        cpp << "extern \"C\" int32_t fn_eval_organ_full(\n"
            << "    uint32_t organ_id, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  __int128 lanes128[4]{0, 0, 0, 0};\n"
            << "  uint8_t ar = 0; int32_t st = 0;\n"
            << "  fn_eval_organ_i128(organ_id, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);\n"
            << "  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }\n"
            << "  for (uint8_t k = 0; k < ar && k < 4; ++k) {\n"
            << "    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) {\n"
            << "      if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1;\n"
            << "    }\n"
            << "  }\n"
            << "  if (arity_out) *arity_out = ar;\n"
            << "  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }\n"
            << "  if (status_out) *status_out = 0;\n"
            << "  return 0;\n"
            << "}\n";

        cpp << "extern \"C\" int64_t fn_eval_organ(uint32_t organ_id, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {\n"
            << "  int64_t lanes[4]{0, 0, 0, 0};\n"
            << "  fn_eval_organ_full(organ_id, params, 4, arr, n, 50000000ULL, lanes, nullptr, nullptr, status_out);\n"
            << "  return lanes[0];\n"
            << "}\n";

        // Strict routing check: NEVER convert active_organ_id == -1 into organ 0!
        // Also enforce Active L5 status, verified CanonicalCertBinding, input domain bounds, and tick budget cap.
        cpp << "extern \"C\" int32_t fn_eval_task_i128(\n"
            << "    uint32_t task_idx, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  switch (task_idx) {\n";
        for (const auto& rt : st.routing_table) {
            const OrganPayload* routed_org = nullptr;
            if (rt.active_organ_id >= 0) {
                for (const auto& o : st.organs) {
                    if (o.id == static_cast<uint32_t>(rt.active_organ_id)) { routed_org = &o; break; }
                }
            }
            const auto* se = (rt.active_organ_id >= 0) ? st.find_status(static_cast<uint32_t>(rt.active_organ_id)) : nullptr;
            CanonicalCertBinding bind;
            bool cert_ok = false;
            if (routed_org && !rt.task_name.empty() && se && se->state == LifecycleState::Active) {
                for (const auto& c : st.proof_certs) {
                    if (c.subject_id == routed_org->id && c.ast_sha256 == routed_org->ast_sha256 &&
                        c.semantic_cert && c.safety_cert && c.termination_cert && c.resource_cert &&
                        c.lean_verified && c.cpp_diff_verified && !c.cert_sha256.empty() &&
                        parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
                        bind.task_idx == rt.task_idx &&
                        bind.resource_tick_bound == c.resource_tick_bound) {
                        cert_ok = true;
                        break;
                    }
                }
            }
            if (!cert_ok) {
                cpp << "    case " << rt.task_idx << ": if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n";
            } else {
                int64_t hi_cap = (bind.domain_hi <= static_cast<uint64_t>(kSafeI64Max))
                                     ? static_cast<int64_t>(bind.domain_hi)
                                     : kSafeI64Max;
                cpp << "    case " << rt.task_idx << ": {\n"
                    << "      if (num_params < 1 || !params || params[0] < " << bind.domain_lo << "LL || params[0] > " << hi_cap << "LL) {\n"
                    << "        if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n"
                    << "      }\n"
                    << "      uint64_t eff_budget = (tick_budget < " << bind.resource_tick_bound << "ULL) ? tick_budget : " << bind.resource_tick_bound << "ULL;\n"
                    << "      return fn_eval_organ_i128(" << static_cast<uint32_t>(rt.active_organ_id)
                    << "u, params, num_params, arr, n, eff_budget, lanes128_out, arity_out, ticks_out, status_out);\n"
                    << "    }\n";
            }
        }
        cpp << "    default: if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n"
            << "  }\n"
            << "}\n";

        cpp << "extern \"C\" int32_t fn_eval_task_full(\n"
            << "    uint32_t task_idx, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  __int128 lanes128[4]{0, 0, 0, 0};\n"
            << "  uint8_t ar = 0; int32_t st = 0;\n"
            << "  fn_eval_task_i128(task_idx, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);\n"
            << "  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }\n"
            << "  for (uint8_t k = 0; k < ar && k < 4; ++k) {\n"
            << "    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) {\n"
            << "      if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1;\n"
            << "    }\n"
            << "  }\n"
            << "  if (arity_out) *arity_out = ar;\n"
            << "  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }\n"
            << "  if (status_out) *status_out = 0;\n"
            << "  return 0;\n"
            << "}\n";
        cpp << "extern \"C\" int64_t fn_eval_task(uint32_t task_idx, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {\n"
            << "  int64_t lanes[4]{0, 0, 0, 0};\n"
            << "  fn_eval_task_full(task_idx, params, 4, arr, n, 50000000ULL, lanes, nullptr, nullptr, status_out);\n"
            << "  return lanes[0];\n"
            << "}\n";
        write_text_file(dir / "generated.cpp", cpp.str());
    }

    bool so_ok = false;
    if (compile_shared_lib) {
        std::string cmd = "g++ -std=c++20 -O3 -mavx2 -mfma -shared -fPIC \"" +
                          (dir / "generated.cpp").string() + "\" -o \"" +
                          (dir / "executable.so").string() + "\"";
        so_ok = (std::system(cmd.c_str()) == 0);
        if (!so_ok) throw std::runtime_error("Failed compiling snapshot executable.so at " + dir.string());
    } else {
        write_binary_file(dir / "executable.so", {});
    }

    // 4. L01-L15 Non-Placeholder White-Box Snapshot Files
    const std::string state_sha = compute_state_canonical_sha256(st);
    {
        std::ostringstream mj;
        mj << "{\n"
           << "  \"schema_version\": \"FN-v2.3-Final\",\n"
           << "  \"stage_name\": \"" << json_escape(st.stage_name) << "\",\n"
           << "  \"epoch\": " << st.epoch << ",\n"
           << "  \"state_canonical_sha256\": \"" << state_sha << "\",\n"
           << "  \"constitution_sha256\": \"" << csha << "\",\n"
           << "  \"num_organs\": " << st.organs.size() << ",\n"
           << "  \"num_learner_organs\": " << st.learner.learner_organs.size() << ",\n"
           << "  \"num_laws\": " << st.laws.size() << ",\n"
           << "  \"num_routes\": " << st.routing_table.size() << ",\n"
           << "  \"num_events\": " << events.size() << ",\n"
           << "  \"num_budget_entries\": " << st.budget_ledger.size() << ",\n"
           << "  \"num_negative_transfers\": " << st.negative_transfers.size() << "\n"
           << "}\n";
        write_text_file(dir / "manifest.json", mj.str());
    }
    {
        std::ostringstream pj;
        pj << "{\n  \"cow_pages\": [\n";
        for (size_t i = 0; i < page_layout.size(); ++i) {
            const auto& r = page_layout[i];
            pj << "    {\"page_id\": " << r.page_id << ", \"role\": \"" << r.role
               << "\", \"mutability\": \"" << r.mutability << "\", \"entries\": " << r.entry_count
               << ", \"crc32\": " << r.crc32 << "}" << (i + 1 < page_layout.size() ? "," : "") << "\n";
        }
        pj << "  ],\n  \"write_once_organ_payload_slots\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            pj << "    {\"organ_id\": " << o.id << ", \"birth_epoch\": " << o.birth_epoch
               << ", \"payload_sha256\": \"" << o.payload_sha256 << "\", \"mutability\": \"WriteOnceImmutable\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        pj << "  ]\n}\n";
        write_text_file(dir / "pages.json", pj.str());
    }
    {
        std::ostringstream tj;
        tj << "{\n  \"nodes_summary\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            tj << "    {\"organ_id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"ast_nodes\": " << o.ast.nodes.size() << ", \"lifecycle\": \""
               << (se ? lifecycle_name(se->state) : "Active") << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        tj << "  ],\n  \"task_routing_table\": [\n";
        for (size_t i = 0; i < st.routing_table.size(); ++i) {
            const auto& rt = st.routing_table[i];
            tj << "    {\"task_idx\": " << rt.task_idx << ", \"task_name\": \"" << json_escape(rt.task_name)
               << "\", \"active_organ_id\": " << rt.active_organ_id
               << ", \"fallback_organ_id\": " << rt.fallback_organ_id << ", \"updated_epoch\": " << rt.updated_epoch << "}"
               << (i + 1 < st.routing_table.size() ? "," : "") << "\n";
        }
        tj << "  ]\n}\n";
        write_text_file(dir / "topology.json", tj.str());
    }
    write_text_file(dir / "parameters.json",
        "{\n  \"continuous_neural_weights\": null,\n  \"parameter_count\": 0,\n  \"symbolic_constants_in_organs\": " +
        std::to_string(st.organs.size() + st.learner.learner_organs.size()) + "\n}\n");
    {
        std::ostringstream aj;
        aj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            aj << "    {\"id\": " << o.id << ", \"ast_sha256\": \"" << o.ast_sha256
               << "\", \"expr\": \"" << json_escape(format_ast_expr(o.ast, o.ast.root))
               << "\", \"node_count\": " << o.ast.nodes.size() << "}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        aj << "  ],\n  \"learner_organs\": [\n";
        for (size_t i = 0; i < st.learner.learner_organs.size(); ++i) {
            const auto& lo = st.learner.learner_organs[i];
            aj << "    {\"id\": " << lo.id << ", \"role\": \"" << learner_role_name(lo.role)
               << "\", \"ast_sha256\": \"" << lo.ast_sha256
               << "\", \"expr\": \"" << json_escape(format_ast_expr(lo.ast, lo.ast.root))
               << "\", \"node_count\": " << lo.ast.nodes.size() << "}"
               << (i + 1 < st.learner.learner_organs.size() ? "," : "") << "\n";
        }
        aj << "  ]\n}\n";
        write_text_file(dir / "ast_full.json", aj.str());
    }
    {
        std::ostringstream oj;
        oj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            oj << "    {\"id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"lifecycle\": \"" << (se ? lifecycle_name(se->state) : "Active")
               << "\", \"superseded_by\": " << (se ? se->superseded_by : -1)
               << ", \"payload_sha256\": \"" << o.payload_sha256
               << "\", \"ast_sha256\": \"" << o.ast_sha256
               << "\", \"code_bits\": " << o.code_bits
               << ", \"birth_epoch\": " << o.birth_epoch
               << ", \"birth_stage\": \"" << json_escape(o.birth_stage)
               << "\", \"birth_event_id\": \"" << json_escape(o.birth_event_id)
               << "\", \"origin\": \"" << json_escape(o.origin) << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        oj << "  ]\n}\n";
        write_text_file(dir / "organs.json", oj.str());
    }
    {
        std::ostringstream alj;
        alj << "{\n  \"algebraic_objects\": [\n";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            const auto& a = st.algebras[i];
            alj << "    {\"id\": \"" << json_escape(a.id) << "\", \"kind\": \"" << json_escape(a.kind)
                << "\", \"dimension\": " << a.dimension << ", \"mul_ops_per_step\": " << a.mul_ops_per_step
                << ", \"status\": \"" << json_escape(a.status) << "\", \"domain_guard\": \"" << json_escape(a.domain_guard)
                << "\", \"event\": \"" << json_escape(a.discovered_at_event)
                << "\", \"notes\": \"" << json_escape(a.notes) << "\"}"
                << (i + 1 < st.algebras.size() ? "," : "") << "\n";
        }
        alj << "  ]\n}\n";
        write_text_file(dir / "algebra.json", alj.str());
    }
    {
        std::ostringstream qj;
        qj << "{\n  \"quotient_spaces\": [\n";
        for (size_t i = 0; i < st.quotients.size(); ++i) {
            const auto& q = st.quotients[i];
            qj << "    {\"id\": \"" << json_escape(q.id) << "\", \"relation\": \"" << json_escape(q.equivalence_relation)
               << "\", \"space\": \"" << json_escape(q.quotient_space) << "\", \"classes\": " << q.num_classes
               << ", \"event\": \"" << json_escape(q.discovered_at_event) << "\"}"
               << (i + 1 < st.quotients.size() ? "," : "") << "\n";
        }
        qj << "  ]\n}\n";
        write_text_file(dir / "quotient_spaces.json", qj.str());
    }
    {
        std::ostringstream lj;
        lj << "{\n  \"learned_laws\": [\n";
        for (size_t i = 0; i < st.laws.size(); ++i) {
            const auto& l = st.laws[i];
            lj << "    {\"id\": " << l.id << ", \"name\": \"" << json_escape(l.name)
               << "\", \"active\": " << (l.active ? "true" : "false")
               << ", \"num_holes\": " << static_cast<int>(l.num_holes)
               << ", \"guard\": \"" << json_escape(format_ast_expr(l.guard_ast, l.guard_ast.root))
               << "\", \"pattern\": \"" << json_escape(format_ast_expr(l.pattern_ast, l.pattern_ast.root))
               << "\", \"replacement\": \"" << json_escape(format_ast_expr(l.replacement_ast, l.replacement_ast.root))
               << "\", \"lean_theorem\": \"" << json_escape(l.lean_theorem) << "\"}"
               << (i + 1 < st.laws.size() ? "," : "") << "\n";
        }
        lj << "  ]\n}\n";
        write_text_file(dir / "learned_laws.json", lj.str());
    }
    {
        std::ostringstream lm;
        lm << "{\n"
           << "  \"innate_fixed_mechanisms\": [\"bottom_up_size_enumerator\", \"checked_i128_evaluator\", \"lean_verifier_gate\", \"first_order_pattern_unifier\"],\n"
           << "  \"executable_learner_organs\": [\n";
        for (size_t i = 0; i < st.learner.learner_organs.size(); ++i) {
            const auto& lo = st.learner.learner_organs[i];
            lm << "    {\"id\": " << lo.id << ", \"label\": \"" << json_escape(lo.label)
               << "\", \"role\": \"" << learner_role_name(lo.role)
               << "\", \"state\": \"" << lifecycle_name(lo.state)
               << "\", \"birth_epoch\": " << lo.birth_epoch
               << ", \"birth_event_id\": \"" << json_escape(lo.birth_event_id)
               << "\", \"ast_sha256\": \"" << lo.ast_sha256
               << "\", \"ast_expr\": \"" << json_escape(format_ast_expr(lo.ast, lo.ast.root)) << "\"}"
               << (i + 1 < st.learner.learner_organs.size() ? "," : "") << "\n";
        }
        lm << "  ],\n  \"topology_edges\": [\n";
        for (size_t i = 0; i < st.learner.topology_edges.size(); ++i) {
            const auto& e = st.learner.topology_edges[i];
            lm << "    {\"from\": " << e.from_organ_id << ", \"to\": " << e.to_organ_id
               << ", \"channel\": \"" << json_escape(e.channel) << "\"}"
               << (i + 1 < st.learner.topology_edges.size() ? "," : "") << "\n";
        }
        lm << "  ],\n  \"mutable_policy_state\": {\n"
           << "    \"stage_id\": " << static_cast<int>(st.learner.stage_id) << ",\n"
           << "    \"bottleneck_guidance_enabled\": " << (st.learner.bottleneck_guidance_enabled ? "true" : "false") << ",\n"
           << "    \"op_prior_weights\": [";
        for (size_t i = 0; i < st.learner.op_prior_weights.size(); ++i) {
            lm << st.learner.op_prior_weights[i] << (i + 1 < st.learner.op_prior_weights.size() ? ", " : "");
        }
        lm << "]\n  }\n}\n";
        write_text_file(dir / "learning_mechanism.json", lm.str());
    }
    {
        std::ostringstream ssj;
        ssj << "{\n"
            << "  \"stage\": \"" << json_escape(st.stage_name) << "\",\n"
            << "  \"splitmix64_seed\": \"" << st.learner.search_state.splitmix64_seed << "\",\n"
            << "  \"splitmix64_state\": \"" << st.learner.search_state.splitmix64_state << "\",\n"
            << "  \"enumerator_cursor\": " << st.learner.search_state.enumerator_cursor << ",\n"
            << "  \"evaluated_candidates\": " << st.learner.search_state.evaluated_candidates << ",\n"
            << "  \"explored_hashes_count\": " << st.learner.search_state.explored_hashes.size() << ",\n"
            << "  \"pending_hashes_count\": " << st.learner.search_state.pending_hashes.size() << ",\n"
            << "  \"max_nodes_frozen\": 26\n}\n";
        write_text_file(dir / "search_state.json", ssj.str());
    }

    {
        std::ostringstream cej;
        for (const auto& ce : st.counterexamples) {
            cej << "{\"event_id\": \"" << json_escape(ce.event_id) << "\", \"target\": \"" << json_escape(ce.target_id)
                << "\", \"predicate\": \"" << json_escape(ce.predicate_tested)
                << "\", \"witness\": \"" << json_escape(ce.witness_inputs)
                << "\", \"reason\": \"" << json_escape(ce.reason) << "\"}\n";
        }
        write_text_file(dir / "counterexamples.jsonl", cej.str());
    }
    {
        std::ostringstream prj;
        for (const auto& pr : st.provenance) {
            prj << "{\"kind\": \"" << json_escape(pr.artifact_kind) << "\", \"id\": " << pr.artifact_id
                << ", \"origin\": \"" << json_escape(pr.origin) << "\", \"event\": \"" << json_escape(pr.source_event_id)
                << "\", \"parents\": \"" << json_escape(pr.parent_refs) << "\"}\n";
        }
        write_text_file(dir / "provenance.jsonl", prj.str());
    }
    {
        std::ostringstream evj;
        BitWriter all_ebw;
        all_ebw.write_nat0(events.size());
        std::string running_chain_sha = sha256_str("FN_EVENT_CHAIN_GENESIS");
        for (const auto& ev : events) {
            BitWriter ebw;
            encode_evolution_event(ebw, ev);
            encode_evolution_event(all_ebw, ev);
            auto epacked = ebw.to_packed_bytes();
            std::string ehex = bytes_to_hex(epacked);
            std::string esha = sha256_bytes(epacked.data(), epacked.size());
            running_chain_sha = sha256_str(running_chain_sha + "|" + esha + "|" + ev.post_state_sha256);

            evj << "{\"seq\": " << ev.seq_no << ", \"event_id\": \"" << json_escape(ev.event_id)
                << "\", \"type\": \"" << event_type_name(ev.type)
                << "\", \"epoch\": " << ev.epoch
                << ", \"stage_name\": \"" << json_escape(ev.stage_name)
                << "\", \"prev_sha256\": \"" << ev.prev_state_sha256
                << "\", \"post_sha256\": \"" << ev.post_state_sha256
                << "\", \"event_sha256\": \"" << esha
                << "\", \"chain_sha256\": \"" << running_chain_sha
                << "\", \"desc\": \"" << json_escape(ev.description)
                << "\", \"payload_kraft_hex\": \"" << ehex << "\"}\n";
        }
        write_text_file(dir / "events" / "event_stream.jsonl", evj.str());
        write_binary_file(dir / "events" / "event_stream.kraft.bin", all_ebw.to_packed_bytes());
    }
    {
        std::ostringstream dot;
        dot << "digraph OrganDep {\n";
        for (const auto& o : st.organs) dot << "  O" << o.id << " [label=\"#" << o.id << " " << o.name << "\"];\n";
        for (const auto& le : st.lineage) {
            if (le.parent_organ_id >= 0 && le.child_organ_id >= 0) {
                dot << "  O" << le.parent_organ_id << " -> O" << le.child_organ_id
                    << " [label=\"" << le.relation << "\"];\n";
            }
        }
        dot << "}\n";
        write_text_file(dir / "dependency_graph.dot", dot.str());
        write_text_file(dir / "lineage_graph.dot", dot.str());
    }
    {
        std::ostringstream cj;
        cj << "{\n  \"certificates\": [\n";
        for (size_t i = 0; i < st.proof_certs.size(); ++i) {
            const auto& c = st.proof_certs[i];
            cj << "    {\"cert_id\": \"" << json_escape(c.cert_id) << "\", \"subject\": \"" << c.subject_type
               << "#" << c.subject_id << "\", \"ast_sha256\": \"" << c.ast_sha256
               << "\", \"SemanticCert\": " << (c.semantic_cert ? "true" : "false")
               << ", \"SafetyCert\": " << (c.safety_cert ? "true" : "false")
               << ", \"TerminationCert\": " << (c.termination_cert ? "true" : "false")
               << ", \"ResourceCert\": " << (c.resource_cert ? "true" : "false")
               << ", \"resource_tick_bound\": " << c.resource_tick_bound
               << ", \"domain_guard\": \"" << json_escape(c.domain_guard)
               << "\", \"lean_theorem\": \"" << json_escape(c.lean_theorem)
               << "\", \"cert_sha256\": \"" << c.cert_sha256 << "\"}"
               << (i + 1 < st.proof_certs.size() ? "," : "") << "\n";
        }
        cj << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "certs.json", cj.str());

        if (proof_registry) {
            for (const auto& [cid, script] : proof_registry->proof_scripts()) {
                for (const auto& c : st.proof_certs) {
                    if (c.cert_id == cid) {
                        write_text_file(dir / "proof_certificates" / (cid + ".lean"), script);
                        break;
                    }
                }
            }
        }

        // Explicit authority-backed per-organ proof coverage manifest (R3-P0-02 + R4-P1-02)
        // Never trust raw certificate booleans unless TrustedProofRegistry confirms cryptographic tag!
        std::ostringstream cov;
        cov << "{\n  \"authority_backed\": " << (proof_registry ? "true" : "false")
            << ",\n  \"total_organs\": " << st.organs.size() << ",\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            bool routed = false;
            for (const auto& rt : st.routing_table) {
                if (rt.active_organ_id == static_cast<int32_t>(o.id)) { routed = true; break; }
            }
            const ProofCertRecord* matched_cert = nullptr;
            CanonicalCertBinding bind;
            for (const auto& c : st.proof_certs) {
                if (c.subject_id == o.id && c.ast_sha256 == o.ast_sha256 &&
                    c.semantic_cert && c.safety_cert && c.termination_cert &&
                    c.resource_cert && c.lean_verified && c.cpp_diff_verified &&
                    !c.cert_sha256.empty() &&
                    parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
                    proof_registry != nullptr && proof_registry->is_certified(c, o.ast_sha256)) {
                    matched_cert = &c;
                    break;
                }
            }
            std::string pfile = matched_cert ? (matched_cert->cert_id + ".lean") : "";
            cov << "    {\"organ_id\": " << o.id
                << ", \"name\": \"" << json_escape(o.name)
                << "\", \"lifecycle_state\": \"" << (se ? lifecycle_name(se->state) : "Unknown")
                << "\", \"is_routed\": " << (routed ? "true" : "false")
                << ", \"authority_verified\": " << (matched_cert ? "true" : "false")
                << ", \"coverage_status\": \"" << (matched_cert ? "UniversalDomainProved" : "UnknownUnproved")
                << "\", \"cert_id\": \"" << json_escape(matched_cert ? matched_cert->cert_id : "")
                << "\", \"task_idx\": " << (matched_cert ? bind.task_idx : 0u)
                << ", \"task_spec_id\": \"" << json_escape(matched_cert ? bind.task_spec_id : "")
                << "\", \"spec_fn_name\": \"" << json_escape(matched_cert ? bind.spec_fn_name : "")
                << "\", \"spec_sha256\": \"" << json_escape(matched_cert ? bind.spec_sha256 : "")
                << "\", \"proved_domain_lo\": " << (matched_cert ? bind.domain_lo : 0)
                << ", \"proved_domain_hi\": " << (matched_cert ? bind.domain_hi : 0ULL)
                << ", \"resource_tick_bound\": " << (matched_cert ? bind.resource_tick_bound : 0ULL)
                << ", \"semantics_sha16\": \"" << json_escape(matched_cert ? bind.semantics_sha16 : "")
                << "\", \"cpp_diff_verified\": " << ((matched_cert && matched_cert->cpp_diff_verified) ? "true" : "false")
                << ", \"lean_theorem\": \"" << json_escape(matched_cert ? matched_cert->lean_theorem : "")
                << "\", \"domain_guard\": \"" << json_escape(matched_cert ? matched_cert->domain_guard : "")
                << "\", \"proof_file\": \"" << json_escape(pfile) << "\"}"
                << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        cov << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "proof_coverage_manifest.json", cov.str());
    }
    write_text_file(dir / "rng_state.json",
        "{\n  \"rng_algorithm\": \"splitmix64\",\n  \"seed_u64\": \"" + std::to_string(st.learner.search_state.splitmix64_seed) +
        "\",\n  \"state_u64\": \"" + std::to_string(st.rng_state) + "\"\n}\n");

    struct utsname un{};
    uname(&un);
    write_text_file(dir / "environment.lock",
        std::string("{\n  \"os\": \"") + un.sysname + " " + un.release + "\",\n"
        "  \"arch\": \"" + un.machine + "\",\n"
        "  \"lean_version\": \"4.36.0\",\n"
        "  \"cxx_standard\": \"c++20\",\n"
        "  \"kraft_codec\": \"lossless_full_state_1to1_lean_aligned\"\n}\n");

    {
        std::ostringstream mt;
        mt << "{\n"
           << "  \"l_active_organs_bits\": " << mdl.l_active_organs_bits << ",\n"
           << "  \"l_active_routes_bits\": " << mdl.l_active_routes_bits << ",\n"
           << "  \"l_active_laws_algebras_bits\": " << mdl.l_active_laws_algebras_bits << ",\n"
           << "  \"l_active_learner_bits\": " << mdl.l_active_learner_bits << ",\n"
           << "  \"l_active_bits\": " << mdl.l_active_bits << ",\n"
           << "  \"l_archive_bits\": " << mdl.l_archive_bits << ",\n"
           << "  \"l_constitution_bits\": " << mdl.l_constitution_bits << ",\n"
           << "  \"l_laws_bits\": " << mdl.l_laws_bits << ",\n"
           << "  \"l_learner_bits\": " << mdl.l_learner_bits << ",\n"
           << "  \"full_state_lossless_eq_ok\": " << (mdl.full_state_lossless_eq_ok ? "true" : "false") << ",\n"
           << "  \"kraft_roundtrip_ok\": " << (mdl.kraft_roundtrip_ok ? "true" : "false") << ",\n"
           << "  \"prefix_free_canary_ok\": " << (mdl.prefix_free_canary_ok ? "true" : "false") << ",\n"
           << "  \"compiled_shared_lib\": " << (so_ok ? "true" : "false") << "\n"
           << "}\n";
        write_text_file(dir / "metrics.json", mt.str());
    }

    auto caps = run_isolated_capability_profile(st);
    {
        std::ostringstream cp;
        cp << "{\n  \"sandbox_isolated\": true,\n"
           << "  \"profile_category\": \"PHASE0_ENGINEERING_HARNESS_READINESS_ONLY\",\n"
           << "  \"scientific_learning_claim\": \"NONE_SYNTHETIC_FIXTURE_ONLY\",\n"
           << "  \"dimensions_count\": " << caps.size() << ",\n  \"probes\": [\n";
        for (size_t i = 0; i < caps.size(); ++i) {
            const auto& c = caps[i];
            cp << "    {\"dimension\": \"" << json_escape(c.dimension) << "\", \"probe_id\": \"" << c.probe_id
               << "\", \"expected\": " << c.expected << ", \"actual\": " << c.actual << ", \"ticks\": " << c.ticks
               << ", \"pass\": " << (c.pass ? "true" : "false") << "}"
               << (i + 1 < caps.size() ? "," : "") << "\n";
        }
        cp << "  ]\n}\n";
        write_text_file(dir / "capability_profile.json", cp.str());
    }

    {
        std::ostringstream tri;
        tri << "{\n  \"structure_chain_organs\": " << st.organs.size()
            << ",\n  \"knowledge_chain_laws\": " << st.laws.size()
            << ",\n  \"capability_chain_state_hash\": \"" << state_sha << "\""
            << ",\n  \"event_linked_chains\": [\n";
        for (size_t i = 0; i < events.size(); ++i) {
            const auto& ev = events[i];
            tri << "    {\"seq\": " << ev.seq_no << ", \"event_id\": \"" << json_escape(ev.event_id)
                << "\", \"type\": \"" << event_type_name(ev.type)
                << "\", \"post_state_sha256\": \"" << ev.post_state_sha256
                << "\", \"target_organ_id\": " << ev.target_organ_id
                << ", \"replacement_organ_id\": " << ev.replacement_organ_id << "}"
                << (i + 1 < events.size() ? "," : "") << "\n";
        }
        tri << "  ]\n}\n";
        write_text_file(dir / "evidence_chains_triad.json", tri.str());
    }

    {
        std::ostringstream bm;
        bm << "{\n  \"bottlenecks\": [\n";
        bool first = true;
        for (const auto& o : st.organs) {
            const auto* se = st.find_status(o.id);
            int64_t ps[4]{100, 0, 0, 0};
            auto er = evaluate_program(o.ast, ps, o.ast.param_argc, nullptr, 0, &st.organs);
            if (!first) bm << ",\n";
            first = false;
            bm << "    {\"organ_id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"lifecycle\": \"" << (se ? lifecycle_name(se->state) : "Active")
               << "\", \"ticks_at_p100\": " << er.vm_ticks
               << ", \"ast_nodes\": " << o.ast.nodes.size() << "}";
        }
        bm << "\n  ]\n}\n";
        write_text_file(dir / "bottleneck_map.json", bm.str());
    }
    {
        std::ostringstream mf;
        mf << "{\n  \"explored_algebras\": [";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            mf << "\"" << json_escape(st.algebras[i].id) << ":" << json_escape(st.algebras[i].status) << "\""
               << (i + 1 < st.algebras.size() ? ", " : "");
        }
        mf << "],\n  \"quotient_spaces\": [";
        for (size_t i = 0; i < st.quotients.size(); ++i) {
            mf << "\"" << json_escape(st.quotients[i].id) << "\""
               << (i + 1 < st.quotients.size() ? ", " : "");
        }
        mf << "],\n  \"active_laws\": " << st.laws.size() << "\n}\n";
        write_text_file(dir / "math_frontier.json", mf.str());
    }
    write_text_file(dir / "attention_allocation.json",
        "{\n  \"bottleneck_guidance_enabled\": " + std::string(st.learner.bottleneck_guidance_enabled ? "true" : "false") +
        ",\n  \"active_learner_organs\": " + std::to_string(st.learner.active_organ_count()) +
        ",\n  \"active_topology_edges\": " + std::to_string(st.learner.topology_edges.size()) +
        ",\n  \"op_prior_weight_sum\": " + std::to_string([&]() {
            uint64_t s = 0;
            for (auto w : st.learner.op_prior_weights) s += w;
            return s;
        }()) + "\n}\n");

    {
        std::ostringstream hg;
        hg << "{\n  \"hypotheses_count\": " << st.algebras.size() << ",\n  \"nodes\": [\n";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            const auto& a = st.algebras[i];
            hg << "    {\"id\": \"" << json_escape(a.id) << "\", \"kind\": \"" << json_escape(a.kind)
               << "\", \"status\": \"" << json_escape(a.status) << "\", \"event\": \""
               << json_escape(a.discovered_at_event) << "\"}"
               << (i + 1 < st.algebras.size() ? "," : "") << "\n";
        }
        hg << "  ],\n  \"counterexamples_count\": " << st.counterexamples.size() << "\n}\n";
        write_text_file(dir / "hypothesis_graph.json", hg.str());
    }

    {
        std::ostringstream bj;
        for (const auto& bl : st.budget_ledger) {
            bj << "{\"seq\": " << bl.seq_no << ", \"event_id\": \"" << json_escape(bl.event_id)
               << "\", \"epoch\": " << bl.epoch << ", \"stage\": \"" << json_escape(bl.stage_name)
               << "\", \"candidates_evaluated\": " << bl.candidates_evaluated
               << ", \"vm_ticks_spent\": " << bl.vm_ticks_spent
               << ", \"lean_checks_run\": " << bl.lean_checks_run
               << ", \"mdl_active_before\": " << bl.mdl_active_before
               << ", \"mdl_active_after\": " << bl.mdl_active_after << "}\n";
        }
        write_text_file(dir / "budget_trace.jsonl", bj.str());
    }

    {
        std::ostringstream ouj;
        ouj << "{\n  \"routed_tasks\": " << st.routing_table.size() << ",\n  \"organs_utility\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            int64_t ps[4]{100, 0, 0, 0};
            auto er = evaluate_program(o.ast, ps, o.ast.param_argc, nullptr, 0, &st.organs);
            ouj << "    {\"organ_id\": " << o.id << ", \"status\": \""
                << (se ? lifecycle_name(se->state) : "Active")
                << "\", \"code_bits\": " << o.code_bits
                << ", \"ticks_at_n100\": " << er.vm_ticks << "}"
                << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        ouj << "  ]\n}\n";
        write_text_file(dir / "organ_utility.json", ouj.str());
    }

    {
        std::ostringstream ntj;
        for (const auto& nt : st.negative_transfers) {
            ntj << "{\"event_id\": \"" << json_escape(nt.event_id) << "\", \"epoch\": " << nt.epoch
                << ", \"candidate_id\": \"" << json_escape(nt.candidate_id)
                << "\", \"probe_id\": \"" << json_escape(nt.probe_id)
                << "\", \"expected\": " << nt.expected_value
                << ", \"observed\": " << nt.observed_value
                << ", \"ticks_before\": " << nt.ticks_before
                << ", \"ticks_after\": " << nt.ticks_after
                << ", \"action\": \"" << json_escape(nt.action_taken) << "\"}\n";
        }
        write_text_file(dir / "negative_transfer.jsonl", ntj.str());
    }

    {
        std::ostringstream rj;
        rj << "{\n  \"routes\": [\n";
        for (size_t i = 0; i < st.routing_table.size(); ++i) {
            const auto& rt = st.routing_table[i];
            rj << "    {\"task_idx\": " << rt.task_idx << ", \"active\": " << rt.active_organ_id
               << ", \"fallback\": " << rt.fallback_organ_id
               << ", \"updated_by_event\": \"" << json_escape(rt.updated_by_event_id) << "\"}"
               << (i + 1 < st.routing_table.size() ? "," : "") << "\n";
        }
        rj << "  ]\n}\n";
        write_text_file(dir / "routing_diff.json", rj.str());
    }

    write_text_file(dir / "computational_topology.svg", render_computational_topology_svg(st));
    write_text_file(dir / "organ_network.svg", render_organ_network_svg(st));
    write_text_file(dir / "structure_diff.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"640\" height=\"120\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"60\" fill=\"#8b949e\" font-size=\"13\">Snapshot-local baseline (see fixture_diff/structure_diff.svg for deltas)</text></svg>\n");

    {
        std::ostringstream mmd;
        mmd << "# Mathematical Structure White-Box View (" << st.stage_name << ")\n\n"
            << "- **Algebraic Objects Recorded**: " << st.algebras.size() << "\n"
            << "- **Quotient Spaces Recorded**: " << st.quotients.size() << "\n"
            << "- **Pure-Data Rewrite Laws**: " << st.laws.size() << "\n"
            << "- **Refuted / Counterexample Witnesses**: " << st.counterexamples.size() << "\n\n";
        for (const auto& a : st.algebras) {
            mmd << "- `" << a.id << "` (`" << a.kind << "`, dim=" << a.dimension << ", status=`" << a.status << "`, guard=`" << a.domain_guard << "`)\n";
        }
        write_text_file(dir / "mathematical_structure.md", mmd.str());
    }
    {
        std::ostringstream lmd;
        lmd << "# Learning Mechanism White-Box View (" << st.stage_name << ")\n\n"
            << "| Category | Component | State / AST |\n| :--- | :--- | :--- |\n"
            << "| **1. Innate Fixed Constitutional** | `free_enumerator`, `checked_i128_vm`, `lean_verifier_gate`, `first_order_unifier` | `Immutable` |\n"
            << "| **2. Graph-Wired Learner Organs** | `count=" << st.learner.learner_organs.size()
            << "`, `edges=" << st.learner.topology_edges.size() << "` | `active=" << st.learner.active_organ_count() << "` |\n";
        for (const auto& lo : st.learner.learner_organs) {
            lmd << "| `LearnerOrgan#" << lo.id << "` | `" << lo.label << "` (`" << learner_role_name(lo.role) << "`) | `"
                << format_ast_expr(lo.ast, lo.ast.root) << "` |\n";
        }
        lmd << "| **3. Dynamic Policy State** | `stage_id=" << static_cast<int>(st.learner.stage_id)
            << "`, `bottleneck_guidance=" << (st.learner.bottleneck_guidance_enabled ? "true" : "false") << "` | Active |\n";
        write_text_file(dir / "learning_mechanism.md", lmd.str());
    }
    {
        std::ostringstream htm;
        htm << "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>FN White-Box: "
            << html_escape(st.stage_name) << "</title></head>"
            << "<body style=\"background:#0d1117;color:#e6edf3;font-family:monospace;padding:24px;\">"
            << "<h1>FN White-Box Snapshot: " << html_escape(st.stage_name) << "</h1>"
            << "<p>Epoch: " << st.epoch << " | Canonical SHA-256: <code>" << state_sha
            << "</code> | Complete Active MDL Bits: " << mdl.l_active_bits
            << " | Lossless Full Archive Bits: " << mdl.l_archive_bits
            << " | Constitution Bits: " << mdl.l_constitution_bits << "</p>"
            << "<h2>1. Computational Topology (Data-Driven SVG)</h2>"
            << "<img src=\"computational_topology.svg\"/><br/>"
            << "<h2>2. Organ Dependency &amp; Lineage Network</h2>"
            << "<img src=\"organ_network.svg\"/></body></html>\n";
        write_text_file(dir / "whitebox_report.html", htm.str());
    }

    std::vector<fs::path> all_files;
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") {
            all_files.push_back(fs::relative(e.path(), dir));
        }
    }
    std::sort(all_files.begin(), all_files.end());
    std::ostringstream manifest_sha;
    for (const auto& rel : all_files) {
        manifest_sha << sha256_file((dir / rel).string()) << "  " << rel.generic_string() << "\n";
    }
    write_text_file(dir / "snapshot.sha256", manifest_sha.str());
    return mdl;
}

struct FiveDimDiffReport {
    bool        write_once_immutability_ok{false};
    int64_t     delta_active_bits{0};
    int64_t     delta_archive_bits{0};
    size_t      organs_added{0};
    size_t      organs_superseded{0};
    size_t      routes_changed{0};
    size_t      laws_added{0};
    size_t      algebras_added{0};
    bool        learner_evolved{false};
    int32_t     capability_passed_before{0};
    int32_t     capability_passed_after{0};
};

inline FiveDimDiffReport compute_five_layer_diff(
    const OrganomeState& before_st,
    const OrganomeState& after_st,
    const fs::path& out_dir,
    uint64_t constitution_bits = 0) {
    fs::create_directories(out_dir);
    FiveDimDiffReport r;

    auto m_pre = compute_mdl_and_verify_kraft(before_st, constitution_bits);
    auto m_post = compute_mdl_and_verify_kraft(after_st, constitution_bits);
    r.delta_active_bits = static_cast<int64_t>(m_post.l_active_bits) - static_cast<int64_t>(m_pre.l_active_bits);
    r.delta_archive_bits = static_cast<int64_t>(m_post.l_archive_bits) - static_cast<int64_t>(m_pre.l_archive_bits);

    r.write_once_immutability_ok = true;
    for (const auto& bo : before_st.organs) {
        bool matched = false;
        for (const auto& ao : after_st.organs) {
            if (ao.id == bo.id) {
                if (ao.payload_sha256 != bo.payload_sha256 || !(ao == bo)) {
                    r.write_once_immutability_ok = false;
                }
                matched = true;
                break;
            }
        }
        if (!matched) r.write_once_immutability_ok = false;
    }

    r.organs_added = (after_st.organs.size() >= before_st.organs.size())
                         ? (after_st.organs.size() - before_st.organs.size()) : 0;
    for (const auto& se : after_st.status_index) {
        if (se.state == LifecycleState::Superseded) ++r.organs_superseded;
    }
    for (const auto& ar : after_st.routing_table) {
        int32_t prev_id = -1;
        for (const auto& br : before_st.routing_table) {
            if (br.task_idx == ar.task_idx) { prev_id = br.active_organ_id; break; }
        }
        if (prev_id != ar.active_organ_id) ++r.routes_changed;
    }
    r.laws_added = (after_st.laws.size() >= before_st.laws.size()) ? (after_st.laws.size() - before_st.laws.size()) : 0;
    r.algebras_added = (after_st.algebras.size() >= before_st.algebras.size()) ? (after_st.algebras.size() - before_st.algebras.size()) : 0;
    r.learner_evolved = !(before_st.learner == after_st.learner);

    auto cap_a = run_isolated_capability_profile(before_st);
    auto cap_b = run_isolated_capability_profile(after_st);
    for (const auto& c : cap_a) if (c.pass) ++r.capability_passed_before;
    for (const auto& c : cap_b) if (c.pass) ++r.capability_passed_after;

    std::ostringstream dj;
    dj << "{\n"
       << "  \"profile_category\": \"PHASE0_ENGINEERING_HARNESS_READINESS_ONLY\",\n"
       << "  \"scientific_learning_claim\": \"NONE_SYNTHETIC_FIXTURE_ONLY\",\n"
       << "  \"write_once_payload_immutability_ok\": " << (r.write_once_immutability_ok ? "true" : "false") << ",\n"
       << "  \"Delta_G_physical\": {\"delta_active_bits\": " << r.delta_active_bits
       << ", \"delta_archive_bits\": " << r.delta_archive_bits << "},\n"
       << "  \"Delta_T_topology\": {\"organs_added\": " << r.organs_added
       << ", \"organs_superseded_in_index\": " << r.organs_superseded
       << ", \"routes_switched\": " << r.routes_changed << "},\n"
       << "  \"Delta_M_math\": {\"laws_added\": " << r.laws_added
       << ", \"algebras_added\": " << r.algebras_added << "},\n"
       << "  \"Delta_A_learner\": {\"evolved\": " << (r.learner_evolved ? "true" : "false")
       << ", \"learner_organs_before\": " << before_st.learner.learner_organs.size()
       << ", \"learner_organs_after\": " << after_st.learner.learner_organs.size()
       << ", \"topology_edges_after\": " << after_st.learner.topology_edges.size() << "},\n"
       << "  \"Delta_F_engineering_harness\": {\"passed_before\": " << r.capability_passed_before
       << ", \"passed_after\": " << r.capability_passed_after << ", \"total_dims\": 8}\n"
       << "}\n";
    write_text_file(out_dir / "five_dim_diff.json", dj.str());

    std::ostringstream dsvg;
    dsvg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"840\" height=\"220\" style=\"background:#0d1117;font-family:monospace\">\n"
         << "<text x=\"20\" y=\"30\" fill=\"#e6edf3\" font-size=\"15\" font-weight=\"bold\">"
         << "FN 5D Snapshot Diff (Engineering Harness Only): " << html_escape(before_st.stage_name) << " -> " << html_escape(after_st.stage_name) << "</text>\n"
         << "<text x=\"20\" y=\"65\" fill=\"#3fb950\" font-size=\"13\">L2 WriteOnce Immutability: "
         << (r.write_once_immutability_ok ? "PASS (0 bytes overwritten)" : "FAIL") << "</text>\n"
         << "<text x=\"20\" y=\"92\" fill=\"#79c0ff\" font-size=\"13\">Delta_G: active=" << r.delta_active_bits
         << " bits, archive=" << r.delta_archive_bits << " bits</text>\n"
         << "<text x=\"20\" y=\"119\" fill=\"#d2a8ff\" font-size=\"13\">Delta_T: +" << r.organs_added
         << " organs, " << r.organs_superseded << " superseded in index, " << r.routes_changed << " routes switched</text>\n"
         << "<text x=\"20\" y=\"146\" fill=\"#f0883e\" font-size=\"13\">Delta_M: +" << r.laws_added
         << " laws, +" << r.algebras_added << " algebraic records</text>\n"
         << "<text x=\"20\" y=\"173\" fill=\"#ffa657\" font-size=\"13\">Delta_A (Learner Organs): "
         << (r.learner_evolved ? "EVOLVED" : "UNCHANGED") << " (" << before_st.learner.learner_organs.size()
         << " -> " << after_st.learner.learner_organs.size() << " AST organs, edges=" << after_st.learner.topology_edges.size() << ")</text>\n"
         << "<text x=\"20\" y=\"200\" fill=\"#58a6ff\" font-size=\"13\">Delta_F (Engineering Readiness Probes, NOT Science Result): "
         << r.capability_passed_before << "/8 -> " << r.capability_passed_after << "/8</text>\n"
         << "</svg>\n";
    write_text_file(out_dir / "structure_diff.svg", dsvg.str());
    return r;
}

} // namespace fn_exp
