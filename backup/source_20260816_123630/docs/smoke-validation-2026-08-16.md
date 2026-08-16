# 冒烟验收记录（v0.1.0-mvp）— 2026-08-16

## 自动验证（本机已执行，全部通过）

| 项目 | 命令 | 结果 |
|------|------|------|
| 构建 | `tools\build.bat` | ninja: no work to do（已最新） |
| core 单测 | `build/core/tests/southwind_core_tests.exe` | 17/17 PASS |
| 模拟测试 | `build/tsf/tsf_sim_test.exe` | 10/10 PASS（组合/选字/编辑键/中英切换） |
| TSF 注册 | `reg query CLSID\{bbfbef2e-36bf-4a9f-992d-61cfe5e241d0}` | HKLM → `C:\Users\Administrator\Documents\SouthWindInput\build\tsf\SouthWindInput.dll`（最新构建） |
| 语言档案 | `reg query HKCU\...\CTF\TIP\{bbfbef2e-...}\LanguageProfile\0x00000804\{4738d629-...}` | Enable=0x1 |
| TSF 冒烟 | `build/tsf/tsf_check.exe` | FOUND profile + Activate OK + Deactivate 0x0 + ALL CHECKS PASSED |
| ctfmon | `Get-Process ctfmon` | 运行中（PID 18016）；无进程加载 DLL（无旧版缓存，首次使用加载最新） |

## 待用户手测（真实系统，需人工操作）

### 第一步：添加输入法
设置 → 时间和语言 → 语言和区域 → 中文(简体，中国) → 键盘 → 添加键盘 → 南风输入法
（若列表没有：重启 ctfmon 后再看；或运行 reenable.ps1——见下方缺口）

### 第二步：记事本实测（切换：Win+空格 / 任务栏输入指示器）
- [ ] 输入 `nihao` → 下划线组合串 nihao + 候选窗（你好/你/你好呀…）
- [ ] 按 `1` → 上屏「你好」
- [ ] 候选窗跟随光标、不抢焦点
- [ ] `Space` → 上屏首选；`Enter` → 拼音原文；`Esc` → 取消；`Backspace` → 删拼音末字符
- [ ] `↑/↓` 移动选中；鼠标点候选上屏
- [ ] `Shift` 单按 → 中英切换；英文模式 a-z 直通、无组合/候选
- [ ] 连续输入不串位：`nihao` 你好，然后 `woshi` 我是
- [ ] 部分消费：`nihao` 按 `2` → 上屏「你」，剩余 hao 继续组合再按 1 → 好
- [ ] 医院词：`zhuyuan` → 住院/住院患者/住院部/住院号/住院医生；`bingli` → 病历

### 第三步：兼容性 + 稳定性
- [ ] 浏览器地址栏 / VS Code / 微信 同链路
- [ ] 任务管理器杀 TIP 进程后重新输入可恢复
- [ ] 注销重登后仍可用

## 已知缺口（幽灵窗口收尾遗漏）

1. **`tools/reenable.ps1` 不存在**（M0-9 Step 1 要求创建：清 TSF 禁用标记 + 重启 ctfmon）。
   冒烟清单第 39 行引用了它。待补建：
   - 清理注册表 `HKLM\SOFTWARE\Microsoft\CTF\TIP\{CLSID}` 的禁用标记
   - 重启 ctfmon 进程

## 备注

- Set-WinUserLanguageList 在本机报 NullReferenceException（国际设置命令在无 UI 会话的已知问题），
  未能用 PowerShell 直接把 TIP 写进系统键盘列表；TF TIP 的常规入口是「设置→添加键盘」。
- 注册表 HKCU 与 HKLM 两处 CLSID 均已就位（HKLM\SOFTWARE\Classes\CLSID 指向最新 DLL）。
