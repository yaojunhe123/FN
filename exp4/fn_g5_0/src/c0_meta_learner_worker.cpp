#include "../include/ka_boundary_and_ipc.hpp"

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

// Separately compiled standalone worker ELF (`c0_meta_learner_worker`).
// Contains ZERO referee task definitions, oracle specs, or sealed vault paths.
// Runs inside CLONE_NEWUSER|CLONE_NEWNS + pivot_root RO jail over exclusive FD 3/4 IPC.
int main(int argc, char** argv) {
    if (argc < 5) return 2;
    int req_wfd = std::atoi(argv[1]);
    int resp_rfd = std::atoi(argv[2]);
    int stage_mode = std::atoi(argv[3]);
    std::string action = argv[4];

    // 1. Independently verify zero leaked host FDs (all FD >= 5 must be closed / EBADF)
    for (int fd = 5; fd <= 256; ++fd) {
        if (::fcntl(fd, F_GETFD) != -1 || errno != EBADF) {
            return 10; // Leaked FD detected!
        }
    }

    // 2. Verify host filesystem detachment & strict (K, A, H) mount boundaries
    if (fs::exists("/home") || fs::exists("/mnt")) {
        return 11; // Host root leaked!
    }
    if (!fs::exists("/k_space/k_state.json") || !fs::exists("/a_space/a_state.json")) {
        return 12; // Missing K or A mount
    }
    // Check read-only immutability on /k_space
    {
        int wchk = ::open("/k_space/tamper_probe.txt", O_CREAT | O_WRONLY, 0644);
        if (wchk >= 0) { ::close(wchk); return 13; }
        if (errno != EROFS && errno != EACCES) return 14;
    }

    if (stage_mode == static_cast<int>(KAStageMode::TaskSolveReadWriteOnlyK) ||
        stage_mode == static_cast<int>(KAStageMode::SealedRetrospectiveEval)) {
        // In single-task & sealed-eval mode, /h_syn MUST NOT exist!
        if (fs::exists("/h_syn")) return 15;
    } else if (stage_mode == static_cast<int>(KAStageMode::WindowPhiMetaEvolution)) {
        // In Window Phi mode, /task_obs MUST NOT exist!
        if (fs::exists("/task_obs") || !fs::exists("/h_syn/syn_traces.json")) return 16;
    }

    if (action == "audit_only") {
        // Negative probe verification completed cleanly inside jail
        std::vector<uint8_t> ok_payload{1u, 0u, 0u, 0u};
        if (!ipc_send_msg(req_wfd, IpcMsgKind::WorkerAuditReq, ok_payload)) return 20;
        IpcMsgKind mk{};
        std::vector<uint8_t> rp;
        if (!ipc_recv_msg(resp_rfd, mk, rp)) return 21;
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return 0;
    }

    if (action == "probe_h_syn_leak_attempt") {
        // Red-team negative attack: child attempts to open /h_syn/syn_traces.json when disallowed
        std::ifstream ifs("/h_syn/syn_traces.json");
        if (ifs.good()) return 99; // Should NEVER succeed in sealed/task mode!
        std::vector<uint8_t> blocked_payload{0u};
        ipc_send_msg(req_wfd, IpcMsgKind::WorkerAuditReq, blocked_payload);
        IpcMsgKind mk{};
        std::vector<uint8_t> rp;
        ipc_recv_msg(resp_rfd, mk, rp);
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return 0;
    }

    if (action == "phi_window_run") {
        // Construct an active probing LearnerOrgan (DSL-Meta program querying QueryEnv(cap_e, 8) + x0)
        // from inside the isolated C0 worker and ship it over FD 3/4 to parent WindowReplayReferee!
        ProgObj cand;
        cand.header.prog_kind = ProgKind::LearnerProg;
        cand.header.in_port_mask = kInEnvQueryCap | kInFrontierStats;
        cand.header.out_port_kind = OutPortKind::CandidateAst;
        cand.header.param_argc = 4; // slot 0=cap_env, slot 1=cap_eval, slot 2=h_base, slot 3=x0

        MetaNode v_cap; v_cap.op = static_cast<uint8_t>(fn_shared::AstOp::Var); v_cap.subop = 0;
        int32_t i_cap = cand.add_node(v_cap);
        MetaNode l_probe; l_probe.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l_probe.imm_i64 = 8;
        int32_t i_p8 = cand.add_node(l_probe);
        MetaNode q_node; q_node.op = static_cast<uint8_t>(MetaOp::QueryEnv); q_node.ch = {i_cap, i_p8, -1, -1};
        int32_t i_q8 = cand.add_node(q_node);
        // Also query 0 -> y(0) to form simple slope probe program
        MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 0;
        int32_t i_l0 = cand.add_node(l0);
        MetaNode q0; q0.op = static_cast<uint8_t>(MetaOp::QueryEnv); q0.ch = {i_cap, i_l0, -1, -1};
        int32_t i_q0 = cand.add_node(q0);
        // Compute c0 + c1 check (novel QueryEnv probe f(8) executed by parent referee!)
        MetaNode add_q; add_q.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        add_q.subop = static_cast<uint8_t>(fn_shared::AluOp::Add);
        add_q.ch = {i_q8, i_q0, -1, -1};
        cand.header.root_idx = cand.add_node(add_q);

        auto wire_bytes = serialize_progobj_wire(cand);
        if (!ipc_send_msg(req_wfd, IpcMsgKind::WindowCounterfactualReq, wire_bytes)) return 30;
        IpcMsgKind mk{};
        std::vector<uint8_t> resp;
        if (!ipc_recv_msg(resp_rfd, mk, resp) ||
            mk != IpcMsgKind::WindowCounterfactualResp || resp.size() != 40u) {
            return 31;
        }
        ReplaySummaryWire40 sum = ReplaySummaryWire40::decode(resp.data());
        ipc_send_msg(req_wfd, IpcMsgKind::Finish, {});
        return ((sum.status_flags & 1u) != 0u) ? 0 : 32;
    }

    return 0;
}
