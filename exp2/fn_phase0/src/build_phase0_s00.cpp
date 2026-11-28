#include "../include/whitebox_snapshot_engine.hpp"
#include <iostream>

using namespace fn_exp;

int main(int argc, char** argv) {
    fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Phys_Experiment");
    fs::path cdir = exp_root / "constitution";
    fs::path ddir = exp_root / "phase0_deliverables";

    OrganomeState s00_core;
    s00_core.constitution_sha256 = compute_constitution_aggregate_sha256(cdir);
    s00_core.epoch = 0;
    s00_core.stage_name = "S00_initial";
    s00_core.learner.active_dsl_tier = DslTier::Core11;
    auto m_core = write_full_snapshot(ddir / "S00_initial", s00_core, {}, cdir, true);

    OrganomeState s00_mem = s00_core;
    s00_mem.stage_name = "S00_memory_initial";
    s00_mem.learner.active_dsl_tier = DslTier::Memory14;
    auto m_mem = write_full_snapshot(ddir / "S00_memory_initial", s00_mem, {}, cdir, true);

    if (!m_core.kraft_roundtrip_ok || !m_core.prefix_free_canary_ok ||
        !m_mem.kraft_roundtrip_ok || !m_mem.prefix_free_canary_ok) {
        std::cerr << "[FAIL] S00 Kraft roundtrip check failed\n";
        return 1;
    }
    std::cout << "EXP2_S00_AND_S00_MEMORY_FROZEN: core_bits=" << m_core.l_active_bits
              << " mem_bits=" << m_mem.l_active_bits << " status=PASS\n";
    return 0;
}
