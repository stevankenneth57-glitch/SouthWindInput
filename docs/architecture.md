# 南风输入法（SouthWind Input）— 架构设计文档

> 版本：v0.1（MVP 规划期）
> 依据：《南风输入法_技术方案与开发路线.docx》
> 目标平台：Windows 10/11 x64（第一版），长期扩展 macOS / Linux

---

## 1. 设计原则

| # | 原则 | 说明 |
|---|------|------|
| P1 | 核心与系统接口解耦 | 输入引擎是纯 C++ 库，零 COM / 零 Win32 依赖，可在任意平台复用与单测 |
| P2 | 系统级输入走 TSF | 不使用键盘 Hook / WM_KEYDOWN 作为正式输入架构 |
| P3 | 低延迟优先 | 候选窗毫秒级响应；驻留内存小；核心引擎无阻塞调用 |
| P4 | 稳定可恢复 | TSF 文本服务被系统反复加载/卸载，必须能优雅重入；崩溃可自动恢复 |
| P5 | 分阶段交付 | 第一版只做 MVP 链路，AI / 语音 / 云同步等一律后置 |

---

## 2. 总体架构（三层）

```
┌───────────────────────────────────────────────────────────────┐
│  UI 层  (ui/)                                                  │
│   ├─ CandidateWindow  候选窗（Win32 原生，MVP）                 │
│   ├─ Settings         设置中心（Qt，Phase 3+）                  │
│   ├─ DictionaryManager 词库管理（Qt，Phase 3+）                 │
│   └─ SymbolPanel      符号/Emoji 面板（Phase 4）                │
├───────────────────────────────────────────────────────────────┤
│  核心引擎  (core/)  —— 纯 C++17 静态库，零系统依赖              │
│   ├─ PinyinParser    拼音切分（全拼/简拼/歧义）                  │
│   ├─ CandidateEngine 候选词组合查询                              │
│   ├─ RankingEngine   排序（词频 → 上下文 → 用户模型）            │
│   ├─ Dictionary      词库接口（内存实现 → SQLite 实现）          │
│   ├─ UserDictionary  用户词库/词频自学习（Phase 2）              │
│   ├─ SymbolEngine    特殊字符（Phase 4）                         │
│   └─ EnglishEngine   英文引擎（Phase 5）                         │
├───────────────────────────────────────────────────────────────┤
│  系统输入层  (tsf/)  —— COM in-proc DLL（裸 COM + WRL）          │
│   ├─ CTextService    文本服务主类（ITfTextInputProcessorEx）     │
│   ├─ KeyHandler      键盘状态机（缓冲/选词/编辑键/中英切换）      │
│   ├─ Composition     组合字符串管理（Start/End/属性）            │
│   ├─ EditSession     编辑会话回调（对目标程序上下文的读写）       │
│   └─ TSFRegister     DllRegisterServer / 类别 / 语言档案注册      │
└───────────────────────────────────────────────────────────────┘
                          │ TSF
                ┌─────────▼──────────┐
                │  Windows TSF / 目标程序 │
                └────────────────────┘
```

**依赖规则（强制）**：`tsf/` 依赖 `core/`；`ui/` 依赖 `core/`；`core/` 不得依赖 `tsf/`、`ui/`、任何 COM 或 Win32 头文件。`voice/`（Phase 6）通过独立接口接入，与核心解耦。

---

## 3. 关键技术决策

### D1 核心引擎：纯 C++17 静态库（core/）

- 不 `#include` msctf.h / windows.h（除非移植层），所有输入逻辑可独立单测
- 拼音状态机、候选查询、排序全部在这里
- TSF 层只做三件事：收键盘事件、调 core、把结果（组合文本/候选列表）提交给系统

### D2 文本服务：裸 COM + WRL（本机无 ATL，且 TSF 不需要 ATL）

开发环境事实（2026-08 实测）：
- VS2022 BuildTools + MSVC 14.44 ✓
- Windows SDK 10.0.26100.0 ✓（含 msctf.h / msctf.idl / ctfutb.h / WRL wrl\client.h）
- ATL ✗ 未安装 → 不用 ATL，用手写 COM + `Microsoft::WRL::ComPtr`

需要实现的 COM 接口：

| 接口 | 用途 |
|------|------|
| `ITfTextInputProcessor` / `ITfTextInputProcessorEx` | TIP 激活/停用（每线程一个实例） |
| `ITfThreadMgrEventSink` | 焦点变化、输入法上下文切换 |
| `ITfKeyEventSink` | 键盘事件（OnKeyDown / OnKeyUp） |
| `ITfEditSession` | 编辑会话回调（在目标上下文做读写） |
| `IClassFactory` + `DllGetClassObject` | COM 出口 |
| `DllRegisterServer` / `DllUnregisterServer` | 安装/卸载注册 |

