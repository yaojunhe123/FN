#include "../include/fn_shared_bridge.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    using namespace fn_shared;
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_Phys_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path deliv = exp_root / "phase0_deliverables";
    std::string csha = compute_constitution_aggregate_sha256(const_dir);

    auto make_s00 = [&](DslTier tier, const std::string& name) {
        SystemState s;
        s.dsl_tier = tier;
        s.epoch = 0u;
        s.stage_name = name;
        s.constitution_sha256 = csha;
        s.rng_state = {0xA24BAED4963EE407ULL, 0x9E3779B97F4A7C15ULL, 0xBF58476D1CE4E5B9ULL, 0u};
        s.search_state = {0u, 0u, 26u, 32u, {}};
        s.learner_state.active_policy = "phase0_frozen_C0_cleanroom";
        SnapshotExportConfig cfg;
        cfg.schema_version = "FN-PhysX-v2.1-Exp2";
        cfg.include_physx_files = true;
        export_full_snapshot(deliv / name, const_dir, s, cfg);
        return s;
    };

    SystemState s_core = make_s00(DslTier::Core11, "S00_initial");
    SystemState s_mem = make_s00(DslTier::Memory15, "S00_memory_initial");
    std::cout << "EXP2_S00_FREEZE_OK Core11=" << compute_state_canonical_sha256(s_core).substr(0, 12)
              << " Memory15=" << compute_state_canonical_sha256(s_mem).substr(0, 12) << " (51 files each)\n";
    return 0;
}
