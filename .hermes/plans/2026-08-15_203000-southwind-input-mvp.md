# 南风输入法 MVP（M0+M1）实施计划

> **For Hermes:** 按任务逐个执行（可配合 subagent-driven-development 每任务派发子代理 + 两阶段评审）。
> 前置阅读：`docs/architecture.md`（本计划是其落地）。
> 目标：**输入 nihao → 候选"你好" → 按 1 → 目标程序上屏"你好"**，且 Space/Enter/Esc/Backspace/中英切换正常。

**Goal:** 完成 Windows x64 上可注册、可选中、可输入的最小 TSF 输入法。
**Architecture:** 纯 C++ core（可单测）+ 裸 COM/WRL TSF 文本服务 DLL + Win32 自绘候选窗。
**Tech Stack:** C++17 / CMake+Ninja / MSVC 14.44 / Windows SDK 10.0.26100.0 / WRL / GoogleTest / Windows TSF。

---

## 环境事实（已实测）

- MSVC：`C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207`（cl.exe 在 Hostx64\x64）
- SDK：`C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0`（含 msctf.h、winrt\wrl\client.h）
- ATL：未安装 → 一律裸 COM + WRL，禁止引用 atlbase.h
- 构建前置：git-bash 中必须先加载 vcvars64 环境（示例见 Task M0-1）

---

## M0 工程骨架

### Task M0-1: 项目目录 + CMake 预设 + core 静态库空壳

**Files:**
- Create: `SouthWindInput/CMakeLists.txt`（顶层，add_subdirectory core tsf）
- Create: `SouthWindInput/CMakePresets.json`
- Create: `SouthWindInput/core/CMakeLists.txt`（静态库 southwind_core，C++17，/W4）
- Create: `SouthWindInput/core/include/southwind/common.h`（`namespace sw`；`struct Candidate { std::string word; std::string pinyin; int frequency; }`；`struct PinyinSyllable { std::string raw; bool ambiguous; }`）
- Create: `SouthWindInput/core/src/version.cpp`（返回版本号占位）
- Create: `SouthWindInput/.gitignore`（build/、*.log、.vs/）
- Create: `SouthWindInput/README.md`（一句话 + 构建命令）

**Step 1:** git init 并提交骨架。

**Step 2: 验证构建环境（git-bash）**
```bash
cd /c/Users/Administrator/Documents/SouthWindInput
cmd //c "\"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat\" && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build"
```
Expected: `southwind_core` 构建成功，无错误。（此环境命令后续任务通用，可封装为 `tools/build.ps1`。）

**Step 3: Commit** `chore: scaffold project with core lib`

---

### Task M0-2: PinyinParser（TDD）

**Files:**
- Create: `core/include/southwind/pinyin/PinyinParser.h`
- Create: `core/src/pinyin/syllables.inc`（标准音节表：所有合法声母+韵母组合，约 410 条；数据来自通用 pinyin 表，抄录时保留注释来源）
- Create: `core/src/pinyin/PinyinParser.cpp`
- Create: `core/tests/pinyin_parser_test.cpp`

**Step 1: 写失败测试**
```cpp
TEST(PinyinParser, SegmentsNihao) {
  sw::PinyinParser p;
  auto seg = p.Parse("nihao");
  ASSERT_EQ(seg.size(), 2u);
  EXPECT_EQ(seg[0].raw, "ni");
  EXPECT_EQ(seg[1].raw, "hao");
}
TEST(PinyinParser, SegmentsWoaibeijing) {
  sw::PinyinParser p;
  auto seg = p.Parse("woaibeijing");
  ASSERT_EQ(seg.size(), 4u);
  EXPECT_EQ(seg[0].raw, "wo"); EXPECT_EQ(seg[1].raw, "ai");
  EXPECT_EQ(seg[2].raw, "bei"); EXPECT_EQ(seg[3].raw, "jing");
}
TEST(PinyinParser, PrefersLongestSyllable) {
  sw::PinyinParser p;
  auto seg = p.Parse("jian");
  ASSERT_EQ(seg.size(), 1u);          // 整音节优先，不拆 ji+an
  EXPECT_EQ(seg[0].raw, "jian");
}
```
补充用例：空串返回空；非法字符（如 'u' 开头无合法音节）不崩溃，返回已切分前缀；边界 `a`、`z`。

