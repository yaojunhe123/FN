#include "../include/fn_shared_bridge.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    using namespace fn_shared;
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_TriDomain_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";

    SystemState s00;
    s00.dsl_tier = DslTier::Core11;
    s00.epoch = 0u;
    s00.stage_name = "S00_initial";
    s00.constitution_sha256 = compute_constitution_aggregate_sha256(const_dir);
    s00.rng_state = {0xD1B54A32D192ED03ULL, 0x94D049BB133111EBULL, 0xBF58476D1CE4E5B9ULL, 0u};
    s00.search_state = {0u, 0u, 26u, 32u, {}};
    s00.learner_state.active_policy = "phase0_frozen_C0_cleanroom";

    SnapshotExportConfig cfg;
    cfg.schema_version = "FN-PhysX-v2.1-Exp3";
    cfg.include_physx_files = true;
    export_full_snapshot(s00_dir, const_dir, s00, cfg);

    std::cout << "EXP3_S00_FREEZE_OK state_sha=" << compute_state_canonical_sha256(s00).substr(0, 12) << " (51 files)\n";
    return 0;
}
