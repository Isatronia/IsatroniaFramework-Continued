# 可恢复的任务

[English](tasks.md) | 中文

在仓库根目录运行 `uv run --project tools/governance python tools/governance/gov.py task`，后接下列命令。L0 无需任务文件。L1 仅保存 `.agents/work/G01/current.md`。L2 在 `tasks/` 中为每个子任务添加一份 Markdown。状态变化时保持路径不变，避免链接失效。YAML 文件头维护状态、归属、修订号、证据和精简转换历史。正文描述目标或子任务范围。通过稳定编号引用较长的验收条件、问题和原始日志。优先阅读当前状态和相关子任务。

## 创建与分配

```text
create G01 --level L2 --title "Sprite loading" --criteria "AC-01 decode malformed input safely"
add G01 T01 --title "Check bounds" --owner parser --writes src/parser.cpp --criteria AC-01
status G01
```

协调者创建目标、分配准确仓库路径并推进目标。通过 `--depends T01` 指定依赖。列出所有变更路径，重命名时包含新旧路径。L1 创建时指定 `--writes`。跨目标同一路径同时仅允许一名写入者。重新分配前停止原写入者。执行者使用 `--actor` 仅推进自己的子任务。身份为声明，不提供认证。工具串行更新，可传 `--revision` 拒绝过期修改。仅在没有其他写入者更新该记录时编辑正文。每份文件应符合文档长度限制。

## 推进

```text
transition G01 APPROVED
transition G01 DOCUMENTED
transition G01 IMPLEMENTING
transition G01 IN_PROGRESS --task T01 --actor parser
transition G01 IN_REVIEW --task T01 --actor parser
transition G01 VERIFIED --task T01 --actor parser --evidence "AC-01 passed malformed fixture" --reviewer audit
transition G01 REVIEWING
transition G01 VERIFYING --reviewer audit
transition G01 READY --evidence "AC-01 passed integrated tests"
```

初始状态为 PROPOSED。经用户批准后进入 APPROVED。确认双语规范或豁免后进入 DOCUMENTED。在 IMPLEMENTING 前执行准备检查。子任务未分配时为 PENDING，已分配时为 ASSIGNED。依赖通过后才能开始。审查失败退回 IN_PROGRESS。仅为实际通过的检查提供通过证据。L2 要求独立审查，没有未解决的阻塞问题，审查者不得参与实施。审查最终暂存变更。集成审查期间已跟踪文件不得有未暂存差异。审查后内容改变须重新审查。

进入 REVIEWING 时可使用 `--checkpoint` 提交已验证的部分，未开始的子任务继续等待。对应提交成功后目标返回 DOCUMENTED，重新执行准备检查。最终提交要求全部子任务已验证或经用户同意明确取消。提交后仅在父提交与暂存内容匹配时标记 DONE。手动恢复使用 `finish G01`。

## 恢复

原写入者停止后使用 `assign G01 T01 --owner replacement --writes src/parser.cpp`，由新写入者继续。

使用 `resume G01` 检查 HEAD、工作区变更、文件归属、快照和过期证据。继续前重新确认写入者，调查未知修改。进入 BLOCKED 时提供 `--reason`，解决后返回记录的状态。仅用户取消时才能附理由进入 CANCELLED。集成失败退回 IMPLEMENTING，规范变化退回 DOCUMENTED。过期子任务标记 INVALIDATED 后重新开始。若 HEAD 独立移动，先核对差异，再用 `rebase G01 --reason "reviewed external changes"` 重设基准并使旧验证失效。验收条件改变后再次与用户确认。

仅在 DONE 后运行 `clean G01`。先保留长期决策和提交验证摘要。清理仅移除该已完成目标的已知临时记录。额外文件需单独检查。
