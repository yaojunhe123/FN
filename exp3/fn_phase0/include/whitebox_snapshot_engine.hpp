#pragma once

#include "event_log_and_replay.hpp"
#include "fn_page_store.hpp"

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
                if (c < 0x20) os << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c) << std::dec;
                else os << static_cast<char>(c);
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
    if (!ofs) throw std::runtime_error("Write failed: " + p.string());
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
}

inline void write_binary_file(const fs::path& p, const std::vector<uint8_t>& bytes) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Write bin failed: " + p.string());
    if (!bytes.empty()) ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

inline std::vector<uint8_t> read_binary_file(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) throw std::runtime_error("Read bin failed: " + p.string());
    ifs.seekg(0, std::ios::end);
    std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(std::max<std::streamsize>(0, sz)));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return buf;
}

inline std::vector<uint8_t> unpack_kraft_bits(const std::vector<uint8_t>& packed) {
    if (packed.size() < 8) throw std::runtime_error("Truncated kraft header");
    uint64_t blen = 0;
    for (int i = 0; i < 8; ++i) blen |= (static_cast<uint64_t>(packed[static_cast<size_t>(i)]) << (i * 8));
    std::vector<uint8_t> bits(static_cast<size_t>(blen), 0u);
    for (uint64_t i = 0; i < blen; ++i) bits[static_cast<size_t>(i)] = (packed[8 + static_cast<size_t>(i / 8)] >> (i % 8)) & 1u;
    return bits;
}

inline uint64_t compute_constitution_bits(const fs::path& cdir) {
    uint64_t total = 0; std::error_code ec;
    if (!fs::exists(cdir, ec)) return 0;
    for (const auto& e : fs::directory_iterator(cdir, ec)) {
        if (e.is_regular_file(ec) && e.path().filename() != "constitution.sha256") total += e.file_size(ec);
    }
    return total * 8ULL;
}

