# 南风输入法 · 语音转文字（STT）实施方案

> 2026-08-16 整理。前置讨论见会话「Voice Input Architecture for IME」（01:27）。
> 结论复用：**语音引擎必须独立进程（out-of-proc），TSF DLL 通过命名管道回传文本**；
> **本地引擎为主（医院隐私场景，数据不出网）**。

---

## 一、引擎选型（2026-08-16 核实）

| 方案 | 流式 | 中文精度 | 体积 | 隐私 | 成本 | 适用 |
|------|------|----------|------|------|------|------|
| **sherpa-onnx 流式 Zipformer（推荐）** | ✅ 边说边出 | 高（中文专训） | int8 三件套 ~40MB | ✅ 纯本地 | 0 | 正式方案，**首选** |
| sherpa-onnx SenseVoice | 非流式 | 很高（多语言） | ~250MB(fp32)/int8 更小 | ✅ | 0 | 离线整句，可做"说完出"模式 |
| faster-whisper（CTranslate2） | 非流式 | 高（Whisper 系） | small ~250MB | ✅ | 0 | 备选；句子级分块 |
| whisper.cpp | 非流式 | 高 | small ~250MB | ✅ | 0 | 备选；CPU 优化好 |
| 讯飞/百度/阿里云 STT | ✅ | 最高（领域定制） | - | ❌ 数据出网 | 按量计费 | 仅作基线对比/非敏感场景 |
| OpenAI Whisper API / Groq | 非流式 | 高 | - | ❌ | $0.006/分钟 / 免费限速 | 快速验证管道用 |

**结论：主方案 = sherpa-onnx 本地流式；云端只当对比基线，不进正式版。**

## 二、主方案技术细节（sherpa-onnx v1.13.5，2026-08-11 发布）

- 仓库：`github.com/k2-fsa/sherpa-onnx`（14.2k stars，周更活跃）
- 纯 C API（`sherpa-onnx.h`），无 COM 依赖，可直接链入 C++17 工程
- 自带全套后处理零件：**silero-vad**（VAD）、**hotwords**（热词表）、**KenLM n-gram rescoring**、**标点模型**、**RNNoise 降噪**——识别率提升不用另找库

### 推荐模型（HuggingFace `k2-fsa/` 下，全部免费下载）

1. **流式中文（正式方案）**：`sherpa-onnx-streaming-zipformer-multi-zh-hans-2023-12-12`
   - 文件：`encoder/decoder/joiner` 三个 `.int8.onnx`（chunk-16-left-128）
   - 特点：chunk 流式、CPU 实时率远低于 0.1、int8 体积小
   - 更轻选项：`sherpa-onnx-streaming-zipformer-ctc-multi-zh-hans-int8-2023-12-13`（单文件 CTC）
2. **离线高精度（说完出）**：`sherpa-onnx-paraformer-zh-2023-09-14` 或
   `sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17`（多语言，中文口语强）
3. VAD：`silero-vad.onnx`（sherpa-onnx 仓库自带示例）

### 集成架构（复用 01:27 讨论结论）

```
麦克风(WASAPI 16kHz 单声道 16bit PCM)
   → voice_engine.exe（独立进程：采集 + VAD + streaming ASR）
   → 命名管道 CreateNamedPipe / localhost HTTP
   → SouthWindInput.dll（TSF）
       ├─ 热键进入语音模式（KeyHandler 状态机加"语音模式"状态）
       ├─ partial 结果 → 复用现有候选窗（边说边出）
       └─ 最终文本 → 复用 CommitSelected 上屏链路
```

约束（已在 01:27 确认，勿违背）：
- ❌ 语音引擎绝不跑在 TSF in-proc DLL 里（多进程各加载一份 → 麦克风独占冲突 + 内存爆炸 + 崩溃拖垮宿主）
- ✅ TSF DLL 只做：拦截热键 / 发开始-停止控制 / 收文本走现有提交链路
- ✅ 语音进程可链接 core/ 静态库，直接复用 PinyinParser + CandidateEngine（两段式）

## 三、识别率提升（按收益排序，已在 01:27 详述）

1. **热词表**：医院行业词库（dict-gen 已有）→ sherpa-onnx hotwords 接口，立竿见影
2. **两段式解码**：ASR 出拼音串 → 南风引擎按（基础频率+用户词频）选字——差异化武器
3. **n-best 进候选窗**：top-5 塞现有候选窗，数字键选；置信度低时不直接上屏
4. **VAD + 断句**：silero-vad 切静音；停顿 500-800ms 自动断句提交
5. **ITN 后处理**：二零二四年 → 2024；三点五毫克 → 3.5mg（规则模块，低成本）
6. **纠错闭环**：用户选 n-best 替代 → 写回 user_freq.json（现有机制）

## 四、分阶段实施路线

| 阶段 | 内容 | 验收 |
|------|------|------|
| **0** | 独立 exe + WASAPI 采集 16kHz/16bit 单声道，存 WAV 可播放 | 录出声、能回放 |
| **1** | push-to-talk 单句识别：按键说话、松键出字（非流式 paraformer 起步最快） | 整条管道通：采集→ASR→管道→TSF→上屏 |
| **2** | 换流式 Zipformer + VAD 自动断句 + 热词表 | 边说边出；领域词不再错 |
| **3** | n-best 候选窗 + 两段式拼音重排 + ITN + 纠错闭环 | 首候选率提升可量化 |
| **4** | 降噪（RNNoise）、多场景配置、置信度提示 | 噪音环境对比测试 |

**度量**：建 200-500 句黄金测试集（通用口语/医院术语/药品名/数字日期/中英混排），WAV+期望文本，算 CER。每次加模块跑一遍，用数据说话。

## 五、立即开工的第一步（阶段 0 探针）

1. 下载流式模型（HF）或先下 paraformer 离线模型
2. 用 sherpa-onnx 官方示例（C API，`sherpa-onnx/c-api-examples/`）编译一个最小 exe：
   `./voice-probe input.wav` → 打印识别文本
3. 确认 16kHz WAV 能出字 → 再接 WASAPI 采集
4. 热键进语音模式 + 管道回传 TSF → 上屏

⚠️ Windows 注意：麦克风权限要放开（设置→隐私→麦克风）；WASAPI 固定 16kHz 单声道 16-bit，别让默认 48kHz 转换丢精度。

## 六、关键资源

- sherpa-onnx 仓库：https://github.com/k2-fsa/sherpa-onnx（README 有各语言示例 + 模型下载索引）
- 流式中文模型：https://huggingface.co/k2-fsa/sherpa-onnx-streaming-zipformer-multi-zh-hans-2023-12-12
- C API 示例：`sherpa-onnx/c-api-examples/online-decode-files.cc`（流式读文件）/ `offline-decode-files.cc`
- 中文文档：sherpa-onnx 仓库 docs/ 有中文说明（模型推荐表）