MVP 不实现（后置）：`ITfLangBarItemButton`（语言栏图标）、`ITfDisplayAttributeProvider`（先复用系统全局属性 `GUID_ATTR_INPUT`）、`ITfFnReconversion`。

### D3 候选窗：Win32 原生窗口（MVP），Qt 留作设置中心

- 候选窗是"毫秒级弹出、跟随光标、长驻"的轻量组件，Win32 自绘零依赖、无消息循环冲突
- Qt 适合设置中心/词库管理这类非驻留复杂 UI（Phase 3+），与文档建议不冲突
- 候选窗要求：per-monitor DPI 感知、屏幕边界防溢出、鼠标/数字键/上下键操作

### D4 词库：接口先行，MVP 用内置小词表，Phase 2 换 SQLite

```
Dictionary (interface)
├── InMemoryDictionary  ← MVP：内置几百常用词（含 你好），CSV/代码表
└── SqliteDictionary    ← Phase 2：data/dictionary.db（id,word,pinyin,frequency,type,weight）
```

MVP 先把 TSF 全链路打通，词库规模不是目标；`Dictionary` 接口保持不变，Phase 2 无缝替换实现。

### D5 线程模型：每线程一个 TIP 实例，MVP 不做跨线程共享

- TSF 在每条激活线程上调用 `Activate` → 每线程一个 `CTextService`，拼音状态机在实例内部（天然无锁）
- 键盘事件与编辑会话都发生在焦点线程；候选窗在焦点线程创建（焦点线程必有消息循环）
- 风险登记：若目标窗口线程繁忙，候选窗可能卡顿 → Phase 3 优化项：候选窗独立 UI 线程
- MVP 不引入全局锁、不跨线程共享词频写缓存（用户词库写盘延迟到 Phase 2 统一设计）

### D6 注册与部署

```
DllRegisterServer 做三件事：
1. HKCR\CLSID\{GUID} → InprocServer32，ThreadingModel = Apartment
2. ITfCategoryMgr::RegisterCategory：
   - GUID_TFCAT_TIP（文本服务）
   - GUID_TFCAT_TIPCAP_COMLESS
   - GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT（现代应用/UWP）
   - GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT（语言栏）
   - GUID_TFCAT_TIPCAP_UIELEMENTENABLED
3. ITfInputProcessorProfiles::AddLanguageProfile(0x0804, …) → 注册"南风输入法"档案
```

安装后：Windows 设置 → 时间和语言 → 语言 → 中文 → 键盘 → 添加"南风输入法"。
卸载：`DllUnregisterServer` 反向清理（类别、档案、CLSID）。

### D7 崩溃恢复（MVP 成功标准第 10 条）

- TSF 对反复崩溃的 TIP 会写入禁用标记，导致输入法"消失"
- MVP 应对：文件日志（`%TEMP%\SouthWindInput\*.log`）+ `tools/reenable.ps1`（清理禁用标记 + 重启 ctfmon）
- 代码侧：所有 COM 方法包 try/catch 或 HRESULT 检查，编辑会话内禁止抛异常

---

## 4. 输入链路数据流（MVP：nihao → 你好）

```
用户按键 'n'
  → TSF 分发到 CTextService::OnKeyDown
  → KeyHandler：拼音缓冲 "n"
  → core::PinyinParser 切分 → [ni]（继续输入到 "nihao" → [ni, hao]）
  → core::CandidateEngine 查询 → 候选列表 [你好, 你好呀, 拟好…]
  → core::RankingEngine 按词频排序
  → RequestEditSession(TF_ES_SYNC | TF_ES_READWRITE)
      → StartComposition + 写入 "nihao" + 设置 GUID_ATTR_INPUT 下划线属性
  → CandidateWindow 显示候选（数字键/上下键/鼠标可选）
  → 用户按 '1'
  → KeyHandler 选中候选 0（"你好"）
  → 编辑会话中 ITfComposition::SetText("你好") → EndComposition
  → 目标程序（记事本/浏览器/VS Code）收到 "你好" ✓
```

编辑键行为（MVP）：

