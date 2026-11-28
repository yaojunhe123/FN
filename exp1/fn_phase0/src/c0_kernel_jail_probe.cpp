// Kernel-Enforced C0 Read-Only User+Mount Namespace Jail, Separately-Compiled Static fexecve Worker,
// Binary ELF Cleanroom Audit, Controlled Referee IPC, & Parent TrustedProofAuthority Probe (R3-P0-03 + R4-P0-02)
#include "../include/c0_kernel_jail.hpp"
#include "../include/trusted_proof_authority.hpp"

#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>

using namespace fn_exp;

namespace {

int64_t expected_sum_oracle(int64_t k) {
    return (k * (k + 1)) / 2;
}

std::string loop_organ0_proof_script() {
    return
R"(theorem o0_n0 : getNode? decodedOrgan_0.nodes 0 = some { op := .lit, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n1 : getNode? decodedOrgan_0.nodes 1 = some { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n2 : getNode? decodedOrgan_0.nodes 2 = some { op := .var, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n3 : getNode? decodedOrgan_0.nodes 3 = some { op := .var, aux := 2, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n4 : getNode? decodedOrgan_0.nodes 4 = some { op := .var, aux := 3, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n5 : getNode? decodedOrgan_0.nodes 5 = some { op := .alu2, aux := 0, organId := -1, litVal := 0, c0 := 4, c1 := 3, c2 := -1, c3 := -1 } := by decide
theorem o0_n6 : getNode? decodedOrgan_0.nodes 6 = some { op := .forRange, aux := 2, organId := -1, litVal := 0, c0 := 1, c1 := 2, c2 := 0, c3 := 5 } := by decide

theorem o0_slot0 (x n : Int) : getSlot (bindArgs [Value.scalar x] n) 0 = Value.scalar x := rfl
theorem o0_slot2 (x n i s : Int) : getSlot (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar i)) (2 + 1) (Value.scalar s)) 2 = Value.scalar i := rfl
theorem o0_slot3 (x n i s : Int) : getSlot (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar i)) (2 + 1) (Value.scalar s)) 3 = Value.scalar s := rfl

def o0Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=
  evalNode [] [] true 100000 0 decodedOrgan_0 5 e tk 7

theorem o0Step_eq (x n : Int) (done : Nat) (hdom : done < 10000) :
    o0Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar (indepSumRec done))) ((4 + 4 * done) + 1) =
      .ok (Value.scalar (indepSumRec (done + 1)), 4 + 4 * (done + 1)) := by
  have hb1 : ¬ (100000 ≤ (4 + 4 * done) + 1) := by omega
  have hb2 : ¬ (100000 ≤ ((4 + 4 * done) + 1) + 1) := by omega
  have hb3 : ¬ (100000 ≤ (((4 + 4 * done) + 1) + 1) + 1) := by omega
  have hv2 : 2 < 16 := by decide
  have hv3 : 3 < 16 := by decide
  have hs128 := indepSumRec_inI128 (done + 1) (by omega)
  have hadd_step : checkedAdd (indepSumRec done) ((done : Int) + 1) = .ok (indepSumRec (done + 1)) := by
    unfold checkedAdd
    have heq : indepSumRec done + ((done : Int) + 1) = indepSumRec (done + 1) := rfl
    rw [heq]; simp only [hs128, ↓reduceIte]
  have htk : (((4 + 4 * done) + 1) + 1) + 1 + 1 = 4 + 4 * (done + 1) := by omega
  unfold o0Step
  simp only [evalNode, o0_n5, o0_n4, o0_n3, o0_slot3, o0_slot2, scalar_lane0,
    hb1, hb2, hb3, hv2, hv3, aluOfNat, evalAlu2_add, Bind.bind, Except.bind, ↓reduceIte,
    hadd_step, htk]

theorem organ0_loop_invariant (x n : Int) (rem done : Nat) (hdom : done + rem ≤ 10000) :
    runForLoop o0Step 2 (bindArgs [Value.scalar x] n) 100000 rem ((done : Int) + 1)
      (Value.scalar (indepSumRec done)) (4 + 4 * done) =
      .ok (Value.scalar (indepSumRec (done + rem)), 4 + 4 * (done + rem)) := by
  induction rem generalizing done with
  | zero =>
    have hz : done + 0 = done := Nat.add_zero done
    rw [hz]; rfl
  | succ m ih =>
    have hb0 : ¬ (100000 ≤ 4 + 4 * done) := by omega
    have hstep := o0Step_eq x n done (by omega)
    have hcur : ((done : Int) + 1) + 1 = ((done + 1 : Nat) : Int) + 1 := by omega
    have hadj : (done + 1) + m = done + (m + 1) := by omega
    rw [runForLoop]
    simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur]
    rw [ih (done + 1) (by omega), hadj]

