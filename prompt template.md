# Work Constraints

## Goal

修复`Document\Code analyze.md`中提到的问题

## Context

- `/IsatroniaFrame/Isatronia/**`
- `Document/code-style.md`
- `Document/codestyle/fix plan.md`

## Constraints

- 根据`fix plan.md`中的计划修复当前项目的代码
  - 在进行实际修改前，应当保存当前版本代码到git仓库
  - 在修改时，应当遵从`code-style.md`中的编码风格约束，除非会使项目无法运行
    - 如果在修改时被迫保留了与当前编码风格不一致的代码，将其写入`Document/codestyle/reserved.md`

## Done

- 输出修复结果到文件`/Document/codestyle/fix result.md`，以维持项目变更的可追踪性
