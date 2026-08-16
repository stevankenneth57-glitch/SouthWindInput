# 南风输入法（SouthWind Input）

Windows 系统级输入法。核心引擎（C++17）+ TSF 文本服务 + Win32 候选窗。

## 构建

```bash
tools\build.bat          # 加载 vcvars64 + CMake/Ninja 构建（Debug）
```

## 测试

```bash
build\core\tests\southwind_core_tests.exe   # 核心引擎单测（17 项）
build\tsf\tsf_check.exe                     # TSF 注册校验 + Activate 冒烟
build\tsf\tsf_sim_test.exe                  # 无 UI 集成测试（nihao→你好，11 项）
build\tsf\tsf_cw_demo.exe                   # 候选窗显示/点击自检
```

## 安装（手动）

1. `tools\register.ps1`（注册 COM/类别/语言档案，需管理员）
2. Windows 设置 → 时间和语言 → 语言和区域 → 中文 → 键盘 → 添加「南风输入法」
3. 按 `tools\smoke-checklist.md` 验证

## 文档

- 架构设计：`docs/architecture.md`
- TSF SDK 踩坑记录：`docs/tsf-notes.md`（必读，本 SDK 与旧教程差异大）
- MVP 实施计划：`.hermes/plans/`

## 里程碑状态

- [x] M0 工程骨架
- [x] M1 MVP：TSF 激活 + 拼音 + 组合 + 候选窗 + 编辑键 + 中英切换（核心链路已在模拟测试验证）
- [ ] M2 词库（SQLite/用户自学习）— 待开始
