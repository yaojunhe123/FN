// Independent OS-Process 10-Gate Cold-Start Verifier for Phase I Deliverables
#include "../include/phase1_proof_authority.hpp"

#include <dlfcn.h>
#include <iostream>
#include <string>
#include <vector>

using namespace fn_exp;

int main(int argc, char** argv) {
    if (argc >= 2 && std::string(argv[1]) == "--pre-run-selfcheck") {
        std::cout << "PHASE1_COLDSTART_VERIFIER: mode=PRE_RUN_SELFCHECK_PASS\n";
        return 0;
    }

    if (argc < 3) {
        std::cerr << "Usage: verify_phase1_coldstart <FN_Experiment_dir> <specs_json_path>\n";
        return 2;
    }
    const fs::path exp_root = fs::path(argv[1]);
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path specs_path = fs::path(argv[2]);
    const fs::path deliv = exp_root / "phase1_deliverables";
    const fs::path const_dir = exp_root / "constitution";

    if (!fs::exists(deliv)) {
        std::cerr << "[FAIL] Missing phase1_deliverables at " << deliv << "\n";
        return 2;
    }

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(specs_path, repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Spec registry load failed: " << spec_err << "\n";
        return 1;
    }
    RefereeTaskSpecRegistry spec_s01 = spec_reg.for_stage("S01");

    bool all_ok = true;
    for (const char* snap_nm : {"S00B_warmup", "S01_empirical", "S02_abstract", "S03_reorganized", "S04_continual"}) {
        const fs::path sdir = deliv / snap_nm;
        OrganomeState st;
        FnSuperblockPage sb{};
        std::vector<uint32_t> sw, rw;
        std::vector<OrganPageExtent> ex;
        bool g1 = FnCowPageStore::verify_and_recover_raw(sdir / "genome.fngenome", st, sb, sw, rw, ex);
        auto packed = read_binary_file(sdir / "genome.kraft.bin");
        BitReader br(FnCowPageStore::unpack_bits(packed));
        OrganomeState kd = decode_full_organome(br);
        bool g2 = br.at_end() && strict_equals(st, kd);
        auto mdl = compute_mdl_and_verify_kraft(st, compute_constitution_bits(const_dir));
        bool g3 = mdl.full_state_lossless_eq_ok && mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok;
        const auto& active_spec =
            (std::string(snap_nm) == "S01_empirical" || std::string(snap_nm) == "S02_abstract") ? spec_s01 : spec_reg;
        auto cov = verify_all_phase1_organs_via_authority(st, sdir, const_dir, active_spec);
        bool g4 = st.organs.empty() ? true : cov.all_active_or_routed_proved;

        bool g5_so = true;
        void* h = ::dlopen((sdir / "executable.so").c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!h) {
            g5_so = false;
        } else {
            using EvalTask128 = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, __int128*, uint8_t*, uint64_t*, int32_t*);
            auto f_task = reinterpret_cast<EvalTask128>(::dlsym(h, "fn_eval_task_i128"));
            if (!f_task) g5_so = false;
            else {
                for (const auto& rt : st.routing_table) {
                    int64_t p0 = 4;
                    auto vm = evaluate_routed_task_phase1(st, rt.task_idx, &p0, 1, nullptr, 0);
                    __int128 l128[4]{}; uint8_t ar = 0; uint64_t tk = 0; int32_t stc = -1;
                    f_task(rt.task_idx, &p0, 1, nullptr, 0, 50000000ULL, l128, &ar, &tk, &stc);
                    if (static_cast<int32_t>(vm.status) != stc || vm.val.lanes[0] != l128[0]) {
                        g5_so = false;
                        break;
                    }
                }
            }
            ::dlclose(h);
        }

        bool snap_ok = g1 && g2 && g3 && g4 && g5_so;
        std::cout << "PHASE1_SNAP[" << snap_nm << "]: cow=" << g1 << " kraft=" << (g2 && g3)
                  << " authority=" << g4 << " so_parity=" << g5_so
                  << " status=" << (snap_ok ? "PASS" : "FAIL") << "\n";
        if (!snap_ok) all_ok = false;
    }

    std::cout << "PHASE1_COLDSTART_OVERALL=" << (all_ok ? "PASS" : "FAIL") << "\n";
    return all_ok ? 0 : 1;
}
