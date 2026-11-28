// Standalone C0 Kernel-Jailed Blind Transfer Learner
// Runs inside CLONE_NEWUSER|CLONE_NEWNS + pivot_root read-only jail with ONLY:
//   /constitution (RO), /observations/blind_learner_bank.bin (RO), /observations/train_only_io.txt (RO)
// Zero access to origin metadata or held-out TEST vectors.
#include "../../../shared_kernel/include/fn_shared/c0_kernel_jail.hpp"
#include "../include/blind_learner_bank.hpp"
#include "../include/fair_transfer_search.hpp"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace fn_shared;
using namespace fn_tridomain;

namespace {

struct TrainPair {
    int64_t x0{0};
    int64_t x1{0};
    uint64_t y0{0};
    uint64_t y1{0};
};

AstProgram make_lit(int64_t v, CarrierTag car, uint64_t mod) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1; p.default_carrier = car; p.default_modulus = mod;
    p.root = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, mod, v, {-1,-1,-1,-1}});
    return p;
}

AstProgram rebind_carrier(const AstProgram& src, CarrierTag car, uint64_t mod) {
    AstProgram out = src;
    out.default_carrier = car;
    out.default_modulus = mod;
    for (auto& nd : out.nodes) {
        nd.carrier = car;
        nd.modulus = mod;
    }
    return out;
}