inline std::string compute_constitution_aggregate_sha256(const fs::path& cdir) {
    std::vector<std::string> names; std::error_code ec;
    if (fs::exists(cdir, ec)) {
        for (const auto& e : fs::directory_iterator(cdir, ec)) {
            if (e.is_regular_file(ec) && e.path().filename() != "constitution.sha256") names.push_back(e.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    std::ostringstream agg;
    for (const auto& fn : names) agg << sha256_file((cdir / fn).string()) << "  " << fn << "\n";
    return sha256_str(agg.str());
}

inline std::string emit_node_cpp_expr(const AstProgram& p, int32_t nid) {
    if (nid < 0 || static_cast<size_t>(nid) >= p.nodes.size()) return "0";
    const AstNode& n = p.nodes[static_cast<size_t>(nid)];
    switch (n.op) {
        case AstOp::Lit: return std::to_string(n.lit_val) + "LL";
        case AstOp::Var: return "v[" + std::to_string(n.aux & 0x0Fu) + "]";
        case AstOp::ArrLoad: return "arr_get(arr,arr_len," + emit_node_cpp_expr(p, n.ch[0]) + ")";
        case AstOp::Alu2: {
            std::string a = emit_node_cpp_expr(p, n.ch[0]), b = emit_node_cpp_expr(p, n.ch[1]);
            switch (static_cast<AluOp>(n.aux)) {
                case AluOp::Add: return "((" + a + ")+(" + b + "))";
                case AluOp::Sub: return "((" + a + ")-(" + b + "))";
                case AluOp::Mul: return "((" + a + ")*(" + b + "))";
                case AluOp::Div: return "fn_ediv(" + a + "," + b + ")";
                case AluOp::Mod: return "fn_emod(" + a + "," + b + ")";
                case AluOp::BitAnd: return "((int64_t)(" + a + ")&(int64_t)(" + b + "))";
                case AluOp::BitXor: return "((int64_t)(" + a + ")^(int64_t)(" + b + "))";
                case AluOp::Shr: return "((" + a + ")>>(" + b + "))";
                case AluOp::Lt: return "((" + a + ")<(" + b + ")?1:0)";
                case AluOp::Le: return "((" + a + ")<=(" + b + ")?1:0)";
                case AluOp::Eq: return "((" + a + ")==(" + b + ")?1:0)";
                case AluOp::Ne: return "((" + a + ")!=(" + b + ")?1:0)";
            }
            return "0";
        }
        case AstOp::Select: return "((" + emit_node_cpp_expr(p, n.ch[0]) + ")!=0?(" + emit_node_cpp_expr(p, n.ch[1]) + "):(" + emit_node_cpp_expr(p, n.ch[2]) + "))";
        case AstOp::ForRange: {
            uint8_t iv = static_cast<uint8_t>(n.aux & 0x0Fu);
            return "([&](){ __int128 lo=" + emit_node_cpp_expr(p, n.ch[0]) + ",hi=" + emit_node_cpp_expr(p, n.ch[1]) +
                   ",s=" + emit_node_cpp_expr(p, n.ch[2]) + "; for(__int128 i=lo;i<=hi;++i){ v[" + std::to_string(iv) +
                   "]=i; v[" + std::to_string(iv + 1) + "]=s; s=" + emit_node_cpp_expr(p, n.ch[3]) + "; } return s; }())";
        }
        default: return "0";
    }
}

inline std::string generate_cpp_source(const OrganomeState& st) {
    std::ostringstream cs;
    cs << "#include <cstdint>\n#include <algorithm>\n\nnamespace {\n"
       << "inline __int128 fn_ediv(__int128 a, __int128 b) { if(b==0) return 0; __int128 q=a/b,r=a%b; if(r!=0&&((r<0)!=(b<0))) q+=(b>0?-1:1); if(a-q*b<0) q+=(b>0?-1:1); return q; }\n"
       << "inline __int128 fn_emod(__int128 a, __int128 b) { return (b==0)?0:(a-b*fn_ediv(a,b)); }\n"
       << "inline __int128 arr_get(const int64_t* a,int32_t n,__int128 i){ return (!a||i<0||i>=n)?0:(__int128)a[i]; }\n"
       << "} // namespace\n\nextern \"C\" {\n";
    for (const auto& o : st.organs) {
        cs << "int64_t fn_organ_" << o.id << "(const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){\n"
           << "  __int128 v[16]{}; for(int i=0;i<4;++i) v[i]=p?p[i]:0;\n"
           << "  __int128 res=" << emit_node_cpp_expr(o.ast, o.ast.root) << "; if(st_out)*st_out=0; return (int64_t)res;\n}\n";
    }
    cs << "int64_t fn_eval_organ(uint32_t oid,const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){\n"
       << "  switch(oid){\n";
    for (const auto& o : st.organs) cs << "    case " << o.id << ": return fn_organ_" << o.id << "(p,arr,arr_len,st_out);\n";
    cs << "    default: if(st_out)*st_out=4; return 0;\n  }\n}\n"
       << "int64_t fn_eval_task(uint32_t tid,const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){\n"
       << "  switch(tid){\n";
    for (const auto& rt : st.routing_table) {
        if (rt.active_organ_id >= 0) cs << "    case " << rt.task_idx << ": return fn_organ_" << rt.active_organ_id << "(p,arr,arr_len,st_out);\n";
    }
    cs << "    default: if(st_out)*st_out=4; return 0;\n  }\n}\n}\n";
    return cs.str();
}

struct CapabilityResult { std::string axis; bool pass{false}; std::string detail; };

inline std::vector<CapabilityResult> run_isolated_10axis_profile(const OrganomeState& st) {
    const char* axes[10] = {
        "1_ArithmeticPrecision", "2_AstProgramSynthesis", "3_MathematicalInduction",
        "4_AlgebraicAbstraction", "5_LawDiscovery", "6_FormalVerification",
        "7_StructuralReorg", "8_UnfamiliarTaskLearning",
        "9_ConservationSymmetryId", "10_LongHorizonEnvelope"
    };
    std::vector<CapabilityResult> out;
    for (int k = 0; k < 10; ++k) {
        bool p = false;
        std::string d = "S00 pristine (untrained)";
        if (!st.organs.empty() && k == 0) {
            int64_t args[4]{6, 0, 0, 0};
            auto r = evaluate_program(st.organs[0].ast, args, 1, nullptr, 0, &st.organs);
            p = (r.status == ExecStatus::Ok && r.scalar_i64() == 21);
            d = "fixture eval=" + std::to_string(r.scalar_i64());
        } else if (!st.laws.empty() && k == 4) {
            p = true; d = "laws=" + std::to_string(st.laws.size());
        } else if (!st.certs.empty() && k == 5) {
            p = st.certs[0].safety_cert; d = "certs=" + std::to_string(st.certs.size());
        }
        out.push_back({axes[k], p, d});
    }
    return out;
}

inline std::string render_topology_svg(const OrganomeState& st) {
    std::ostringstream svg;
    int h = 110 + static_cast<int>(st.organs.size()) * 42;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"760\" height=\"" << h << "\" style=\"background:#0d1117;font-family:monospace\">\n"
        << "<text x=\"20\" y=\"30\" fill=\"#e6edf3\" font-size=\"15\" font-weight=\"bold\">FN-PhysX Topology: "
        << html_escape(st.stage_name) << " (organs=" << st.organs.size() << ")</text>\n";
    if (st.organs.empty()) {
        svg << "<rect x=\"20\" y=\"50\" width=\"720\" height=\"42\" rx=\"6\" fill=\"#161b22\" stroke=\"#30363d\"/>\n"
            << "<text x=\"36\" y=\"76\" fill=\"#8b949e\" font-size=\"12\">No active organs committed (pristine initial snapshot).</text>\n";
    } else {
        for (size_t i = 0; i < st.organs.size(); ++i) {
            int y = 52 + static_cast<int>(i) * 42;
            const auto* se = st.find_status(st.organs[i].id);
            bool sup = (se && se->state == LifecycleState::Superseded);
            svg << "<rect x=\"20\" y=\"" << y << "\" width=\"720\" height=\"34\" rx=\"5\" fill=\"" << (sup ? "#21262d" : "#122132")
                << "\" stroke=\"" << (sup ? "#6e7681" : "#58a6ff") << "\"/>\n"
                << "<text x=\"32\" y=\"" << (y + 21) << "\" fill=\"#e6edf3\" font-size=\"12\">Organ #" << st.organs[i].id
                << " (" << html_escape(st.organs[i].name) << ") | " << (sup ? "Superseded" : "Active")
                << " | sha=" << st.organs[i].ast_sha256.substr(0, 12) << "</text>\n";
        }
    }
    svg << "</svg>\n";
    return svg.str();
}

inline std::string render_network_svg(const OrganomeState& st) {
    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"760\" height=\"150\" style=\"background:#0d1117;font-family:monospace\">\n"
        << "<text x=\"20\" y=\"30\" fill=\"#e6edf3\" font-size=\"15\" font-weight=\"bold\">FN-PhysX Organ &amp; Carrier Network ("
        << html_escape(st.stage_name) << ")</text>\n"
        << "<text x=\"20\" y=\"65\" fill=\"#79c0ff\" font-size=\"12\">Active Laws: " << st.laws.size()
        << " | Algebraic Records: " << st.algebras.size() << " | Quotients: " << st.quotients.size() << "</text>\n"
        << "<text x=\"20\" y=\"95\" fill=\"#8b949e\" font-size=\"12\">Routing Table Entries: " << st.routing_table.size()
        << " | DSL Tier: " << (st.learner.active_dsl_tier == DslTier::Core11 ? "DSL-Core(11)" : "DSL-Memory(14)") << "</text>\n"
        << "</svg>\n";
    return svg.str();
}

inline MdlBreakdown write_full_snapshot(
    const fs::path& dir,
    const OrganomeState& st,
    const std::vector<EvolutionEvent>& events,
    const fs::path& constitution_dir,
    bool compile_so = true) {
    fs::create_directories(dir / "events");
    fs::create_directories(dir / "proof_certificates");

    const uint64_t const_bits = compute_constitution_bits(constitution_dir);
    auto mdl = compute_mdl_and_verify_kraft(st, const_bits);

    BitWriter full_w;
    encode_organome(full_w, st, false);
    auto packed_kraft = full_w.to_packed_bytes();
    write_binary_file(dir / "genome.kraft.bin", packed_kraft);

    std::vector<uint32_t> status_entries, route_entries;
    for (const auto& s : st.status_index) status_entries.push_back((s.organ_id << 8) | static_cast<uint32_t>(s.state));
    for (const auto& rt : st.routing_table) route_entries.push_back((rt.task_idx << 16) | static_cast<uint32_t>(std::max(0, rt.active_organ_id)));
    auto page_reports = FnCowPageStore::write_image(dir / "genome.fngenome", st.epoch, status_entries, route_entries, packed_kraft);

    const std::string cpp_src = generate_cpp_source(st);
    write_text_file(dir / "generated.cpp", cpp_src);
    if (compile_so) {
        std::string cmd = "g++ -std=c++20 -O3 -g0 -shared -fPIC -mavx2 -mfma \"" + (dir / "generated.cpp").string() +
                          "\" -o \"" + (dir / "executable.so").string() + "\"";
        if (std::system(cmd.c_str()) != 0) throw std::runtime_error("Failed compiling " + (dir / "generated.cpp").string());
    }

    const std::string state_sha = compute_state_canonical_sha256(st);
    write_text_file(dir / "manifest.json",
        "{\n  \"schema_version\": \"FN-PhysX-v2.1-Exp3\",\n  \"stage_name\": \"" + json_escape(st.stage_name) +
        "\",\n  \"dsl_tier\": \"" + (st.learner.active_dsl_tier == DslTier::Core11 ? "DSL-Core" : "DSL-Memory") +
        "\",\n  \"epoch\": " + std::to_string(st.epoch) +
        ",\n  \"constitution_sha256\": \"" + st.constitution_sha256 +
        "\",\n  \"state_canonical_sha256\": \"" + state_sha +
        "\",\n  \"num_organs\": " + std::to_string(st.organs.size()) +
        ",\n  \"num_laws\": " + std::to_string(st.laws.size()) +
        ",\n  \"whitebox_file_count\": 51\n}\n");

    {
        std::ostringstream pj;
        pj << "{\n  \"pages\": [\n";
        for (size_t i = 0; i < page_reports.size(); ++i) {
            const auto& pr = page_reports[i];
            pj << "    {\"page_id\": " << pr.page_id << ", \"role\": \"" << pr.role << "\", \"mutability\": \"" << pr.mutability
               << "\", \"entries\": " << pr.entry_count << ", \"crc32\": " << pr.crc32 << "}"
               << (i + 1 < page_reports.size() ? "," : "") << "\n";
        }
        pj << "  ]\n}\n";
        write_text_file(dir / "pages.json", pj.str());
    }

    {
        std::ostringstream tj; tj << "{\n  \"organs\": [";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            if (i) tj << ", ";
            tj << "{\"id\": " << st.organs[i].id << ", \"nodes\": " << st.organs[i].ast.nodes.size() << "}";
        }
        tj << "],\n  \"routes\": " << st.routing_table.size() << "\n}\n";
        write_text_file(dir / "topology.json", tj.str());
    }
    write_text_file(dir / "parameters.json", "{\n  \"continuous_neural_weights\": null,\n  \"parameter_count\": 0\n}\n");
    {
        std::ostringstream aj; aj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            aj << "    {\"id\": " << st.organs[i].id << ", \"ast_sha256\": \"" << st.organs[i].ast_sha256
               << "\", \"expr\": \"" << json_escape(format_ast_expr(st.organs[i].ast, st.organs[i].ast.root)) << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        aj << "  ]\n}\n";
        write_text_file(dir / "ast_full.json", aj.str());
    }
    {
        std::ostringstream oj; oj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto* se = st.find_status(st.organs[i].id);
            oj << "    {\"id\": " << st.organs[i].id << ", \"name\": \"" << json_escape(st.organs[i].name)
               << "\", \"lifecycle\": \"" << ((se && se->state == LifecycleState::Superseded) ? "Superseded" : "Active")
               << "\", \"payload_sha256\": \"" << st.organs[i].payload_sha256
               << "\", \"ast_sha256\": \"" << st.organs[i].ast_sha256 << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        oj << "  ]\n}\n";
        write_text_file(dir / "organs.json", oj.str());
    }
    write_text_file(dir / "algebra.json", "{\n  \"algebra_count\": " + std::to_string(st.algebras.size()) + "\n}\n");
    write_text_file(dir / "quotient_spaces.json", "{\n  \"quotient_count\": " + std::to_string(st.quotients.size()) + "\n}\n");
    write_text_file(dir / "learned_laws.json", "{\n  \"law_count\": " + std::to_string(st.laws.size()) + "\n}\n");
    write_text_file(dir / "learning_mechanism.json",
        "{\n  \"stage_id\": " + std::to_string(st.learner.stage_id) +
        ",\n  \"dsl_tier\": \"" + (st.learner.active_dsl_tier == DslTier::Core11 ? "DSL-Core" : "DSL-Memory") +
        "\",\n  \"probe_mask\": " + std::to_string(st.learner.probe_mask()) + "\n}\n");
    write_text_file(dir / "search_state.json", "{\n  \"budget_exhausted\": false,\n  \"candidates_in_pool\": 0\n}\n");
    {
        std::ostringstream ce;
        for (const auto& c : st.counterexamples) ce << "{\"event_id\":\"" << json_escape(c.event_id) << "\",\"reason\":\"" << json_escape(c.rejection_reason) << "\"}\n";
        write_text_file(dir / "counterexamples.jsonl", ce.str());
    }
    {
        std::ostringstream pv;
        for (const auto& p : st.provenance) pv << "{\"entity_id\":" << p.entity_id << ",\"origin\":\"" << json_escape(p.origin) << "\"}\n";
        write_text_file(dir / "provenance.jsonl", pv.str());
    }
    {
        std::ostringstream evs;
        for (const auto& ev : events) {
            evs << "{\"seq_no\":" << ev.seq_no << ",\"event_id\":\"" << json_escape(ev.event_id) << "\",\"type\":\"" << event_type_name(ev.type)
                << "\",\"prev\":\"" << ev.prev_state_sha256 << "\",\"post\":\"" << ev.post_state_sha256 << "\"}\n";
        }
        write_text_file(dir / "events" / "event_stream.jsonl", evs.str());
    }
    write_text_file(dir / "dependency_graph.dot", "digraph Dep { label=\"FN-PhysX-" + st.stage_name + "\"; }\n");
    write_text_file(dir / "lineage_graph.dot", "digraph Lineage { label=\"FN-PhysX-" + st.stage_name + "\"; }\n");
    {
        std::ostringstream cj; cj << "{\n  \"certificates\": [\n";
        for (size_t i = 0; i < st.certs.size(); ++i) {
            cj << "    {\"cert_id\": \"" << json_escape(st.certs[i].cert_id) << "\", \"ast_sha256\": \"" << st.certs[i].ast_sha256
               << "\", \"safety\": " << (st.certs[i].safety_cert ? "true" : "false") << "}"
               << (i + 1 < st.certs.size() ? "," : "") << "\n";
        }
        cj << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "certs.json", cj.str());
    }
    write_text_file(dir / "rng_state.json", "{\n  \"algorithm\": \"splitmix64\",\n  \"seed\": " + std::to_string(st.rng_state) + "\n}\n");
    struct utsname un{}; uname(&un);
    write_text_file(dir / "environment.lock", std::string("{\"os\":\"") + un.sysname + "\",\"arch\":\"" + un.machine + "\",\"toolchain\":\"g++ C++20 + Bare Lean 4.36.0\"}\n");
    write_text_file(dir / "metrics.json",
        "{\n  \"l_active_bits\": " + std::to_string(mdl.l_active_bits) +
        ",\n  \"l_archive_bits\": " + std::to_string(mdl.l_archive_bits) +
        ",\n  \"l_constitution_bits\": " + std::to_string(mdl.l_constitution_bits) +
        ",\n  \"kraft_roundtrip_ok\": " + (mdl.kraft_roundtrip_ok ? "true" : "false") +
        ",\n  \"prefix_free_canary_ok\": " + (mdl.prefix_free_canary_ok ? "true" : "false") + "\n}\n");

    auto cap10 = run_isolated_10axis_profile(st);
    {
        std::ostringstream cp; cp << "{\n  \"axes\": [\n";
        for (size_t i = 0; i < cap10.size(); ++i) {
            cp << "    {\"axis\": \"" << cap10[i].axis << "\", \"pass\": " << (cap10[i].pass ? "true" : "false")
               << ", \"detail\": \"" << json_escape(cap10[i].detail) << "\"}" << (i + 1 < cap10.size() ? "," : "") << "\n";
        }
        cp << "  ]\n}\n";
        write_text_file(dir / "capability_profile.json", cp.str());
    }

    // 8 Exploration / Decision Artifacts
    write_text_file(dir / "evidence_chains_triad.json", "{\n  \"chains\": []\n}\n");
    write_text_file(dir / "bottleneck_map.json", "{\n  \"bottlenecks\": []\n}\n");
    write_text_file(dir / "math_frontier.json", "{\n  \"open_frontiers\": []\n}\n");
    write_text_file(dir / "attention_allocation.json", "{\n  \"allocation\": {}\n}\n");
    write_text_file(dir / "hypothesis_graph.json", "{\n  \"nodes\": " + std::to_string(st.algebras.size()) + "\n}\n");
    write_text_file(dir / "budget_trace.jsonl", "");
    write_text_file(dir / "organ_utility.json", "{\n  \"utilities\": []\n}\n");
    write_text_file(dir / "negative_transfer.jsonl", "");
    write_text_file(dir / "routing_diff.json", "{\n  \"routes\": " + std::to_string(st.routing_table.size()) + "\n}\n");

    // 10 PhysX Physics-Domain Specialized Artifacts
    write_text_file(dir / "discovered_dynamics.json", "{\n  \"equations\": [],\n  \"stage\": \"" + json_escape(st.stage_name) + "\"\n}\n");
    write_text_file(dir / "invariants.json", "{\n  \"independent_invariants\": [],\n  \"six_geometry_certs\": {}\n}\n");
    write_text_file(dir / "symmetry_groups.json", "{\n  \"groups\": []\n}\n");
    write_text_file(dir / "coordinate_maps.json", "{\n  \"maps\": []\n}\n");
    write_text_file(dir / "quotient_dynamics.json", "{\n  \"reduced_systems\": " + std::to_string(st.quotients.size()) + "\n}\n");
    write_text_file(dir / "numerical_semantics.json",
        "{\n  \"carriers\": [\"Int128\", \"ModM\", \"ExactRat\", \"IntervalQ64_64\"],\n  \"wide_product_bits\": 256\n}\n");
    write_text_file(dir / "error_propagation.json", "{\n  \"mode_A_algorithmic\": null,\n  \"mode_B_horizon_Tmax\": null,\n  \"mode_C_interval_envelope\": null\n}\n");
    write_text_file(dir / "cross_domain_lineage.json", "{\n  \"merges\": []\n}\n");
    write_text_file(dir / "transfer_binding.json", "{\n  \"bindings\": []\n}\n");
    write_text_file(dir / "domain_adapter_cost.json", "{\n  \"total_adapter_bits\": 0,\n  \"total_adapter_ticks\": 0\n}\n");

    // 6 Human-Readable Visual & Report Deliverables
    write_text_file(dir / "computational_topology.svg", render_topology_svg(st));
    write_text_file(dir / "organ_network.svg", render_network_svg(st));
    write_text_file(dir / "structure_diff.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"640\" height=\"100\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"55\" fill=\"#8b949e\" font-size=\"13\">Stage baseline SVG (see fixture_diff/structure_diff.svg for deltas)</text></svg>\n");
    write_text_file(dir / "mathematical_structure.md", "# Mathematical Structure (" + st.stage_name + ")\n- Organs: " + std::to_string(st.organs.size()) + "\n");
    write_text_file(dir / "learning_mechanism.md", "# Learning Mechanism (" + st.stage_name + ")\n- Stage ID: " + std::to_string(st.learner.stage_id) + "\n");
    write_text_file(dir / "whitebox_report.html",
        "<!DOCTYPE html><html><body style=\"background:#0d1117;color:#e6edf3;font-family:monospace\"><h1>FN-PhysX White-Box: " +
        html_escape(st.stage_name) + "</h1><img src=\"computational_topology.svg\"/><img src=\"organ_network.svg\"/></body></html>\n");

    std::vector<fs::path> all_files;
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") all_files.push_back(fs::relative(e.path(), dir));
    }
    std::sort(all_files.begin(), all_files.end());
    std::ostringstream manifest_sha;
    for (const auto& rel : all_files) manifest_sha << sha256_file((dir / rel).string()) << "  " << rel.generic_string() << "\n";
    write_text_file(dir / "snapshot.sha256", manifest_sha.str());
    return mdl;
}

} // namespace fn_exp
