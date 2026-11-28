#include "../include/fn_shared/persistent_event_log.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: replay_state_cli <s00_dir> <event_stream.jsonl> <out_sha_file> [stop_after_n]\n";
        return 2;
    }
    std::filesystem::path s00_dir(argv[1]);
    std::filesystem::path ev_jsonl(argv[2]);
    std::filesystem::path out_file(argv[3]);
    int stop_n = (argc >= 5) ? std::stoi(argv[4]) : -1;

    fn_shared::DiskReplayResult res = fn_shared::replay_from_disk_only(s00_dir, ev_jsonl, 0u, stop_n);
    if (!res.all_ok) {
        std::cerr << "REPLAY_FAIL: " << res.error << "\n";
        return 1;
    }
    std::string final_sha = fn_shared::compute_state_canonical_sha256(res.final_state);
    fn_shared::write_text_file(out_file,
        "epoch=" + std::to_string(res.final_state.epoch) +
        "\nsteps=" + std::to_string(res.steps.size()) +
        "\nstate_sha256=" + final_sha + "\n");
    std::cout << "DISK_REPLAY_OK steps=" << res.steps.size() << " state_sha256=" << final_sha << "\n";
    return 0;
}
