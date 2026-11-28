#include "../include/whitebox_snapshot_engine.hpp"

#include <iostream>

using namespace fn_exp;

int main(int argc, char** argv) {
    fs::path exp_root = (argc > 1)
        ? fs::path(argv[1])
        : fs::path("FN_Experiment");
    fs::path constitution_dir = exp_root / "constitution";
    fs::path s00_dir = exp_root / "phase0_deliverables" / "S00_initial";

    OrganomeState s00;
    s00.constitution_sha256 = compute_constitution_aggregate_sha256(constitution_dir);
    s00.epoch = 0;
    s00.stage_name = "S00_initial";
    s00.rng_state = 0x9E3779B97F4A7C15ULL;
    s00.learner.stage_id = 0;
    s00.learner.bottleneck_guidance_enabled = false;

    std::vector<EvolutionEvent> empty_events;
    auto mdl = write_full_snapshot(s00_dir, s00, empty_events, constitution_dir, true);
    if (!mdl.kraft_roundtrip_ok || !mdl.prefix_free_canary_ok) {
        std::cerr << "[FAIL] S00_initial Kraft roundtrip/prefix-free verification failed!\n";
        return 1;
    }

    std::cout << "S00_INITIAL_SNAPSHOT_FROZEN: dir=" << s00_dir.generic_string()
              << " state_sha256=" << compute_state_canonical_sha256(s00)
              << " l_active_bits=" << mdl.l_active_bits
              << " l_archive_bits=" << mdl.l_archive_bits
              << " l_constitution_bits=" << mdl.l_constitution_bits
              << " kraft_roundtrip=PASS prefix_free=PASS\n";
    return 0;
}
