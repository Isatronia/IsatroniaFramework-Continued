# 可恢复的任务

[English](tasks.md) | 中文

在仓库根目录运行[治理工具](tools.zh.md) task。L0 无需记录。L1 目标保存在 Git 公共目录的 governance/work/G01/current.md，L2 每个子任务另有 tasks/T01.md。全部工作树共享路径。编辑正文前先读 YAML 状态、归属、修订、证据和历史。记录简短，路径稳定，编辑前停止并发写入。迁移时检查旧 .agents/work 记录。

## 创建与分配

先澄清需求，讨论中的问题暂时编号。正式提案立即占用编号，状态为 PROPOSED。[发布周期](workflow.zh.md)内主目标从 G01 递增，禁止复用已分配编号。每个目标的子任务 T01、问题 Q01、验收条件 AC01 分别从头编号。保持编号稳定，用大写前缀和至少两位十进制正整数，不加多余前导零或分隔符。跨目标引用如 G01/T01。特有约束可写在 Constraints 章节，长期规则用链接，长期决策写入 Agent Notes。

```text
propose AUTO --level L2 --title "Sprite loading" --criteria "AC01 reject malformed input"
add G01 T01 --title "Check bounds" --criteria AC01
revise G01 --criteria "AC01 reject invalid bounds" --reason "Clarify input"
status G01
```

在任意工作树提案。仅可增加未分配的子任务，未绑定提案可用 revise 修改标题、验收条件、--level 和 --questions。须说明原因并保留全部已有 AC 和 Q 编号。L1 不允许有子任务。提案不占用分支或文件，不允许实施。取消用 transition G01 CANCELLED --reason withdrawn。未关闭的提案阻止发布。

用户明确批准后，从最新 dev 新建并切换到干净的任务分支，再按下例绑定。L1 在批准时提供 --writes。已获批且尚未编号可直接 create AUTO --approved。旧版提案保留绑定分支，同样要求 --approved。两条路径都记录用户批准。PROPOSED 只能进入 APPROVED 或 CANCELLED，不能进入 BLOCKED。

```text
transition G01 APPROVED --approved
assign G01 T01 --owner parser --writes src/parser.cpp
status G01
```

协调者分配准确路径，包含重命名两端。L1 直接创建时提供 --writes。用 --depends T01 指定依赖。每个工作树内同一路径仅允许一名活跃写入者，跨工作树重叠时警告。重新分配前停止原写入者。仅所有者通过 --actor 推进子任务。身份和批准由调用者声明。更新串行执行，可用 --revision 拒绝过期写入。

## 推进

提交双语规范或确认豁免后才能进入 DOCUMENTED。进入 IMPLEMENTING 前执行 prepare。独立提交完整单元。子任务初始为 PENDING 或 ASSIGNED，等待依赖验证后开始。审查失败返回 IN_PROGRESS。对照审查快照记录实际检查、验收条件、配置、结果、局限和相关日志路径。

```text
transition G01 DOCUMENTED
transition G01 IMPLEMENTING
transition G01 IN_PROGRESS --task T01 --actor parser
transition G01 IN_REVIEW --task T01 --actor parser
transition G01 VERIFIED --task T01 --actor parser --evidence "AC01 malformed fixture passed" --reviewer audit
transition G01 REVIEWING
transition G01 VERIFYING --reviewer audit
transition G01 READY --outcome "Reject truncated sprites" --evidence "AC01 Debug fixture passed"
create G01+ --inherit --level L2 --title "Fix bounds" --criteria "AC01 reject empty input"
```

全部子任务已验证或经用户明确取消，且已跟踪文件和暂存区干净后进入 REVIEWING。审查已提交的变更及路径归属。READY 保留当前目标的验收结论并释放写入权。集成前用独立修正目标处理外部审查发现或需求偏差。共享分支，按 A 到 Z 串行分配，前一个达到 READY 或取消后才继续。耗尽后停止并重新规划。仅范围内修正继承批准。需求或设计改变须重新批准并使用 --approved。新增范围另立主目标。

所有有效目标须为 READY。验证完整最终分支，包括回归检查。只有匹配的 dev 合并才能使其统一进入 DONE。DONE 后从 dev 新建分支。

## 恢复

用 resume G01 检查 HEAD、变更、归属和过期证据。调查未知修改。停止原写入者后执行 assign G01 T01 --owner replacement --writes src/parser.cpp。BLOCKED 需 --reason，解除后返回原状态。CANCELLED 需用户授权及理由。跳过取消的修正前须妥善处理遗留修改和问题。过期子任务标记 INVALIDATED 后重启。若 dev 前移，合并 dev 至任务分支，协调变更，运行 rebase G01 --reason "reviewed external changes" 并重验受影响部分。此操作更新基准，不改写 Git 历史。

集成中断后仅在合并双亲依次为基准和审查提交、树与审查结果相同时使用 finish G01。清理临时记录前保留必要历史。额外文件单独检查。
