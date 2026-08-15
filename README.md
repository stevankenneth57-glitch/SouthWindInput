# 南风输入法（SouthWind Input）

Windows 系统级输入法。核心引擎（C++17）+ TSF 文本服务 + Win32 候选窗。

## 构建（需在 vcvars64 环境中）

```bash
cmd //c "\"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat\" && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build"
```

## 文档

- 架构设计：`docs/architecture.md`
- MVP 实施计划：`.hermes/plans/`