| 键 | 组合中行为 |
|----|-----------|
| `a-z` | 追加拼音，重算候选 |
| `1-9` / `0` | 选第 N 个候选；若拼音全部消费则结束组合，否则保留剩余音节继续组合 |
| `Space` | 上屏首选候选，结束组合 |
| `Enter` | 上屏拼音原文，结束组合 |
| `Esc` | 取消组合，恢复原文 |
| `Backspace` | 删除拼音末字符；缓冲为空则结束组合 |
| 其他可打印字符 | 先提交当前组合（首选），再把按键透传给程序 |
| `Shift`（独立按下并释放） | 中/英模式切换（英文模式 a-z 直通） |

---

## 5. 拼音引擎设计（core）

### 5.1 切分策略

- 内置标准拼音音节表（约 410 个合法音节：声母+韵母组合），驱动最长匹配切分
- 歧义示例：`jian` → 优先 `jian`（整音节），备选 `ji'an`；`woaibeijing` → `wo+ai+bei+jing`
- MVP 规则：贪心最长匹配；Phase 2 增加全切分候选 + 语言模型消歧
- 接口预留：全拼 / 简拼（首字母）模式位、模糊音配置位（双拼 Phase 后期）

### 5.2 候选组合

- 逐音节查词：单音节字词 + 多音节词组（先静态词表，后 SQLite）
- 组合策略 MVP：整串音节匹配词组 → 退化到"首音节词 + 剩余音节"前缀组合

### 5.3 排序（RankingEngine）

```
score = 基础词频 × w1 + 用户词频 × w2 + 上下文得分 × w3（Phase 3 加）
MVP：w1 生效，其余置 0 → 纯词频排序
```

---

## 6. 工程目录结构

```
SouthWindInput/
├── CMakeLists.txt                 # 顶层构建（core / tests / tsf 三目标）
├── CMakePresets.json              # Ninja + MSVC 预设（免 IDE）
├── docs/
│   ├── architecture.md            # 本文档
│   └── tsf-notes.md               # TSF 实现要点/坑位记录（随开发维护）
├── core/                          # 纯 C++17 静态库（零系统依赖）
│   ├── include/southwind/
│   │   ├── common.h               # Candidate / PinyinSyllable / 错误码
│   │   ├── pinyin/PinyinParser.h
│   │   ├── candidate/CandidateEngine.h
│   │   ├── dictionary/Dictionary.h       # 接口
│   │   ├── dictionary/InMemoryDictionary.h
│   │   ├── ranking/RankingEngine.h
│   │   └── (Phase2+) user/UserDictionary.h, symbol/SymbolEngine.h, english/EnglishEngine.h
│   ├── src/
│   │   ├── pinyin/PinyinParser.cpp
│   │   ├── pinyin/syllables.inc           # 标准音节表（数据）
│   │   ├── candidate/CandidateEngine.cpp
│   │   ├── dictionary/InMemoryDictionary.cpp
│   │   ├── dictionary/basic_dict.csv      # MVP 内置小词表
│   │   └── ranking/RankingEngine.cpp
│   └── tests/                     # GoogleTest（FetchContent 引入）
│       ├── pinyin_parser_test.cpp
│       ├── candidate_engine_test.cpp
│       └── ranking_test.cpp
├── tsf/                           # TSF 文本服务 DLL（链接 core）
│   ├── CMakeLists.txt
│   ├── TextService.h / .cpp       # CTextService（COM 主类，含 IClassFactory）
│   ├── KeyHandler.h / .cpp        # 键盘状态机
│   ├── Composition.h / .cpp       # 组合字符串 + 显示属性
│   ├── EditSession.h / .cpp       # ITfEditSession 实现
│   ├── CandidateWindow.h / .cpp   # Win32 候选窗（自绘）
│   ├── TSFRegister.cpp            # DllRegisterServer / 类别 / 语言档案
│   ├── resource.h / app.rc        # 图标（语言档案用）
│   └── dllmain.cpp                # DllMain + DllGetClassObject/DllCanUnloadNow
├── ui/                            # (Phase 3+) Qt 设置中心，MVP 阶段为空
├── voice/                         # (Phase 6) ASR，MVP 阶段为空
├── data/                          # 运行时数据（Phase 2: dictionary.db / user_words.db / config.json）
├── tools/
│   ├── register.ps1               # 管理员运行：regsvr32 + 校验
│   ├── unregister.ps1
│   └── reenable.ps1               # 崩溃后恢复（清禁用标记 + 重启 ctfmon）
└── .hermes/plans/                 # 实施计划（本阶段产物）
```

---

## 7. 构建方案

- 生成器：Ninja + MSVC（cl.exe），通过 CMakePresets.json 免 IDE 构建
- 环境：先执行 vcvars64.bat 再调用 cmake（git-bash 下用 `cmd //c "…vcvars64.bat && cmake …"`）
- 目标：
  - `southwind_core` — 静态库（C++17，/W4）
  - `southwind_core_tests` — GoogleTest 可执行（FetchContent 拉 gtest）
  - `southwind_tsf` — DLL（WIN32，链接 core）
