#include "../include/exp4_cow_and_whitebox.hpp"
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    std::filesystem::path out_dir = argv[1];
    fn_exp4::Exp4SnapshotState s03;
    s03.epoch = 0;
    s03.window_idx = 0;
    s03.stage_name = "S03_initial";
    // K_0: empty/minimal arithmetic safety base, A_0: ZERO post-S03 learner organs!
    if (!fn_exp4::write_exp4_snapshot_bundle(out_dir, s03, {}, nullptr)) {
        std::cerr << "Failed to write S03_initial bundle\n";
        return 1;
    }
    std::cout << "EXP4_S03_FREEZE_OK learner_organs=" << s03.learner_organs.size()
              << " state_sha256=" << s03.state_sha256() << "\n";
    return 0;
}
