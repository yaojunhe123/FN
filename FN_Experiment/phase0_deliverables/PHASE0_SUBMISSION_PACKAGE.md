# FN v2.3-Final — Phase 0 工程证据送审总包

本目录严格遵循 **Phase 0 准入边界** 构建，**尚未启动任何 Phase I 正式学习实验**。六项送审实物证据索引如下：

1. **S00 先天白盒快照**：[`S00_initial/`](S00_initial/whitebox_report.html)（含 `genome.fngenome`、`genome.kraft.bin`、自动生成 SVG 拓扑图及 `manifest.json` 证实 `0` 习得器官、`0` 习得定律）
2. **隔离沙箱人工夹具前后快照与五维差分**：[`quarantined_fixture_sandbox/`](quarantined_fixture_sandbox/fixture_diff/structure_diff.svg)（完整覆盖 10 类事件、7 层写一次不可变性及 `fixture_pre -> fixture_post` 差分）
3. **独立进程冷启动恢复 10 项验收报告**：[`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md)（[`cold_start_recovery_report.json`](cold_start_recovery_report.json)）
4. **事件级加密哈希链增量重放报告**：[`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md)（[`event_replay_report.json`](event_replay_report.json)）
5. **Bare Lean 4.36.0 无前缀编解码与机器语义形式化证明**：[`primitive_semantics.lean`](../constitution/primitive_semantics.lean)、[`kraft_prefix_free_proof.lean`](../constitution/kraft_prefix_free_proof.lean) 及 [`lean_proof_verification_log.json`](lean_proof_verification_log.json)
6. **源码清单与九面审计台账（含脱敏核查）**：[`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md)（[`source_and_provenance_audit.json`](source_and_provenance_audit.json)）与 [`source_manifest.json`](../constitution/source_manifest.json)