- 日志：MVP 用轻量文件日志（`%TEMP%\SouthWindInput\`），Phase 2 起换 spdlog

---

## 8. 里程碑（对齐《技术方案》七阶段）

| 里程碑 | 内容 | 验收 |
|--------|------|------|
| **M0 工程骨架** | 目录/CMake/CI 命令/注册脚本 | `cmake --build` 三个目标全绿 |
| **M1 MVP 输入法** | TSF 激活 + 拼音 + 候选窗 + 选词 + 编辑键 + 中英切换 | **nihao → 候选"你好"→ 按 1 → 上屏"你好"**（记事本/浏览器/VS Code） |
| **M2 词库** | SQLite、基础词库（含医院行业词）、用户词库、词频自学习 | "zhuyuan" 优先出 住院/住院患者… |
| **M3 智能排序** | 上下文/用户历史/行业词库加权 | 双字词上下文排序改善 |
| **M4 特殊字符** | 符号/Emoji/数学/单位/箭头面板 | 面板可独立唤出并上屏 |
| **M5 英文增强** | 纠错/补全/快捷短语 | hello→hello 大小写保留、纠错 |
| **M6 语音输入** | LocalASR + CloudASR 双 Provider | 语音上屏 |
| **M7 AI 能力** | 预测/改写/语音命令 | 按方案设计，另行评审 |

**MVP（M0+M1）任务拆分** 见 `.hermes/plans/2026-08-15_203000-southwind-input-mvp.md`。

---

## 9. 风险与开放问题

| 风险/问题 | 影响 | 应对 |
|-----------|------|------|
| TSF 调试困难（系统加载，断点难打） | 定位慢 | 文件日志 + 逐步冒烟清单 + TSF 概念验证先行（M0 先注册空服务验证可选中） |
| 崩溃后被系统禁用 | 输入法"消失" | 代码健壮性 + reenable.ps1 恢复脚本 |
| 候选窗线程阻塞 | 卡顿 | MVP 接受，Phase 3 独立 UI 线程 |
| x64 进程与 32 位进程 | 32 位程序（个别老软件）无法用 | MVP 仅 x64；Phase 2 评估加 x86 构建 |
| 无 IDE（BuildTools） | 调试体验差 | 命令行构建 + VS Code + 日志；如需可装完整 VS（用户决定） |
| 中文/英文切换交互 | 用户习惯差异 | MVP 用 Shift 切换；后续做设置项 |
| 词频自学习写盘时机 | 崩溃丢词频 | Phase 2 定时/退出落盘 + 事务写 SQLite |
| 多显示器/DPI | 候选窗位置错误 | MVP 用 GetCursorPos/窗口矩形跟随 + 边界钳制；Phase 2 per-monitor DPI |
| 语言栏图标（ITfLangBarItem） | 状态可见性 | 后置；候选窗显示"中/英"状态兜底 |
| 安全/权限 | regsvr32 需管理员 | 安装脚本 UAC 提示；文档注明 |

---

## 10. 测试策略

**core（自动化，GoogleTest）**
- PinyinParser：`nihao → ni+hao`；`woaibeijing → wo+ai+bei+jing`；歧义 `jian → jian`；非法串容错
- CandidateEngine：`ni` → 你好 在列；`nihao` 精确词组；空/超长输入
- RankingEngine：词频排序正确性
- Dictionary：接口双实现一致性（MVP 内存表 vs Phase 2 SQLite）

**tsf（手动冒烟清单，工具化脚本）**
- [ ] regsvr32 注册成功，Windows 设置中可选择"南风输入法"
- [ ] 记事本：nihao → 1 → 你好
- [ ] Chrome/Edge 地址栏、VS Code、微信 同样链路
- [ ] Space / Enter / Esc / Backspace 各行为正确
- [ ] Shift 中英切换；英文直通无组合
- [ ] 任务管理器杀掉 TIP 后重新输入可恢复
- [ ] 输入延迟主观可接受（<50ms 感知）

---

## 11. 结论

本架构忠实落地《技术方案》核心思想：**C++ 负责核心、TSF 负责系统集成、SQLite 负责词库、UI/语音解耦**。
MVP 阶段的最小可信路径 = `core(PinyinParser+CandidateEngine+RankingEngine)` + `tsf(裸COM文本服务+Win32候选窗)` + 内置小词表，一次跑通 "nihao → 你好"。
