#include "../include/fn_shared_bridge.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    using namespace fn_shared;
    std::filesystem::path exp_root = (argc > 1) ? std::filesystem::path(argv[1]) : std::filesystem::path("FN_Experiment");
    std::filesystem::path const_dir = exp_root / "constitution";
    std::filesystem::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";

    SystemState s00;
    s00.dsl_tier = DslTier::Core11;
    s00.epoch = 0u;
    s00.stage_name = "S00_initial";
    s00.constitution_sha256 = compute_constitution_aggregate_sha256(const_dir);
    s00.rng_state = {0x9E3779B97F4A7C15ULL, 0x243F6A8885A308D3ULL, 0x13198A2E03707344ULL, 0u};
    s00.search_state = {0u, 0u, 26u, 32u, {}};
    s00.learner_state = {0u, 0u, 0u, 0u, "phase0_frozen_zero_prior"};

    SnapshotExportConfig cfg;
    cfg.schema_version = "FN-v2.3-Final";
    cfg.include_physx_files = false;
    export_full_snapshot(s00_dir, const_dir, s00, cfg);

    std::cout << "S00_FREEZE_OK state_sha=" << compute_state_canonical_sha256(s00) << " (41 white-box files)\n";
    return 0;
}
