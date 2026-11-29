// Standalone C0 Kernel-Jailed Blind Transfer Learner Orchestrator
// Launches isolated static cleanroom worker ELF (c0_blind_learner_worker) via
// CLONE_NEWUSER|CLONE_NEWNS + MS_RDONLY pivot_root + sealed memfd + execveat with
// empty environ and ONLY /constitution (RO) and /observations (RO) mounted.
#include "../../../shared_kernel/include/fn_shared/c0_kernel_jail.hpp"
#include "../include/blind_learner_bank.hpp"
#include "../include/fair_transfer_search.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace fn_shared;
using namespace fn_tridomain;

int main(int argc, char** argv) {
    if (argc < 7) {
        std::cerr << "Usage: run_blind_transfer_learner <constitution_dir> <blind_bank.bin> <train_only_io.txt> <host_locked_probe> <out_ipc.bin> <out_train_json>\n";
        return 2;
    }
    std::filesystem::path const_dir(argv[1]);
    std::filesystem::path bank_path(argv[2]);
    std::filesystem::path train_io_path(argv[3]);
    std::string host_locked_probe(argv[4]);
    std::filesystem::path out_ipc_bin(argv[5]);
    std::filesystem::path out_train_json(argv[6]);

    std::filesystem::path worker_elf = std::filesystem::path(argv[0]).parent_path() / "c0_blind_learner_worker";
    if (!std::filesystem::exists(worker_elf)) {
        worker_elf = std::filesystem::path("fn_phase0/bin/c0_blind_learner_worker");
    }
    if (!std::filesystem::exists(worker_elf)) {
        std::cerr << "[FAIL] Missing isolated worker ELF: " << worker_elf << "\n";
        return 3;
    }

    {
        auto elf_bytes = read_binary_file(worker_elf);
        std::string elf_raw(reinterpret_cast<const char*>(elf_bytes.data()), elf_bytes.size());
        const char* forbidden[] = {
            "TrustedProofRegistry",
            "TrustedProofAuthority",
            "RefereeTaskSpec",
            "secret_nonce",
            "held_out_referee",
        };
        for (const char* tok : forbidden) {
            if (elf_raw.find(tok) != std::string::npos) {
                std::cerr << "[FAIL] Worker ELF contaminated with authority symbol/token: " << tok << "\n";
                return 3;
            }
        }
    }

    KernelJailConfig jcfg;
    jcfg.constitution_dir = const_dir;
    jcfg.extra_ro_mounts = {
        {bank_path.string(), "observations/blind_learner_bank.bin", false},
        {train_io_path.string(), "observations/train_only_io.txt", false},
    };

    KernelJailRunResult jres = run_isolated_elf_in_c0_readonly_jail(jcfg, worker_elf, {host_locked_probe});
    if (!jres.jail_setup_ok || jres.exit_code != 0 || jres.ipc_payload.empty()) {
        std::cerr << "[FAIL] C0 jailed blind learner ELF failed: exit=" << jres.exit_code
                  << " err=" << jres.error_reason << "\n";
        return 3;
    }

    auto bits = unpack_kraft_bits(jres.ipc_payload);
    BitReader br(bits);
    BlindLearnerIpcBundle bundle = decode_blind_ipc_bundle(br);
    if (br.pos != bits.size()) {
        std::cerr << "[FAIL] Trailing bits in blind learner IPC bundle\n";
        return 4;
    }

    write_binary_file(out_ipc_bin, jres.ipc_payload);

    std::ostringstream os;
    os << "{\n  \"c0_pivot_root_jail_ok\": " << (bundle.jail_unmounted_host_ok && bundle.jail_ro_erofs_ok ? "true" : "false") << ",\n"
       << "  \"jail_zero_test_pairs_ok\": " << (bundle.jail_zero_test_pairs_ok ? "true" : "false") << ",\n"
       << "  \"target_modulus\": " << bundle.target_mod << ",\n"
       << "  \"budget_limit\": " << bundle.budget_limit << ",\n"
       << "  \"discovered_schema_sha256\": \"" << canonical_ast_sha256(bundle.discovered_schema) << "\",\n"
       << "  \"type_var_count\": " << bundle.type_var_count << ",\n"
       << "  \"hole_count\": " << bundle.hole_count << ",\n"
       << "  \"arms_train_only\": [\n";
    for (size_t i = 0u; i < bundle.arms.size(); ++i) {
        const auto& a = bundle.arms[i];
        os << "    {\"mode\": \"" << a.mode
           << "\", \"train_hits\": " << a.train_hits
           << ", \"train_total\": " << a.train_total
           << ", \"budget_used\": " << a.budget_used
           << ", \"budget_limit\": " << a.budget_limit
           << ", \"train_ticks\": " << a.train_ticks
           << ", \"adapter_bits\": " << a.adapter_bits
           << ", \"adapter_ticks\": " << a.adapter_ticks << "}"
           << (i + 1u < bundle.arms.size() ? "," : "") << "\n";
    }
    os << "  ]\n}\n";
    write_text_file(out_train_json, os.str());
    return 0;
}