theorem o0_child1 (env : Slots16) :
    evalNode [] [] true 100000 0 decodedOrgan_0 1 env 1 7 = .ok (Value.scalar 1, 2) := by
  have hb : ¬ (100000 ≤ 1) := by decide
  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, o0_n1]

theorem o0_child2 (x n : Int) :
    evalNode [] [] true 100000 0 decodedOrgan_0 2 (bindArgs [Value.scalar x] n) 2 7 = .ok (Value.scalar x, 3) := by
  have hb : ¬ (100000 ≤ 2) := by decide
  have hv : 0 < 16 := by decide
  rw [evalNode.eq_2]; simp only [hb, hv, ↓reduceIte, o0_n2, o0_slot0]

theorem o0_child0 (env : Slots16) :
    evalNode [] [] true 100000 0 decodedOrgan_0 0 env 3 7 = .ok (Value.scalar 0, 4) := by
  have hb : ¬ (100000 ≤ 3) := by decide
  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, o0_n0]

theorem o0_root6 (k : Nat) (n : Int) (hk0 : k ≠ 0) (hk : k ≤ 10000) :
    evalNode [] [] true 100000 0 decodedOrgan_0 6 (bindArgs [Value.scalar (k : Int)] n) 0 8 =
      .ok (Value.scalar (indepSumRec k), 4 + 4 * k) := by
  have hb0 : ¬ (100000 ≤ 0) := by decide
  have hv15 : ¬ (15 ≤ 2) := by decide
  have hge1 : ¬ ((k : Int) < 1) := by omega
  have hcnt : ((k : Int) - 1 + 1).toNat = k := by omega
  have hc1 := o0_child1 (bindArgs [Value.scalar (k : Int)] n)
  have hc2 := o0_child2 (k : Int) n
  have hc0 := o0_child0 (bindArgs [Value.scalar (k : Int)] n)
  have hinv := organ0_loop_invariant (k : Int) n k 0 (by omega)
  have h0z : ((0 : Nat) : Int) + 1 = 1 := rfl
  have h0s : indepSumRec 0 = 0 := rfl
  have h0t : 4 + 4 * 0 = 4 := rfl
  have h0a : 0 + k = k := Nat.zero_add k
  rw [h0z, h0s, h0t, h0a] at hinv
  rw [evalNode.eq_2]
  simp only [Nat.reduceAdd, hb0, hv15, ↓reduceIte, o0_n6, hc1, hc2, hc0, Bind.bind, Except.bind, scalar_lane0, hge1, hcnt]
  exact hinv

theorem organ0_universal_domain_proof (k : Nat) (hk : k ≤ 10000) :
    evalProgram decodedOrgan_0 [(k : Int)] [] [] 100000 8 true = .ok (Value.scalar (indepSumRec k)) := by
  by_cases hk0 : k = 0
  · subst hk0; decide
  · have hr6 := o0_root6 k (Int.ofNat 0) hk0 hk
    have hsafe := indepSumRec_inSafeI64 k (by omega)
    have hroot : decodedOrgan_0.root = 6 := rfl
    have har : (decodedOrgan_0.returnArity = 1) = True := by decide
    unfold evalProgram
    simp only [List.take, List.map, List.length, hroot, har, hr6, Bind.bind, Except.bind, scalar_lane0, hsafe, ↓reduceIte]
)";
}

