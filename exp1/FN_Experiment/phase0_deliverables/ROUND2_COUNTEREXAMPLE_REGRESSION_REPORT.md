# Phase 0 Red-Team Defect-Reproducing Counterexample Regression Report (`CE-01`..`CE-19`)

| ID | Audit Finding Verified | Status | Evidence |
| :---: | :--- | :---: | :--- |
| `CE-01` | P0-01 Finite-Point Fake AST Rejected vs Independent Spec | **PASS** | `finite_1_5_10=matched universal_spec_rejected=logical_decide_fail` |
| `CE-02` | P0-02 Proof Gate Blocks CandidateQuarantined Route & Supersede | **PASS** | `direct_route_blocked=PASS candidate_quarantined=PASS uncertified_supersede_blocked=PASS` |
| `CE-03` | P0-03 Non-Empty 14-Section C++ == Lean Encoding Correspondence | **PASS** | `bits=1445 lean_decide_exact=PASS` |
| `CE-04` | P0-04 KO Route(-1)->TrapInvalid, 6-Arg Tuple, InvalidSlot & Fuel Parity | **PASS** | `ko_status=4 tuple=(11,66) bad_slot=4 tight_fuel=2` |
| `CE-05` | P0-05 Active MDL Bills Superseded CallDeps, TopologyEdges, & Priors | **PASS** | `call_dep_delta=36 edge_delta=17` |
| `CE-06` | P1-01 fsync Failure Rollback & Cross-Layer Desync Rejection | **PASS** | `F6=PASS F7=PASS verified` |
| `CE-07` | P1-02 Topology Edges Drive Macro/Filter/Scorer Execution Causally | **PASS** | `wired_score=16 severed_score=4` |
| `CE-08` | P1-03 Unsound N=10-Only Law Rejected & Eng Harness Labeled | **PASS** | `eng_p5_rejected_const55=PASS harness_labeled=PASS` |
| `CE-09` | P1-04 OS Sandbox Strict EACCES (Refuses ENOENT Bypass) | **PASS** | `strict_EACCES=PASS ENOENT_rejected=PASS` |
| `CE-10` | R3-P0-01 TrustedProofAuthority Rejects Forged/Self-Signed/Sorry Certs | **PASS** | `empty_sha_rejected=PASS self_signed_rejected=PASS sorry_rejected=PASS` |
| `CE-11` | R3-P0-02 Per-Organ Proof Manifest Flags Unproved Organ #2 as UnknownUnproved | **PASS** | `manifest=PASS unproved_id2_status=UnknownUnproved gate_blocks_active_unproved=PASS` |
| `CE-12` | R3-P0-03 Linux Kernel Namespace pivot_root + MS_RDONLY C0 Jail | **PASS** | `user_mount_ns=PASS pivot_root=PASS EROFS=PASS ipc=PASS` |
| `CE-13` | R3-P1-01 Lean Kraft Correspondence Verifies 17 Organs & Reports Over-Budget Out-of-Scope | **PASS** | `org17_verified=VERIFIED_EXACT(bits=5048,organs=17) over_budget=UNVERIFIED_OUT_OF_SCOPE(bits=14332,bound=8192,organs=17)` |
| `CE-14` | R3-P1-02 Sparse CallOrgan ID Dispatch, 128-bit Native ABI & TrapOverflow Guard | **PASS** | `sparse_id42_i128_vm_eq=PASS safeI64_overflow_trap1=PASS` |
| `CE-15` | R3-P1-03 4-Way Lean Classifier Separates Refutation, Incomplete & Syntax | **PASS** | `verified=PASS refuted=PASS incomplete=PASS syntax=PASS` |
| `CE-16` | R4-P0-01 Domain/Spec/Resource Binding Blocks Narrow Cert Routing & Runtime OOB | **PASS** | `narrow_rejected=PASS tamper_rejected=PASS oob_10001_trap4=PASS` |
| `CE-17` | R4-P0-02 Static C0 Learner ELF Cleanroom + fexecve Kernel Jail & Referee IPC | **PASS** | `static_elf_cleanroom=PASS fexecve_jail_ipc_authority=PASS` |
| `CE-18` | R4-P1-01..05 RFC2104 HMAC-SHA256, Unified 8192 Budget & Authority-Backed Manifest | **PASS** | `rfc4231_hmac=PASS budget_8192=PASS null_registry_unproved=PASS` |
| `CE-19` | R5-P0-01 Fail-Closed Task Routing, Unified Identity, All-Routes Audit & Spec SHA-256 | **PASS** | `fail_closed_unreg=PASS task_idx_name_unified=PASS all_routes_checked=PASS spec_sha256_tamper=PASS` |