**Step 2:** 跑测试，确认 FAIL（函数不存在）。
Run: `cmake --build build --target southwind_core_tests && ./build/core/tests/southwind_core_tests.exe`（先建 tests 目标见 M0-3，可先只建 Parser 测试目标，或合并到 M0-3 一起建，由执行者按顺序处理）

**Step 3: 实现**
- `PinyinParser::Parse`：贪心最长匹配 — 从位置 i 起，尝试 [i..j] 子串是否在音节表（`std::unordered_set<std::string>`），取最长合法 j；`ambiguous` 标志在"整音节存在但拆分为两个合法音节也成立"时置位（如 jian）。
- 空输入返回空 vector；非法字符直接结束切分。

**Step 4:** 跑测试，预期全 PASS。

**Step 5: Commit** `feat(core): pinyin syllable segmentation`

---

### Task M0-3: GoogleTest 目标接线

**Files:**
- Modify: `core/CMakeLists.txt`
- Create: `core/tests/CMakeLists.txt`

**Step 1:** 用 `FetchContent` 引入 googletest（版本固定 `v1.14.0`），生成 `southwind_core_tests` 可执行文件，链接 core 与 gtest_main。`find_package(GTest)` 若本机有则优先（执行者按环境选择，FetchContent 为兜底）。

**Step 2:** 构建并运行，预期 M0-2 用例全 PASS。

**Step 3: Commit** `build: wire google test target`

---

### Task M0-4: InMemoryDictionary + CandidateEngine（TDD）

**Files:**
- Create: `core/include/southwind/dictionary/Dictionary.h`
- Create: `core/include/southwind/dictionary/InMemoryDictionary.h`
- Create: `core/src/dictionary/InMemoryDictionary.cpp`
- Create: `core/src/dictionary/basic_dict.csv`（首版内容见下）
- Create: `core/include/southwind/candidate/CandidateEngine.h`
- Create: `core/src/candidate/CandidateEngine.cpp`
- Create: `core/tests/candidate_engine_test.cpp`

**Step 1: 接口**
```cpp
// Dictionary.h
namespace sw::dict {
class Dictionary {
public:
  virtual ~Dictionary() = default;
  // 返回所有 pinyin 与给定音节串完全匹配的词条（pinyin 用空格分隔，如 "ni hao"）
  virtual std::vector<WordEntry> Lookup(const std::string& syllable_seq) const = 0;
  virtual std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix) const = 0;
};
struct WordEntry { std::string word; std::string pinyin; int frequency; std::string type; };
}
```
```cpp
// CandidateEngine.h
namespace sw::candidate {
class CandidateEngine {
public:
  explicit CandidateEngine(const dict::Dictionary& dict);
  // 输入"ni hao"（已切分音节），返回候选：整串匹配优先，随后按词频降序
  std::vector<Candidate> Query(const std::string& syllable_seq, size_t limit = 10) const;
};
}
```

**Step 2: 失败测试（先写）**
```cpp
TEST(CandidateEngine, FindsExactPhrase) {
  // 预置词典含：你好(ni hao, 500), 你(ni, 800), 好(hao, 700), 拟(ni, 50)
  // Query("ni hao") → 首候选 word=="你好"
}
TEST(CandidateEngine, FallsBackToPrefixWords) {
  // Query("ni") → 按词频：你(800) 在 拟(50) 前
}
```

