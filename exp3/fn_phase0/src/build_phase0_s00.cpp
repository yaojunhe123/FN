#include "../include/whitebox_snapshot_engine.hpp"
#include <iostream>

using namespace fn_exp;

int main(int argc, char** argv) {
    fs::path er = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_TriDomain_Experiment");
    fs::path cdir = er / "constitution";
    fs::path s00_dir = er / "phase0_deliverables" / "S00_initial";

    OrganomeState s00;
    s00.constitution_sha256 = compute_constitution_aggregate_sha256(cdir);
    s00.epoch = 0; s00.stage_name = "S00_initial";
    auto m = write_full_snapshot(s00_dir, s00, {}, cdir, true);
    if (!m.kraft_roundtrip_ok || !m.prefix_free_canary_ok) return 1;
    std::cout << "EXP3_S00_INITIAL_FROZEN: bits=" << m.l_active_bits << " status=PASS\n";
    return 0;
}
