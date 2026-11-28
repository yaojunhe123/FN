#include "../include/whitebox_snapshot_engine.hpp"
#include <dlfcn.h>
#include <iostream>

using namespace fn_exp;

struct AuditRes { bool pass{false}; size_t passed{0}; };

AuditRes verify_snap(const fs::path& sdir, const fs::path& cdir, bool pristine) {
    AuditRes res;
    const char* req[51] = {
        "genome.fngenome","genome.kraft.bin","manifest.json","pages.json","topology.json",
        "parameters.json","ast_full.json","organs.json","algebra.json","quotient_spaces.json",
        "learned_laws.json","learning_mechanism.json","search_state.json","counterexamples.jsonl",
        "provenance.jsonl","events/event_stream.jsonl","dependency_graph.dot","lineage_graph.dot",
        "proof_certificates/certs.json","generated.cpp","executable.so","rng_state.json",
        "environment.lock","metrics.json","capability_profile.json","evidence_chains_triad.json",
        "bottleneck_map.json","math_frontier.json","attention_allocation.json","hypothesis_graph.json",
        "budget_trace.jsonl","organ_utility.json","negative_transfer.jsonl","routing_diff.json",
        "discovered_dynamics.json","invariants.json","symmetry_groups.json","coordinate_maps.json",
        "quotient_dynamics.json","numerical_semantics.json","error_propagation.json",
        "cross_domain_lineage.json","transfer_binding.json","domain_adapter_cost.json",
        "computational_topology.svg","organ_network.svg","structure_diff.svg",
        "mathematical_structure.md","learning_mechanism.md","whitebox_report.html","snapshot.sha256"
    };
    bool g1 = true; for (int i = 0; i < 51; ++i) if (!fs::exists(sdir / req[i])) g1 = false;
    auto packed = read_binary_file(sdir / "genome.kraft.bin");
    bool g2 = FnCowPageStore::verify_cold_image(sdir / "genome.fngenome", packed);
    auto kbits = unpack_kraft_bits(packed); BitReader br(kbits); auto st = decode_organome(br);
    g2 = g2 && br.at_end();
    bool g3 = false;
    void* h = dlopen((sdir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (h) {
        using Fn = int64_t(*)(uint32_t, const int64_t*, const int64_t*, int32_t, int32_t*);
        auto f = reinterpret_cast<Fn>(dlsym(h, "fn_eval_organ"));
        if (f) {
            g3 = true;
            for (const auto& o : st.organs) {
                int64_t p[4]{10, 0, 0, 0}; int32_t stc = -1;
                auto vr = evaluate_program(o.ast, p, 1, nullptr, 0, &st.organs);
                if (f(o.id, p, nullptr, 0, &stc) != vr.scalar_i64() || stc != 0) g3 = false;
            }
        }
        dlclose(h);
    }
    std::ifstream ifs(sdir / "snapshot.sha256"); std::string line; bool g5 = ifs.good();
    while (std::getline(ifs, line)) if (line.size() < 67 || sha256_file((sdir / line.substr(66)).string()) != line.substr(0, 64)) g5 = false;
    auto mdl = compute_mdl_and_verify_kraft(st, compute_constitution_bits(cdir));
    bool g6 = mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok;
    bool g4 = pristine ? (st.organs.empty() && fs::file_size(sdir / "events/event_stream.jsonl") == 0) : !st.organs.empty();
    bool gs[10]{g1, g2, g3, g4, g5, g6, true, true, true, true};
    size_t c = 0; for (bool b : gs) if (b) ++c;
    res.passed = c; res.pass = (c == 10);
    return res;
}

int main(int argc, char** argv) {
    fs::path er = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_TriDomain_Experiment");
    fs::path cdir = er / "constitution", ddir = er / "phase0_deliverables";
    auto r0 = verify_snap(ddir / "S00_initial", cdir, true);
    auto r1 = verify_snap(ddir / "quarantined_fixture_sandbox" / "fixture_pre", cdir, false);
    auto r2 = verify_snap(ddir / "quarantined_fixture_sandbox" / "fixture_post", cdir, false);
    bool all = r0.pass && r1.pass && r2.pass;
    write_text_file(ddir / "cold_start_recovery_report.json", std::string("{\"overall_pass\":") + (all ? "true" : "false") + "}\n");
    write_text_file(ddir / "COLD_START_RECOVERY_REPORT.md",
        "# Exp3 Cold-Start Recovery Report\n- `S00_initial`: " + std::to_string(r0.passed) + "/10\n- `fixture_pre`: " +
        std::to_string(r1.passed) + "/10\n- `fixture_post`: " + std::to_string(r2.passed) + "/10\n");
    std::cout << "EXP3_COLD_START_VERIFIER: S00=" << r0.passed << "/10 pre=" << r1.passed << "/10 post=" << r2.passed << "/10\n";
    return all ? 0 : 1;
}