**Step 3: 实现**
- `InMemoryDictionary`：构造时从 `basic_dict.csv`（或编译期内嵌表）加载到 `unordered_map<string /*syllable_seq*/, vector<WordEntry>>`。
- `CandidateEngine::Query`：先查整串 `Lookup(seq)`；不足 limit 再用 `LookupPrefix(seq)` 补齐；结果按 frequency 降序。
- `basic_dict.csv` 首版至少含：
  `你好,ni hao,500,common`；`你,ni,800,common`；`好,hao,700,common`；`拟,ni,50,common`；`您好, nin hao,600,common`；`泥,ni,30,common`；`呢,ne,400,common`；`哪,na,350,common`；（执行者可补充 100~300 个高频常用词，保证任意单音节都能出候选）。

**Step 4:** 跑测试全 PASS；`Query("nihao" 非空格分隔) 处理：Query 入参统一为空格分隔音节串，tsf 层负责切分后拼装。

**Step 5: Commit** `feat(core): in-memory dictionary and candidate engine`

---

### Task M0-5: RankingEngine（TDD）

**Files:**
- Create: `core/include/southwind/ranking/RankingEngine.h`
- Create: `core/src/ranking/RankingEngine.cpp`
- Create: `core/tests/ranking_test.cpp`

**Step 1: 失败测试**：给 3 个候选（词频 100/50/10），排序后降序。
**Step 2:** 实现 `RankingEngine::Rank(std::vector<Candidate>&)`（stable_sort by frequency desc；结构预留权重字段，MVP 不启用）。
**Step 3:** 全 PASS → Commit `feat(core): frequency ranking`

---

### Task M0-6: TSF COM 骨架（空文本服务可注册）

**Files:**
- Create: `tsf/CMakeLists.txt`（DLL 目标 southwind_tsf，链接 core，`WIN32`）
- Create: `tsf/dllmain.cpp`（DllMain、DllGetClassObject、DllCanUnloadNow、DllRegisterServer/DllUnregisterServer 转发到 TSFRegister）
- Create: `tsf/TextService.h/.cpp`（`CTextService`：裸 COM 实现 IUnknown + `ITfTextInputProcessorEx` + `ITfThreadMgrEventSink`；含内嵌 `CClassFactory : IClassFactory`）
- Create: `tsf/TSFRegister.cpp`（COM 注册 + 类别 + 语言档案）
- Create: `tsf/resource.h`、`tsf/app.rc`（16×16 图标，语言档案 iconIndex 用）
- Create: `tools/register.ps1`、`tools/unregister.ps1`

**Step 1:** 定义 GUID（固定，勿变）：
```cpp
// {07EB00F2-8B9F-4A8E-9D2E-1C3F4A5B6C7D} 示例占位，执行时用 guidgen 生成正式值
static const CLSID CLSID_SouthWindInput = /* 正式 GUID */;
static const GUID GUID_PROFILE_SOUTHWIND = /* 正式 GUID */;
```
**Step 2: 注册实现**
```cpp
// DllRegisterServer:
// 1) RegCreateKeyEx HKCR\CLSID\{CLSID} → InprocServer32 = DLL 路径, ThreadingModel=Apartment
// 2) CoCreateInstance(CLSID_TF_CategoryMgr) → ITfCategoryMgr
//    RegisterCategory(CLSID, GUID_TFCAT_TIP, CLSID)
//    RegisterCategory(CLSID, GUID_TFCAT_TIPCAP_COMLESS, CLSID)
//    RegisterCategory(CLSID, GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT, CLSID)
//    RegisterCategory(CLSID, GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT, CLSID)
//    RegisterCategory(CLSID, GUID_TFCAT_TIPCAP_UIELEMENTENABLED, CLSID)
// 3) CoCreateInstance(CLSID_TF_InputProcessorProfiles) → ITfInputProcessorProfiles
//    AddLanguageProfile(CLSID, 0x0804, GUID_PROFILE_SOUTHWIND, L"南风输入法", iconIndex, iconDllPath)
// DllUnregisterServer: RemoveLanguageProfile + UnregisterCategory(逐个) + RegDeleteKey 反向清理
```
**Step 3: Activate 空实现**（先不处理键）：`Activate`/`ActivateEx` 保存 threadMgr/clientId，`Deactivate` 清理，`ITfThreadMgrEventSink` 方法全部 E_NOTIMPL 占位。注意：sink 用 `ITfSource`/`AdviseSink` 需在 Activate 中接线（本任务可先不接，M0-7 再接）。

**Step 4: 验证（管理员权限 git-bash）**
```bash
cmd //c "regsvr32 /s \"C:\...\build\tsf\southwind_tsf.dll\""
```
Expected: 返回 0；`reg query HKCR\CLSID\{GUID}` 可见 InprocServer32。
随后：设置 → 时间和语言 → 语言 → 中文 → 键盘 → 添加键盘 → 应出现"南风输入法"并可选中（选中后因无键处理，输入无变化属正常）。

**Step 5: 卸载验证** `tools/unregister.ps1`（regsvr32 /u + 校验类别/档案已清）。

**Step 6: Commit** `feat(tsf): registrable empty text service`

> 坑位提示：a) 若设置页不出现，多半是类别 GUID 名写错或 AddLanguageProfile langid 用错（必须 0x0804 简体中文）；b) 改 DLL 后必须重启 ctfmon 或注销重登才生效；c) regsvr32 需要管理员。

---

### Task M0-7: 键盘接入 + 组合字符串（无候选窗）

**Files:**
- Create: `tsf/KeyHandler.h/.cpp`（拼音缓冲 + 模式标志 + 编辑键状态机；对外暴露 `ProcessKeyDown(wParam) → KeyAction`，`KeyAction ∈ {Eat, CommitAndPass, Pass}`）
- Create: `tsf/Composition.h/.cpp`（封装 StartComposition/SetText/EndComposition/SetDisplayAttribute(GUID_ATTR_INPUT)）
- Create: `tsf/EditSession.h/.cpp`（`ITfEditSession` 回调：DoEditSession 里执行上述编辑操作）
- Modify: `TextService.cpp`

**Step 1:** Activate 中：`ITfKeystrokeMgr::AdviseKeyEventSink(this, &fForeground)`；`ITfSource` 上接 `IID_ITfThreadMgrEventSink`（OnSetFocus 保存当前 `ITfContext`）。

**Step 2: KeyHandler 状态机（按架构文档 §4 表格实现）**
- `OnKeyDown(wParam)`：
  - 英文模式：返回 Pass（a-z 直通）
  - 中文模式且非组合：a-z → 进入组合，拼音缓冲=该字符
  - 组合中：a-z 追加；1-9/0 选词；Space 上屏首选；Enter 上屏原文；Esc 取消；Backspace 删尾（空则结束组合）；其他可打印键 → CommitAndPass
- `OnKeyUp`：Shift 独立按下/释放（其间无其他键）→ 切换中/英模式

**Step 3: 编辑会话**
- 组合中每次变更：`context->RequestEditSession(clientId, editSession, TF_ES_SYNC|TF_ES_READWRITE, &hr)`
- 会话内：`StartComposition(range)` → `SetText("当前拼音串")` → 对全串 `SetProperty(GUID_PROP_ATTRIBUTE, GUID_ATTR_INPUT 的 GuidAtom)`（GuidAtom 用 `ITfCategoryMgr::RegisterGUID(GUID_ATTR_INPUT)` 获取）
- 选词/提交：`SetText(候选词)` → `EndComposition`
- 取消：EndComposition 前 `SetText("")`（或 SetText 回原文，MVP 组合前无原文则置空）

**Step 4: 验证（手动）**
- 记事本：中文模式下敲 `nihao` → 应出现带下划线组合串 "nihao"（候选窗未做，先验证组合链路）
- 按 Esc → 组合消失；按 Enter → 上屏 "nihao" 原文
- 英文模式：a-z 直接输入英文

**Step 5: Commit** `feat(tsf): key handling and composition`

---

### Task M0-8: Win32 候选窗

**Files:**
- Create: `tsf/CandidateWindow.h/.cpp`（`HWND` 自绘 popup：`WS_POPUP|WS_BORDER`，逐行绘制候选 "1.你好 2.您好…"，当前选中高亮；支持 1-9/0 选词、↑/↓ 移动、鼠标点击、Esc 关闭）
- Modify: `TextService.cpp` / `KeyHandler.cpp`（候选数据传入窗口；窗口显示/隐藏时机由 KeyHandler 状态驱动）

**Step 1:** 窗口创建：`CreateWindowEx(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE, …)`；字体 `DEFAULT_GUI_FONT`，14px。
**Step 2:** 定位：组合期间跟随插入符 — `ITfThreadMgr::GetFocus` 上下文 → `ITfContextOwnerServices`?（MVP 简化：用 `ITfRange` 的 `GetContext` → 屏幕坐标较繁琐；先用 GetCaretPos 的替代：编辑会话中 `ITfRange::GetScreenCoords` 得到锚点；若取不到则回退 `GetCursorPos` + 光标下方）。实现顺序：先 GetCursorPos 兜底跑通，再补 range 屏幕坐标。
**Step 3:** 边界钳制：窗口右/下超出虚拟屏幕时左移/上移。
**Step 4: 验证：** 记事本输入 nihao → 候选窗显示候选；按 1/↑↓/鼠标均能选中。

**Step 5: Commit** `feat(tsf): win32 candidate window`

---

### Task M0-9: 全链路集成验收（MVP 完成）

**Files:**
- Create: `docs/tsf-notes.md`（开发中积累的坑位/结论）
- Create: `tools/smoke-checklist.md`（手动冒烟清单）
- Create: `tools/reenable.ps1`（清 TSF 禁用标记 + 重启 ctfmon）

**Step 1:** 冒烟清单全过（架构文档 §10 tsf 部分逐项打勾）：
- [ ] 注册后系统可选择"南风输入法"
- [ ] 记事本：nihao → 候选"你好" → 按 1 → 上屏"你好"
- [ ] Chrome/Edge 地址栏、VS Code、微信 同链路
- [ ] Space/Enter/Esc/Backspace 行为正确
- [ ] Shift 中英切换；英文直通
- [ ] 杀掉 TIP 进程后重新输入可恢复（或 reenable.ps1 恢复）
- [ ] 延迟主观无感

**Step 2:** 提交，打 tag `v0.1.0-mvp`。

---

## 关键坑位预登记（开发中遇到即更新 docs/tsf-notes.md）

1. 改 DLL 后需重启 ctfmon / 注销重登；Debug 构建与 Release 都要验证
2. TIP 崩溃禁用：注册表 `HKLM\SOFTWARE\Microsoft\CTF\TIP\{CLSID}` 禁用标记，reenable.ps1 清理
3. `RequestEditSession` 必须用 `TF_ES_SYNC`（键盘事件场景），且会话内不得抛异常
4. 候选窗 `WS_EX_NOACTIVATE` 避免抢焦点；`WM_MOUSEACTIVATE` 返回 MA_NOACTIVATE
5. 语言档案 iconIndex 必须指向 DLL 内有效资源，否则 AddLanguageProfile 失败
6. GUID 一旦发布不再更改（语言档案/类别引用它）

## 验证命令速查

```bash
# 构建
cmd //c "\"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat\" && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build"
# 单测
./build/core/tests/southwind_core_tests.exe
# 注册/注销（管理员）
cmd //c "regsvr32 /s \"$PWD/build/tsf/southwind_tsf.dll\""
cmd //c "regsvr32 /u /s \"$PWD/build/tsf/southwind_tsf.dll\""
```

## 完成定义（Definition of Done）

- [ ] core 三模块单测全绿（Parser/Candidate/Ranking）
- [ ] TSF 服务可注册、可在系统设置中选中
- [ ] nihao → 你好 全链路跑通（记事本）
- [ ] 编辑键与中英切换行为符合架构文档 §4
- [ ] 崩溃恢复路径存在（日志 + reenable.ps1）
- [ ] 提交历史清晰，tag v0.1.0-mvp
