# FN v2.3-Final — Phase 0 工程证据送审总包（红队整改复验版）

本目录严格遵循 **Phase 0 准入边界** 构建，**尚未启动任何 Phase I 正式学习实验**。针对提交 `f95e2358b8b9835934c832fc61876a6282e845d5` 红队审查提出的 6 项 P0 阻断缺陷与 10 项整改指令已全部落实并经冷进程与 Live Lean 4.36 核查通过。

## 实物证据索引

1. **物理隔离的 HELD-OUT 裁判端**：[`held_out_referee/referee_task_theorems.lean`](../../held_out_referee/referee_task_theorems.lean) & [`task_domain_specs.json`](../../held_out_referee/task_domain_specs.json)（已从干净宪法彻底迁出 S04 极点修正公式与四次凸域定理）
2. **S00 先天干净白盒快照**：[`S00_initial/whitebox_report.html`](S00_initial/whitebox_report.html)（`0` 任务器官、`0` 学习器器官、`0` 定律、`42` 项白盒文件）
3. **隔离沙箱 CoW 演进前后快照与五维差分**：[`quarantined_fixture_sandbox/`](quarantined_fixture_sandbox/fixture_diff/structure_diff.svg)（基于 POSIX `O_RDWR` + `fsync` 真正追加写，`S00 -> fixture_pre -> fixture_post` 物理前缀页逐字节不可变）
4. **CoW 崩溃/篡改/超限故障注入报告（5/5 PASS）**：[`COW_FAULT_INJECTION_REPORT.md`](COW_FAULT_INJECTION_REPORT.md)（[`cow_fault_injection_report.json`](cow_fault_injection_report.json)）
5. **独立冷进程纯磁盘事件重放报告**：[`EVENT_REPLAY_REPORT.md`](EVENT_REPLAY_REPORT.md)（[`event_replay_report.json`](event_replay_report.json)）——由独立进程 [`replay_events_cold.cpp`](../../fn_phase0/src/replay_events_cold.cpp) 仅读取磁盘 `S00` 与 `event_stream.jsonl` 全载荷重放校验 `strict_equals`
6. **独立冷启动 10 项功能验收报告（含 Live Lean 内核验证）**：[`COLD_START_RECOVERY_REPORT.md`](COLD_START_RECOVERY_REPORT.md)（[`cold_start_recovery_report.json`](cold_start_recovery_report.json)）
7. **Bare Lean 4.36.0 11-AST 128-bit 语义与 14 段全状态无前缀编解码证明**：[`primitive_semantics.lean`](../constitution/primitive_semantics.lean)、[`kraft_prefix_free_proof.lean`](../constitution/kraft_prefix_free_proof.lean) 及 [`lean_proof_verification_log.json`](lean_proof_verification_log.json)
8. **全量源码、环境与十面合规审计报告**：[`SOURCE_AUDIT_REPORT.md`](SOURCE_AUDIT_REPORT.md)、[`source_manifest.json`](../constitution/source_manifest.json)、[`environment_manifest.json`](../constitution/environment_manifest.json)
