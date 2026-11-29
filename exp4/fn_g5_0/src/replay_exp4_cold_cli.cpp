#include "../include/exp4_cow_and_whitebox.hpp"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: replay_exp4_cold_cli <events_jsonl> <expected_sha256> [--require-nonempty-graveyard]\n";
        return 2;
    }
    bool require_gy = false;
    for (int i = 3; i < argc; ++i) {
        if (std::string(argv[i]) == "--require-nonempty-graveyard") require_gy = true;
    }
    fn_exp4::Exp4SnapshotState replayed;
    uint32_t count = 0;
    if (!fn_exp4::load_and_replay_exp4_from_disk(argv[1], replayed, count)) {
        std::cout << "EXP4_COLD_REPLAY_FAIL\n";
        return 1;
    }
    std::string got = replayed.state_sha256();
    std::string exp = argv[2];
    if (got != exp) {
        std::cout << "EXP4_COLD_REPLAY_SHA_MISMATCH got=" << got << " exp=" << exp << "\n";
        return 1;
    }
    if (require_gy && (replayed.graveyard.empty() || count == 0u)) {
        std::cout << "EXP4_COLD_REPLAY_EMPTY_GRAVEYARD\n";
        return 1;
    }
    std::cout << "EXP4_COLD_REPLAY_OK events=" << count
              << " learners=" << replayed.learner_organs.size()
              << " edges=" << replayed.topology_edges.size()
              << " graveyard=" << replayed.graveyard.size()
              << " counterexamples=" << replayed.counterexamples.size()
              << " solved=" << replayed.solved_task_ids.size()
              << " state_sha256=" << got << "\n";
    return 0;
}
