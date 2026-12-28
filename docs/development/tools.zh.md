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

## 准备集成

每个克隆显式安装钩子。本地检查仍可绕过。审查分级和翻译质量需要判断。遵循[工作流程](workflow.zh.md)，在包含当前 dev 的本地任务分支工作。提交文档后用 --level L0、L1 或 L2 准备。高于 L0 时提供 --goal G01。用 --docs 指定相关英文路径，省略时记录全部正式文档。包含所有变动的文档对。正式事实未变时提供 --reason。规范改变或同步新基准后重新准备。每个工作目录同时只有一份准备快照。

提交实施单元后运行适用测试。有目标记录时完成审查并进入 READY。在任务分支执行 verify。仅协调者可在[独立审查通过且用户明确批准](workflow.zh.md#集成与发布)后执行 integrate。命令重新检查候选版本，记录所给结果与豁免，仅在 dev 未发生变化时推进它，并切换到 dev。协调者对本次新分支须传入 --delete-topic 及准确分支名以便自动清理，既有分支省略该选项。检查生成物路径时覆盖全部合入历史。L1/L2 执行 integrate 时还须提供 --goal G01。命令不执行网络操作。

```text
prepare --level L0 --reason "Correct a README typo"
verify
integrate --target dev --verification "Checked the corrected link"
```

## 钩子验证

从根目录运行测试。提交测试使用临时仓库。钩子集成测试依赖 uv 和已经缓存的锁定包。提交失败时保留快照。如果集成在 dev 前进后中断，先检查双亲再恢复任务。不要为了清理而重复合并。

```powershell
uv run --project tools/governance --locked python -m unittest discover -s tools/governance/tests
git config --local --get core.hooksPath
```

## 本地发布

目标组准备与集成使用最后一个有效目标。明确授权[发布](workflow.zh.md)后，确保所有工作树均未检出 master。在已验证的 dev 上使用实际下一版本及结果执行以下命令。发布中断后先检查引用，再用同一标签重试。不执行推送。

```text
release --tag v1.2.3 --verification "Release checks passed"
```
