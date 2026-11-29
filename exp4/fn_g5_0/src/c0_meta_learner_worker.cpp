#define FN_EXP4_CLEANROOM_WORKER_ONLY 1
#include "../include/phi0_meta_evolver.hpp"

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

// Separately compiled standalone static cleanroom ELF (`c0_meta_learner_worker`).
// Contains ZERO RefereeTaskInstance specs, ZERO sealed vault strings, ZERO independent oracles!
int main(int argc, char** argv) {
    if (argc < 5) return 2;
    int req_wfd = std::atoi(argv[1]);
    int resp_rfd = std::atoi(argv[2]);
    int stage_mode = std::atoi(argv[3]);
    std::string action = argv[4];
    uint64_t seed = (argc >= 6) ? std::strtoull(argv[5], nullptr, 10) : 0ULL;
    uint32_t win_idx = (argc >= 7) ? static_cast<uint32_t>(std::strtoul(argv[6], nullptr, 10)) : 0u;
    uint64_t b_aux_ticks = (argc >= 8) ? std::strtoull(argv[7], nullptr, 10) : kDefaultBAuxTicks;
    (void)seed;

    // 1. Independently verify zero leaked FDs >= 5
    for (int fd = 5; fd <= 256; ++fd) {
        if (::fcntl(fd, F_GETFD) != -1 || errno != EBADF) return 10;
    }
    // 2. Verify host detachment + read-only /k_space & /a_space
    if (fs::exists("/home") || fs::exists("/mnt")) return 11;
    if (!fs::exists("/k_space/k_state.json") || !fs::exists("/a_space/a_state.bin")) return 12;
    {
        int wchk = ::open("/k_space/tamper_probe.txt", O_CREAT | O_WRONLY, 0644);
        if (wchk >= 0) { ::close(wchk); return 13; }
        if (errno != EROFS && errno != EACCES) return 14;
    }

    if (stage_mode == static_cast<int>(KAStageMode::TaskSolveReadWriteOnlyK) ||
        stage_mode == static_cast<int>(KAStageMode::SealedRetrospectiveEval)) {
        if (fs::exists("/h_syn")) return 15;
    } else if (stage_mode == static_cast<int>(KAStageMode::WindowPhiMetaEvolution)) {
        if (fs::exists("/task_obs") || !fs::exists("/h_syn/syn_traces.bin")) return 16;
    }

    if (action == "audit_only") {
        ipc_send_msg(req_wfd, IpcMsgKind::WorkerAuditReq, {1u, 0u, 0u, 0u});
        IpcMsgKind mk{}; std::vector<uint8_t> rp;
        if (!ipc_recv_msg(resp_rfd, mk, rp)) return 21;
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return 0;
    }

    if (action == "probe_h_syn_leak_attempt") {
        std::ifstream ifs("/h_syn/syn_traces.bin");
        if (ifs.good()) return 99;
        ipc_send_msg(req_wfd, IpcMsgKind::WorkerAuditReq, {0u});
        IpcMsgKind mk{}; std::vector<uint8_t> rp;
        ipc_recv_msg(resp_rfd, mk, rp);
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return 0;
    }

    if (action == "phi_window_run") {
        auto read_bin = [](const char* p) -> std::vector<uint8_t> {
            std::ifstream ifs(p, std::ios::binary);
            return std::vector<uint8_t>(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
        };
        std::vector<Exp4LearnerRecord> existing_learners;
        std::vector<TaskPracticeTrace> h_syn_traces;
        if (!deserialize_learners_wire(read_bin("/a_space/a_state.bin"), existing_learners)) return 25;
        if (!deserialize_practice_traces_wire(read_bin("/h_syn/syn_traces.bin"), h_syn_traces)) return 26;

        FuelStack phi_fuel(b_aux_ticks / 4u);
        DualLedgerMeter phi_meter;
        std::set<std::string> known_fps;
        for (const auto& l : existing_learners) known_fps.insert(compute_32trace_behavioral_fp(l.ast));

        // Enumerate DSL-Meta candidates ONLY from H_syn TaskPracticeTraces (ZERO referee oracle!)
        auto cands = enumerate_meta_from_practice_traces(h_syn_traces, existing_learners, phi_fuel, phi_meter, 24u);

        uint32_t considered = 0;
        std::vector<MetaGraveyardEntry> gy_out;
        int64_t best_dj = 100LL;
        bool has_best = false;
        EnumeratedMetaCandidate best_mc;
        int64_t best_saved = 0;

        for (auto& mc : cands) {
            ++considered;
            std::string sha = canonical_prog_sha256(mc.prog);
            std::string fp = compute_32trace_behavioral_fp(mc.prog);
            uint64_t kbits = compute_prog_kraft_bits(mc.prog);

            if (known_fps.count(fp)) {
                gy_out.push_back(MetaGraveyardEntry{
                    win_idx, sha, "pre_ipc_duplicate_32trace_fp", 0, 0, kbits,
                    mc.cand_tier, UtilityClass::U_Unverified_PreCommit});
                continue;
            }
            known_fps.insert(fp);

            auto wire = serialize_progobj_wire(mc.prog);
            if (!ipc_send_msg(req_wfd, IpcMsgKind::WindowCounterfactualReq, wire)) return 30;
            IpcMsgKind mk{}; std::vector<uint8_t> resp;
            if (!ipc_recv_msg(resp_rfd, mk, resp) ||
                mk != IpcMsgKind::WindowCounterfactualResp || resp.size() != 40u) return 31;
            ReplaySummaryWire40 sum = ReplaySummaryWire40::decode(resp.data());
            int64_t raw_saved = static_cast<int64_t>(sum.sum_d_b_before) - static_cast<int64_t>(sum.sum_d_b_after);
            int64_t dj = raw_saved - static_cast<int64_t>(kbits);

            if ((sum.status_flags & 1u) == 0u || sum.false_kill_count > 0u || dj <= best_dj) {
                gy_out.push_back(MetaGraveyardEntry{
                    win_idx, sha,
                    (sum.false_kill_count > 0u ? "false_kill_violation"
                     : ((sum.status_flags & 1u) == 0u ? "replay_budget_exhausted" : "insufficient_delta_j")),
                    sum.false_kill_count, dj, kbits, mc.cand_tier, UtilityClass::U_Unverified_PreCommit});
                continue;
            }
            if (has_best) {
                // Previously best candidate superseded in tournament -> log to graveyard cleanly (P1-06!)
                gy_out.push_back(MetaGraveyardEntry{
                    win_idx, canonical_prog_sha256(best_mc.prog), "suboptimal_tournament_candidate", 0, best_dj,
                    compute_prog_kraft_bits(best_mc.prog), best_mc.cand_tier, UtilityClass::U_Unverified_PreCommit});
            }
            has_best = true;
            best_dj = dj;
            best_saved = raw_saved;
            best_mc = mc;
        }

        // Probe leave-one-out marginal utility for existing active organs (P1-05 2-window demotion loop!)
        struct DemoteInfo { uint32_t oid; int64_t marg; uint8_t demote; };
        std::vector<DemoteInfo> dm_out;
        for (const auto& lr : existing_learners) {
            if (!lr.active) continue;
            std::vector<uint8_t> req_b(4u);
            ReplaySummaryWire40::put_u32_le(req_b.data(), lr.organ_id);
            if (!ipc_send_msg(req_wfd, IpcMsgKind::WindowDemotionProbeReq, req_b)) return 32;
            IpcMsgKind mk{}; std::vector<uint8_t> resp;
            if (!ipc_recv_msg(resp_rfd, mk, resp) ||
                mk != IpcMsgKind::WindowDemotionProbeResp || resp.size() != 40u) return 33;
            ReplaySummaryWire40 dsum = ReplaySummaryWire40::decode(resp.data());
            // sum_d_b_after here is D_B WITH lr dropped, vs sum_d_b_before WITH lr active -> marginal = after - before
            int64_t marg = static_cast<int64_t>(dsum.sum_d_b_after) - static_cast<int64_t>(dsum.sum_d_b_before);
            uint8_t should_demote = (marg < -500LL && lr.cur_win_marginal_ticks < -500LL) ? 1u : 0u;
            dm_out.push_back(DemoteInfo{lr.organ_id, marg, should_demote});
        }

        // Pack WindowPhiReport
        std::vector<uint8_t> rep_b;
        wire_push_u32(rep_b, considered);
        wire_push_u32(rep_b, static_cast<uint32_t>(gy_out.size()));
        for (const auto& ge : gy_out) {
            wire_push_u32(rep_b, ge.window_idx);
            wire_push_str(rep_b, ge.cand_ast_sha256);
            wire_push_str(rep_b, ge.rejection_reason);
            wire_push_u32(rep_b, ge.false_kills);
            wire_push_u64(rep_b, static_cast<uint64_t>(ge.delta_j_ticks));
            wire_push_u64(rep_b, ge.kraft_bits);
            wire_push_u8(rep_b, static_cast<uint8_t>(ge.struct_tier));
            wire_push_u8(rep_b, static_cast<uint8_t>(ge.utility_class));
        }
        wire_push_u32(rep_b, has_best ? 1u : 0u);
        if (has_best) {
            append_progobj_wire(rep_b, best_mc.prog);
            wire_push_u8(rep_b, static_cast<uint8_t>(best_mc.cand_tier));
            wire_push_u64(rep_b, static_cast<uint64_t>(best_saved));
            wire_push_u32(rep_b, static_cast<uint32_t>(best_mc.parent_ids.size()));
            for (uint32_t pid : best_mc.parent_ids) wire_push_u32(rep_b, pid);
        }
        wire_push_u32(rep_b, static_cast<uint32_t>(dm_out.size()));
        for (const auto& d : dm_out) {
            wire_push_u32(rep_b, d.oid);
            wire_push_u64(rep_b, static_cast<uint64_t>(d.marg));
            wire_push_u8(rep_b, d.demote);
        }
        if (!ipc_send_msg(req_wfd, IpcMsgKind::WindowPhiReport, rep_b)) return 34;
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return 0;
    }

    return 0;
}
