#include "../include/exp4_cow_and_whitebox.hpp"

#include <iostream>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: replay_exp4_cold_cli <events_jsonl> <expected_sha256>\n";
        return 2;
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
    std::cout << "EXP4_COLD_REPLAY_OK events=" << count
              << " learners=" << replayed.learner_organs.size()
              << " edges=" << replayed.topology_edges.size()
              << " state_sha256=" << got << "\n";
    return 0;
}