AstProgram make_sham_schema() {
    AstProgram s;
    s.param_argc = 2; s.return_arity = 2; s.default_carrier = CarrierTag::TypeVar;
    int32_t x0 = s.add({AstOp::Var, 0, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t x1 = s.add({AstOp::Var, 1, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t h0 = s.add({AstOp::Var, kPatternHoleBase, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t h1 = s.add({AstOp::Var, static_cast<uint8_t>(kPatternHoleBase + 1u), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c0 = s.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {x0, h0, -1, -1}});
    int32_t c1 = s.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {x1, h1, -1, -1}});
    s.root = s.add({AstOp::Tuple, 2, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {c0, c1, -1, -1}});
    return s;
}

struct EvalScore {
    int hits{0};
    uint64_t ticks{0};
};

EvalScore eval_tuple2(const AstProgram& prog, const std::vector<TrainPair>& pairs, uint64_t mod) {
    EvalScore es;
    for (const auto& tp : pairs) {
        auto vr = eval_ast(prog, {RuntimeVal::make_mod(tp.x0, mod), RuntimeVal::make_mod(tp.x1, mod)});
        es.ticks += vr.ticks;
        if (vr.status == ExecStatus::Ok && vr.val.arity == 2u &&
            static_cast<uint64_t>(vr.val.lanes[0]) == tp.y0 &&
            static_cast<uint64_t>(vr.val.lanes[1]) == tp.y1) {
            ++es.hits;
        }
    }
    return es;
}

uint64_t ast_kraft_bits(const AstProgram& p) {
    BitWriter bw;
    encode_ast(bw, p);
    return bw.bits.size();
}

} // namespace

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

    KernelJailConfig jcfg;
    jcfg.constitution_dir = const_dir;
    jcfg.extra_ro_mounts = {
        {bank_path.string(), "observations/blind_learner_bank.bin", false},
        {train_io_path.string(), "observations/train_only_io.txt", false},
    };

    KernelJailRunResult jres = run_in_c0_readonly_jail(jcfg, [&](int ipc_wfd) -> int {
        // 1. Verify pivot_root completely unmounted host filesystem (ENOENT/EACCES on host probe & vault)
        int fd_host = ::open(host_locked_probe.c_str(), O_RDONLY);
        bool host_unmounted = (fd_host < 0);
        if (fd_host >= 0) ::close(fd_host);
        int fd_vault = ::open("/observations/origin_vault.json", O_RDONLY);
        if (fd_vault >= 0) { ::close(fd_vault); host_unmounted = false; }

        // 2. Verify read-only bind mounts fail writes with EROFS
        errno = 0;
        int fd_ro1 = ::open("/observations/blind_learner_bank.bin", O_WRONLY);
        int er1 = errno;
        if (fd_ro1 >= 0) ::close(fd_ro1);
        errno = 0;
        int fd_ro2 = ::open("/constitution/grammar.json", O_WRONLY);
        int er2 = errno;
        if (fd_ro2 >= 0) ::close(fd_ro2);
        bool ro_ok = (fd_ro1 < 0 && (er1 == EROFS || er1 == EACCES)) &&
                     (fd_ro2 < 0 && (er2 == EROFS || er2 == EACCES));

        if (!host_unmounted || !ro_ok) return 11;

        std::string train_txt = read_text_file("/observations/train_only_io.txt");
        bool zero_test = (train_txt.find("TEST") == std::string::npos);
        if (!zero_test) return 12;

        BlindLearnerBank bank = BlindLearnerBank::load_blind_bank("/observations/blind_learner_bank.bin");

        uint64_t target_mod = 0u;
        uint32_t budget_B = 300u;
        std::vector<TrainPair> train_pairs;
        {
            std::istringstream iss(train_txt);
            std::string tag;
            while (iss >> tag) {
                if (tag == "MOD") iss >> target_mod;
                else if (tag == "BUDGET") iss >> budget_B;
                else if (tag == "TRAIN") {
                    TrainPair tp; iss >> tp.x0 >> tp.x1 >> tp.y0 >> tp.y1;
                    train_pairs.push_back(tp);
                } else {
                    return 13;
                }
            }
        }
        if (target_mod == 0u || train_pairs.empty()) return 14;

        BlindLearnerIpcBundle bundle;
        bundle.jail_unmounted_host_ok = host_unmounted;
        bundle.jail_ro_erofs_ok = ro_ok;
        bundle.jail_zero_test_pairs_ok = zero_test;
        bundle.target_mod = target_mod;
        bundle.budget_limit = budget_B;

        // Arm 1: NoTransfer (Shared FairBottomUpTuple2Enumerator capped at B=300; target is at rank 6671)
        {
            BlindLearnerArmIpc arm;
            arm.mode = "NoTransfer";
            arm.train_total = static_cast<uint32_t>(train_pairs.size());
            arm.budget_limit = budget_B;
            FairBottomUpTuple2Enumerator enumerator(target_mod);
            AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
            int best_hits = -1;
            for (uint64_t r = 0u; r < FairBottomUpTuple2Enumerator::kTotalCount && arm.budget_used < budget_B; ++r) {
                AstProgram cand = enumerator.candidate_at(r);
                EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                arm.train_ticks += sc.ticks;
                ++arm.budget_used;
                if (sc.hits > best_hits) { best_hits = sc.hits; best = std::move(cand); }
                if (best_hits == static_cast<int>(train_pairs.size())) break;
            }
            arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
            arm.best_ast = std::move(best);
            bundle.arms.push_back(std::move(arm));
        }

        // Arm 2: RandomTransfer
        {
            BlindLearnerArmIpc arm;
            arm.mode = "RandomTransfer";
            arm.train_total = static_cast<uint32_t>(train_pairs.size());
            arm.budget_limit = budget_B;
            uint64_t rng = 0x517CC1B727220A95ULL;
            size_t pick = static_cast<size_t>(splitmix64_next(rng) % bank.blind_view().size());
            AstProgram base = rebind_carrier(bank.blind_view()[pick].ast, CarrierTag::ModM, target_mod);
            AstProgram best = base;
            int best_hits = -1;
            std::vector<size_t> lit_nodes;
            for (size_t i = 0u; i < base.nodes.size(); ++i) {
                if (base.nodes[i].op == AstOp::Lit) lit_nodes.push_back(i);
            }
            while (arm.budget_used < budget_B) {
                AstProgram cand = base;
                for (size_t ln : lit_nodes) cand.nodes[ln].imm = static_cast<int64_t>(splitmix64_next(rng) % 17ULL);
                EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                arm.train_ticks += sc.ticks;
                ++arm.budget_used;
                if (sc.hits > best_hits) { best_hits = sc.hits; best = std::move(cand); }
                if (best_hits == static_cast<int>(train_pairs.size())) break;
            }
            arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
            arm.best_ast = std::move(best);
            bundle.arms.push_back(std::move(arm));
        }

        // Arm 3: ShamTransfer
        {
            BlindLearnerArmIpc arm;
            arm.mode = "ShamTransfer";
            arm.train_total = static_cast<uint32_t>(train_pairs.size());
            arm.budget_limit = budget_B;
            AstProgram sham_schema = make_sham_schema();
            AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
            int best_hits = -1;
            for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
                for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                    CarrierBindingSpec sp{CarrierTag::ModM, target_mod, {
                        make_lit(c0, CarrierTag::ModM, target_mod),
                        make_lit(c1, CarrierTag::ModM, target_mod)
                    }};
                    InstantiatedSchemaResult ir = instantiate_schema(sham_schema, sp);
                    EvalScore sc = eval_tuple2(ir.concrete_ast, train_pairs, target_mod);
                    arm.train_ticks += sc.ticks + ir.adapter_ticks;
                    ++arm.budget_used;
                    if (sc.hits > best_hits) {
                        best_hits = sc.hits; best = std::move(ir.concrete_ast);
                        arm.adapter_bits = ir.adapter_bits; arm.adapter_ticks = ir.adapter_ticks;
                    }
                    if (best_hits == static_cast<int>(train_pairs.size())) break;
                }
                if (best_hits == static_cast<int>(train_pairs.size())) break;
            }
            arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
            arm.best_ast = std::move(best);
            bundle.arms.push_back(std::move(arm));
        }

        // Arm 4: AutoSelect_L2
        {
            BlindLearnerArmIpc arm;
            arm.mode = "AutoSelect_L2";
            arm.train_total = static_cast<uint32_t>(train_pairs.size());
            arm.budget_limit = budget_B;
            AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
            int best_hits = -1;
            size_t best_idx = 0u;
            for (size_t i = 0u; i < bank.blind_view().size() && arm.budget_used < budget_B; ++i) {
                const auto& h = bank.blind_view()[i];
                if (h.param_argc != 2 || h.return_arity != 2) continue;
                AstProgram cand = rebind_carrier(h.ast, CarrierTag::ModM, target_mod);
                EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                arm.train_ticks += sc.ticks;
                ++arm.budget_used;
                if (sc.hits > best_hits || (sc.hits == best_hits && cand.nodes.size() > best.nodes.size())) {
                    best_hits = sc.hits; best = std::move(cand); best_idx = i;
                }
            }
            AstProgram chosen = rebind_carrier(bank.blind_view()[best_idx].ast, CarrierTag::ModM, target_mod);
            std::vector<size_t> lit_nodes;
            for (size_t i = 0u; i < chosen.nodes.size(); ++i) {
                if (chosen.nodes[i].op == AstOp::Lit) lit_nodes.push_back(i);
            }
            for (int64_t d = 0; d <= 16 && arm.budget_used < budget_B; ++d) {
                AstProgram cand = chosen;
                for (size_t ln : lit_nodes) cand.nodes[ln].imm = d;
                EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                arm.train_ticks += sc.ticks;
                ++arm.budget_used;
                if (sc.hits > best_hits) { best_hits = sc.hits; best = std::move(cand); }
            }
            if (lit_nodes.size() >= 3u) {
                for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
                    for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                        for (int64_t c2 = 0; c2 <= 16 && arm.budget_used < budget_B; ++c2) {
                            AstProgram cand = chosen;
                            cand.nodes[lit_nodes[0]].imm = c0;
                            cand.nodes[lit_nodes[1]].imm = c1;
                            cand.nodes[lit_nodes[2]].imm = c2;
                            EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                            arm.train_ticks += sc.ticks;
                            ++arm.budget_used;
                            if (sc.hits > best_hits) { best_hits = sc.hits; best = std::move(cand); }
                        }
                    }
                }
            }
            arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
            arm.best_ast = std::move(best);
            bundle.arms.push_back(std::move(arm));
        }

        // Arm 5: AutoMerge_L3 (P1-02 General MDL anti-unification over ALL compatible pairs, NO hole_count==2 filter)
        {
            BlindLearnerArmIpc arm;
            arm.mode = "AutoMerge_L3";
            arm.train_total = static_cast<uint32_t>(train_pairs.size());
            arm.budget_limit = budget_B;

            struct RankedSchema {
                int64_t mdl_gain{0};
                AntiUnifyResult au{};
            };
            std::vector<RankedSchema> candidates;
            const auto& view = bank.blind_view();
            for (size_t i = 0u; i < view.size(); ++i) {
                for (size_t j = i + 1u; j < view.size(); ++j) {
                    if (view[i].param_argc != 2 || view[j].param_argc != 2 ||
                        view[i].return_arity != 2 || view[j].return_arity != 2) continue;
                    AntiUnifyResult au = anti_unify_pair(view[i].ast, view[j].ast);
                    if (au.hole_count >= 1u) {
                        uint64_t raw_bits = ast_kraft_bits(view[i].ast) + ast_kraft_bits(view[j].ast);
                        uint64_t sch_bits = ast_kraft_bits(au.schema);
                        for (const auto& fa : au.hole_fillers_a) sch_bits += ast_kraft_bits(fa);
                        for (const auto& fb : au.hole_fillers_b) sch_bits += ast_kraft_bits(fb);
                        int64_t gain = static_cast<int64_t>(raw_bits) - static_cast<int64_t>(sch_bits);
                        if (gain > 0) {
                            candidates.push_back({gain, std::move(au)});
                        }
                    }
                }
            }
            std::sort(candidates.begin(), candidates.end(), [](const RankedSchema& a, const RankedSchema& b) {
                if (a.mdl_gain != b.mdl_gain) return a.mdl_gain > b.mdl_gain;
                return a.au.hole_count < b.au.hole_count;
            });

            AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
            int best_hits = -1;
            for (const auto& rc : candidates) {
                if (arm.budget_used >= budget_B || best_hits == static_cast<int>(train_pairs.size())) break;
                const uint32_t K = rc.au.hole_count;
                std::vector<int64_t> vals(K, 0);
                while (arm.budget_used < budget_B) {
                    std::vector<AstProgram> fillers;
                    fillers.reserve(K);
                    for (uint32_t hi = 0u; hi < K; ++hi) {
                        fillers.push_back(make_lit(vals[hi], CarrierTag::ModM, target_mod));
                    }
                    CarrierBindingSpec sp{CarrierTag::ModM, target_mod, std::move(fillers)};
                    InstantiatedSchemaResult ir = instantiate_schema(rc.au.schema, sp);
                    EvalScore sc = eval_tuple2(ir.concrete_ast, train_pairs, target_mod);
                    arm.train_ticks += sc.ticks + ir.adapter_ticks;
                    ++arm.budget_used;
                    if (sc.hits > best_hits) {
                        best_hits = sc.hits;
                        best = std::move(ir.concrete_ast);
                        arm.adapter_bits = ir.adapter_bits;
                        arm.adapter_ticks = ir.adapter_ticks;
                        bundle.discovered_schema = rc.au.schema;
                        bundle.type_var_count = rc.au.type_var_count;
                        bundle.hole_count = rc.au.hole_count;
                        bundle.winning_binding = sp;
                    }
                    if (best_hits == static_cast<int>(train_pairs.size())) break;

                    // General K-dimensional odometer over [0..16]^K
                    bool advanced = false;
                    for (int idx = static_cast<int>(K) - 1; idx >= 0; --idx) {
                        if (vals[static_cast<size_t>(idx)] < 16) {
                            ++vals[static_cast<size_t>(idx)];
                            advanced = true;
                            break;
                        }
                        vals[static_cast<size_t>(idx)] = 0;
                    }
                    if (!advanced) break;
                }
            }
            arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
            arm.best_ast = std::move(best);
            bundle.arms.push_back(std::move(arm));
        }

        BitWriter bw;
        encode_blind_ipc_bundle(bw, bundle);
        std::vector<uint8_t> packed = pack_kraft_bits(bw.bits);
        return ipc_write_frame(ipc_wfd, packed.data(), packed.size()) ? 0 : 15;
    });

    if (!jres.jail_setup_ok || jres.exit_code != 0 || jres.ipc_payload.empty()) {
        std::cerr << "[FAIL] C0 jailed blind learner failed: exit=" << jres.exit_code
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
