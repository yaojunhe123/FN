# Phase 0 Round-2 Defect-Reproducing Counterexample Regression Report (`CE-01`..`CE-09`)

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
| `CE-09` | P1-04 OS Sandbox Denies Referee, Fixtures & Sibling Exp2 | **PASS** | `EACCES_confinement=PASS` |
