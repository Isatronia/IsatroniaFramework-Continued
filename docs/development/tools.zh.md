# 治理命令行

[English](tools.md) | 中文

从仓库根目录运行。安装 uv，使用锁定的环境。示例使用 PowerShell。

```powershell
uv sync --project tools/governance --locked
function Invoke-Governance { uv run --project tools/governance --locked python tools/governance/gov.py @args }
Invoke-Governance docs count
Invoke-Governance docs links
Invoke-Governance docs reachability
Invoke-Governance i18n write docs/architecture.md --reviewed
Invoke-Governance docs check
Invoke-Governance install-hooks
```

## 检查

count 统计当前项目 Markdown。links 和 reachability 都检查双语导航图。用 i18n check 或 docs check 一并检查长度与摘要。完成[审查](../guidelines/documentation.zh.md)后才可向 write 传入英文文件路径。需要机器输出时在命令前加 --json。检查失败返回非零退出码。

## 准备提交

遵循[工作流程](workflow.zh.md)。prepare 通过 --level 指定 L0、L1 或 L2。高于 L0 时提供 --goal G01。用 --docs 列出相关英文路径，省略时记录全部正式文档。必须包含所有变化的文档对。正式文档无变化时提供 --reason，在 Docs-Impact 行重复该理由。暂存验收过的文件并运行 verify。每个工作目录同时只有一份准备快照。基准改变后重新准备。

```text
prepare --level L0 --reason "Correct a README typo"
verify
```

每次克隆后显式安装钩子。本地钩子检查暂存区与提交信息，随后完成匹配的目标。本地检查仍可能被绕过。审查分级和翻译质量需要人或智能体判断。

## 钩子验证

从根目录运行测试。提交测试使用临时仓库。钩子集成测试依赖 uv 和已经缓存的锁定包。提交失败时保留快照。若提交成功但提交后检查失败，先检查 HEAD，再恢复任务。不要为了修复清理步骤重复已成功的提交。

```powershell
uv run --project tools/governance --locked python -m unittest discover -s tools/governance/tests
git config --local --get core.hooksPath
```
