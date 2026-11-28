# FN v2.3-Final — Phase 0 工程证据送审总包（第五轮 R5-P0-01 门禁收紧与 Phase I 放行申请版）

本目录严格遵循 **Phase 0 准入边界** 构建，**尚未启动任何 Phase I 正式学习实验**。针对 `f95e235`、`2a325e7`、`ac738d8`、`a444924` 与 `fb02d33`（`R5-P0-01`）历轮红队审查指出的全部 P0 阻断缺陷与 P1 重大/收尾问题已完成最终闭环，并附带 `CE-01`..`CE-19` 可复现反例回归证据。

## 实物证据索引

1. **Phase 0 最终验收报告与 Phase I 放行申请书**：[`PHASE0_FINAL_ACCEPTANCE_AND_PHASE1_APPLICATION.md`](PHASE0_FINAL_ACCEPTANCE_AND_PHASE1_APPLICATION.md)
2. **红队反例复现与修复回归报告（19/19 PASS）**：[`ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md`](ROUND2_COUNTEREXAMPLE_REGRESSION_REPORT.md)（[`round2_counterexample_regression_report.json`](round2_counterexample_regression_report.json)）
3. **红队整改总表**：[`PHASE0_REMEDIATION_VERIFICATION_REPORT.md`](PHASE0_REMEDIATION_VERIFICATION_REPORT.md)
4. **独立静态 `C0` 学习进程、内核 `fexecve` + `pivot_root` + `MS_RDONLY` 隔离与裁判规范**：[`c0_isolated_learner_worker.cpp`](../../fn_phase0/src/c0_isolated_learner_worker.cpp) + [`c0_kernel_jail_probe.cpp`](../../fn_phase0/src/c0_kernel_jail_probe.cpp) + [`task_domain_specs.json`](../../held_out_referee/task_domain_specs.json)
5. **S00 先天干净白盒快照**：[`S00_initial/whitebox_report.html`](S00_initial/whitebox_report.html)（含 `phiS` 全量 14 段 Lean $\leftrightarrow$ C++ 比特一致性验证）
6. **隔离沙箱 4 角色拓扑演进前后快照与差分**：[`quarantined_fixture_sandbox/`](quarantined_fixture_sandbox/fixture_diff/structure_diff.svg)（仅作 Phase 0 工程就绪探针，明确标注非科研学习结论）
7. **CoW 崩溃/fsync失败/跨层篡改故障注入报告（7/7 PASS）**：[`COW_FAULT_INJECTION_REPORT.md`](COW_FAULT_INJECTION_REPORT.md)（[`cow_fault_injection_report.json`](cow_fault_injection_report.json)）
8. **独立冷进程纯磁盘事件重放报告（含 `TrustedProofAuthority` Bare Lean 与域合同复核）**：[`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md)（[`event_replay_report.json`](event_replay_report.json)）
9. **独立冷启动 10 项验收（含权柄背书 `proof_coverage_manifest.json`、全路由核验与运行时域越界拦截）**：[`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md)（[`cold_start_recovery_report.json`](cold_start_recovery_report.json)）
10. **Bare Lean 4.36.0 机器语义、全字段 1-to-1 无前缀编码与十面审计台账**：[`primitive_semantics.lean`](../constitution/primitive_semantics.lean)、[`kraft_prefix_free_proof.lean`](../constitution/kraft_prefix_free_proof.lean)、[`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md)
