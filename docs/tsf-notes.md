# TSF 开发笔记（Windows SDK 10.0.26100 / Windows 11）

> 本文记录在本项目开发中踩过的坑与结论，全部经过实测验证。
> 与旧教程（MSDN 经典 TSF 文章 / 老 SDK）差异较大，务必先读本文。

## 1. SDK 版本差异（10.0.26100，TSF3）

| 项目 | 旧 SDK / 教程写法 | 本 SDK 实测 |
|------|-------------------|-------------|
| 键盘类 TIP 类别 | `GUID_TFCAT_TIP` | **`GUID_TFCAT_TIP_KEYBOARD`**（GUID_TFCAT_TIP 已不存在） |
| `ITfThreadMgrEventSink` | 7 个方法 | **只有 5 个**：OnInitDocumentMgr / OnUninitDocumentMgr / OnSetFocus / OnPushContext / OnPopContext（OnActivated、OnLayoutChange 不在此接口） |
| `ITfKeystrokeMgr::AdviseKeyEventSink` | 第三参 `BOOL* pfForeground` | 第三参是 **`BOOL fForeground` 值传递** |
| `StartComposition` 所在接口 | `ITfContext::StartComposition` | 在 **`ITfContextComposition`**（需 QI：`IID_ITfContextComposition`） |
| `StartComposition` 的 sink 参数 | 可传 NULL | **必须传非空 `ITfCompositionSink`**，传 NULL 返回 E_INVALIDARG（坑了很久） |
| `ITfCompositionSink` | 有 OnStartComposition | 只有 **`OnCompositionTerminated(TfEditCookie, ITfComposition*)`** |
| `ITfRange::SetEnd` | 常用 | **不存在**。扩展范围用 `ShiftEndToRange` 或 `ShiftEnd(cch, pcch, pHalt)` |
| `ITfRange::ShiftEnd(ec, 0)` | "0=移到文档末尾" | **实测 0 不移动**（shifted=0），需传大数或 ShiftEndToRange |
| `ITfInputProcessorProfiles::AddLanguageProfile` | 6 参数 | **8 参数**：(clsid, langid, guidProfile, pchDesc, cchDesc, pchIconFile, cchFile, uIconIndex) |
| `TF_IAS_POINT` | 存在 | **不存在**（只有 TF_IAS_NOQUERY/QUERYONLY/NO_DEFAULT_COMPOSITION） |
| 内置显示属性 `GUID_ATTR_INPUT` | 存在 | **已移除**。自定义显示属性需实现 `ITfDisplayAttributeProvider` + `ITfDisplayAttributeInfo` |
| 线型常量 | `TF_DA_LS_SOLID` | **`TF_LS_SOLID`**（TF_DA_LS_* 不存在） |
| `ITextStoreACP` | 经典版（AdviseSink 3参带 punk、GetText 带 dwFlags） | **TSF3 新版**：`GetText(LONG, LONG, WCHAR*, ULONG, ULONG*, TS_RUNINFO*, ULONG, ULONG*, LONG*)` 9 参；`GetActiveView(TsViewCookie*)`；`GetWnd(TsViewCookie, HWND*)`；`GetTextExt(TsViewCookie, ...)` 等。**必须按头文件逐个对齐** |
| `ITextStoreACPSink::OnTextChange` | 1 参 | **2 参**：`(DWORD dwFlags, const TS_TEXTCHANGE*)` |

## 2. 关键架构事实（TSF3 行为）

### 2.1 组合文本直接写入文本存储
- 组合期间每次 SetText 都会调用 store 的 `ITextStoreACP::SetText`（增量追加/替换）
- 提交（EndComposition）时 TSF 直接把组合文本写进 store
- **因此测试断言读 store.m_text 即可**；不要通过 `ITfRange::GetText` 读文档（实测读不到）

### 2.2 文本存储是必须的
- `ITfDocumentMgr::CreateContext` 的 punk 参数必须传**实现 ITextStoreACP 的对象**
- 否则组合提交后文本无处落盘（EndComposition 后全文为空）
- TSF 创建上下文后会调用 store 的 `AdviseSink(IID_ITextStoreACPSink, punk, mask=TS_AS_ALL_SINKS)`

### 2.3 锁（RequestLock）与编辑会话
- 本 SDK 下 TIP 的 `RequestEditSession(TF_ES_SYNC)` 不会触发 store 的 `RequestLock` 回调（实测 store.RequestLock 从未被调用）
- store 的 RequestLock 仍应实现（真实应用/其他路径会用），但不要依赖它做断言

### 2.4 应用侧职责
- store::SetText 成功后**应用自己更新光标**（选区）：`m_selStart = m_selEnd = newEnd`
- 不更新会导致后续组合从错误位置（如 0）插入

## 3. 注册与调试

- 改 DLL 后 regsvr32 重新注册；类别/档案变更需重启 ctfmon 或注销重登
- 当前 shell 已提权，类别写入 HKLM\SOFTWARE\Microsoft\CTF\TIP\{CLSID}\Category；语言档案在 HKCU
- 校验工具：`build/tsf/tsf_check.exe`（档案可见 + 真实 Activate/Deactivate 冒烟）
- 集成测试：`build/tsf/tsf_sim_test.exe`（无 UI 模拟键盘 → ITextStoreACP 落盘断言，11 项）
- 候选窗自检：`build/tsf/tsf_cw_demo.exe`（显示 2 秒 + 模拟点击）
- 调试日志：`%TEMP%\SouthWindInput_tsf.log`（LogDbg）

## 4. 候选窗要点

- `WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST`，`WM_MOUSEACTIVATE` 返回 `MA_NOACTIVATE`（不抢焦点）
- 模拟测试环境变量 `SW_SIM_TEST=1` 时不创建真实窗口
- MVP 定位用 `GetCursorPos` 兜底 + `MonitorFromPoint` 边界钳制；后续可改用组合 range 屏幕坐标

## 5. 已知限制（MVP 接受）

- 候选窗在焦点线程创建（TSF TIP 无独立消息循环）；若目标线程繁忙可能卡顿 → Phase 3 独立 UI 线程
- 未实现 `ITfLangBarItem`（语言栏图标）；MVP 用候选窗/系统指示器兜底
- 32 位目标程序不可用（仅 x64 构建）
- `ITfDisplayAttributeProvider::EnumDisplayAttributeInfo` 返回 E_NOTIMPL（按 GUID 直接查询可用）