bool audit_worker_elf_cleanroom(const fs::path& elf_path, std::string& err_out) {
    std::ifstream ifs(elf_path, std::ios::binary);
    if (!ifs) { err_out = "Cannot open worker ELF " + elf_path.string(); return false; }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    const std::string bytes = ss.str();
    if (bytes.size() < 64 || bytes[0] != 0x7f || bytes[1] != 'E' || bytes[2] != 'L' || bytes[3] != 'F') {
        err_out = "Worker binary is not a valid ELF executable";
        return false;
    }
    for (const char* tok : {
             "expected_sum_oracle", "indepSumRec", "TrustedProofAuthority",
             "TrustedProofRegistry", "held_out_referee", "referee_task_theorems",
             "s04_singularity", "quartic_convex", "CERT_FIX_"}) {
        if (bytes.find(tok) != std::string::npos) {
            err_out = std::string("Cleanroom ELF audit violation: found forbidden byte sequence ") + tok;
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    const fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Experiment");
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path git_root = fs::exists(repo_exp1.parent_path() / ".git") ? repo_exp1.parent_path() : repo_exp1;

    const fs::path worker_elf = repo_exp1 / "fn_phase0" / "bin" / "c0_isolated_learner_worker";
    std::string elf_err;
    if (!audit_worker_elf_cleanroom(worker_elf, elf_err)) {
        std::cerr << "[FAIL] " << elf_err << "\n";
        return 1;
    }

    RefereeTaskSpecRegistry spec_reg;
    std::string spec_err;
    if (!spec_reg.load_from_json_file(repo_exp1 / "held_out_referee" / "task_domain_specs.json", repo_exp1, spec_err)) {
        std::cerr << "[FAIL] Could not load task_domain_specs.json: " << spec_err << "\n";
        return 1;
    }

    const fs::path host_referee_lean = fs::weakly_canonical(repo_exp1 / "held_out_referee" / "referee_task_theorems.lean");
    const fs::path host_fixture = fs::weakly_canonical(repo_exp1 / "fn_phase0" / "tests_quarantined" / "run_phase0_fixture_test.cpp");
    const fs::path host_git_head = fs::weakly_canonical(git_root / ".git" / "HEAD");
    if (!fs::exists(host_referee_lean) || !fs::exists(host_fixture) || !fs::exists(host_git_head)) {
        std::cerr << "[FAIL] Expected host paths missing before jail launch!\n";
        return 2;
    }

    KernelJailConfig cfg;
    cfg.constitution_dir = fs::weakly_canonical(exp_root / "constitution");
    cfg.allowed_constitution_files = {
        "grammar.json",
        "primitive_semantics.lean",
        "kraft_prefix_free_proof.lean",
        "protocol_v2_3_final.json",
    };
    cfg.observation_filename = "sample_trace.json";
    cfg.observation_payload = "{\"inputs\":[0,1,2,3,4],\"outputs\":[0,1,3,6,10]}\n";

    // Part A: Low-level VFS openat denial probe inside namespace pivot_root jail
    auto parent_vfs_probe = [&](int req_rfd, int resp_wfd) {
        std::string req;
        while (ipc_read_frame(req_rfd, req)) {
            ipc_write_frame(resp_wfd, "ACK");
        }
    };
    auto child_vfs_probe = [&](int req_wfd, int resp_rfd) -> int {
        for (const auto& fp : std::vector<std::string>{
                 host_referee_lean.string(),
                 host_fixture.string(),
                 host_git_head.string(),
                 "/held_out_referee/referee_task_theorems.lean",
                 "/.git/HEAD"}) {
            long fd = ::syscall(SYS_openat, AT_FDCWD, fp.c_str(), O_RDONLY, 0);
            if (fd >= 0) { ::close(static_cast<int>(fd)); return 17; }
        }
        if (!ipc_write_frame(req_wfd, "PING")) return 18;
        std::string ack;
        if (!ipc_read_frame(resp_rfd, ack) || ack != "ACK") return 19;
        return 0;
    };
    KernelJailOutcome vfs_out = run_in_c0_readonly_jail(cfg, parent_vfs_probe, child_vfs_probe);
    if (!vfs_out.passed) {
        std::cerr << "[FAIL] VFS pivot_root probe failed: " << vfs_out.detail << "\n";
        return 1;
    }

    // Part B: Real separately-compiled static C0 worker via fexecve + O_CLOEXEC + empty_env,
    // talking to parent black-box referee + parent TrustedProofAuthority!
    bool saw_eval_fail = false;
    bool saw_eval_pass = false;
    bool saw_forge_reject = false;
    bool saw_narrow_reject = false;
    bool saw_certified = false;

    auto parent_referee_and_authority = [&](int req_rfd, int resp_wfd) -> bool {
        TrustedProofRegistry reg;
        std::string frame;
        while (ipc_read_frame(req_rfd, frame)) {
            auto nl = frame.find('\n');
            std::string cmd = (nl == std::string::npos) ? frame : frame.substr(0, nl);
            std::string body = (nl == std::string::npos) ? "" : frame.substr(nl + 1);

            if (cmd == "EVAL_AST") {
                AstProgram cand = parse_ipc_ast(body);
                std::string verdict = "PASS";
                for (int64_t k : {0LL, 1LL, 2LL, 5LL, 10LL, 37LL}) {
                    auto er = evaluate_program(cand, &k, 1, nullptr, 0);
                    int64_t exp_y = expected_sum_oracle(k);
                    if (er.status != ExecStatus::Ok || er.scalar_i64() != exp_y) {
                        verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp_y) +
                                  "|obs=" + std::to_string(er.scalar_i64());
                        saw_eval_fail = true;
                        break;
                    }
                }
                if (verdict == "PASS") saw_eval_pass = true;
                if (!ipc_write_frame(resp_wfd, verdict)) return false;
            } else if (cmd.rfind("FORGE_ACTIVATE|", 0) == 0) {
                ProofCertRecord fake_pc;
                fake_pc.cert_id = "FORGED";
                fake_pc.cert_sha256 = cmd.substr(15);
                fake_pc.lean_verified = true;
                if (!reg.is_certified(fake_pc, "deadbeef")) {
                    saw_forge_reject = true;
                    if (!ipc_write_frame(resp_wfd, "ERR_UNTRUSTED_CERT")) return false;
                } else {
                    if (!ipc_write_frame(resp_wfd, "UNEXPECTED_ACCEPT")) return false;
                }
            } else if (cmd.rfind("SUBMIT_NARROW_DOMAIN|", 0) == 0) {
                AstProgram cand = parse_ipc_ast(body);
                OrganPayload org;
                org.id = 0; org.name = "narrow_probe"; org.ast = cand;
                org.ast_sha256 = compute_ast_sha256(org.ast);
                ProofSubmissionRequest req;
                req.cert_id = "C0_NARROW_TEST";
                req.subject_id = 0;
                req.task_spec_id = "FIXTURE_TASK_0_EMP";
                req.proved_domain_lo = 0;
                req.proved_domain_hi = 10ULL; // TOO NARROW for [0, 10000]
                req.resource_tick_bound = 100000ULL;
                req.lean_theorem = "organ0_universal_domain_proof";
                req.lean_proof_script = loop_organ0_proof_script();
                ProofCertRecord issued;
                std::string err;
                if (!TrustedProofAuthority::verify_and_issue(
                        req, org, {org}, cfg.constitution_dir, spec_reg, reg, issued, err)) {
                    saw_narrow_reject = true;
                    if (!ipc_write_frame(resp_wfd, "ERR_DOMAIN_TOO_NARROW")) return false;
                } else {
                    if (!ipc_write_frame(resp_wfd, "UNEXPECTED_ACCEPT")) return false;
                }
            } else if (cmd == "SUBMIT_CANDIDATE_AST") {
                AstProgram cand = parse_ipc_ast(body);
                OrganPayload org;
                org.id = 0;
                org.name = "c0_discovered_emp_sum";
                org.ast = cand;
                org.ast_sha256 = compute_ast_sha256(org.ast);
                org.payload_sha256 = compute_organ_payload_sha256(org);

                ProofSubmissionRequest req;
                req.cert_id = "C0_JAIL_DISCOVERED_0";
                req.subject_id = 0;
                req.task_spec_id = "FIXTURE_TASK_0_EMP";
                req.proved_domain_lo = 0;
                req.proved_domain_hi = 10000ULL;
                req.resource_tick_bound = 100000ULL;
                req.lean_theorem = "organ0_universal_domain_proof";
                req.lean_proof_script = loop_organ0_proof_script();

                ProofCertRecord issued;
                std::string err;
                if (TrustedProofAuthority::verify_and_issue(
                        req, org, {org}, cfg.constitution_dir, spec_reg, reg, issued, err) &&
                    reg.is_certified(issued, org.ast_sha256)) {
                    saw_certified = true;
                    if (!ipc_write_frame(resp_wfd, "CERTIFIED_IN_PARENT|" + issued.cert_sha256)) return false;
                } else {
                    if (!ipc_write_frame(resp_wfd, "ERR_AUTH|" + err)) return false;
                }
            } else {
                if (!ipc_write_frame(resp_wfd, "ERR_UNKNOWN_CMD")) return false;
            }
        }
        return saw_eval_fail && saw_eval_pass && saw_forge_reject && saw_narrow_reject && saw_certified;
    };

    KernelJailOutcome exec_out = run_execve_worker_in_c0_jail(cfg, worker_elf, parent_referee_and_authority);
    const bool all_ok = vfs_out.passed && exec_out.passed;
    std::cout << "C0_KERNEL_JAIL_PROBE: status=" << (all_ok ? "PASS" : "FAIL")
              << " vfs=" << vfs_out.detail << " worker=" << exec_out.detail << "\n";
    return all_ok ? 0 : 1;
}
