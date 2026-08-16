// 南风输入法 · 语音 push-to-talk：按住 F1 录音，松开 F1 自动识别
// 结果：控制台打印 + 自动复制到剪贴板（Ctrl+V 即用）
// 启动即预加载模型（~2s），F1 按下开始拾音、松开停止并识别
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>

#include "sherpa-onnx/c-api/c-api.h"
#include "settings_util.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "user32.lib")

static const char* kModelDir =
    "C:/Users/Administrator/Documents/sherpa-onnx-runtime/models/zipformer-zh-int8";
static const int kHotKeyId = 1;

// 可配置热键映射（settings.json voice_hotkey → VK 码）
struct HotkeyMap {
  const char* name;
  UINT vk;
};
static const HotkeyMap kHotkeyMap[] = {
    {"F8", VK_F8},           {"F9", VK_F9},         {"Insert", VK_INSERT},
    {"Scroll Lock", VK_SCROLL}, {"F1", VK_F1},      {"Pause", VK_PAUSE},
};

static UINT g_hotKey = VK_F8;  // 从配置加载

static void LoadHotkeyFromSettings() {
  const std::string name = sw_settings::LoadVoiceHotkey();
  for (const auto& m : kHotkeyMap) {
    if (name == m.name) {
      g_hotKey = m.vk;
      return;
    }
  }
  g_hotKey = VK_F8;  // 未知值回退默认
}

static const char* HotkeyName() {
  for (const auto& m : kHotkeyMap) {
    if (m.vk == g_hotKey) return m.name;
  }
  return "F8";
}

static const SherpaOnnxOnlineRecognizer* g_rec = nullptr;
static volatile bool g_recording = false;

// ---- 录音（循环采集直到 should_stop() 返回 true）----
static bool CaptureUntilStop(std::vector<float>& out16k,
                             bool (*should_stop)(void)) {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] CoInitializeEx\n"); return false; }

  IMMDeviceEnumerator* pEnum = nullptr;
  hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                        __uuidof(IMMDeviceEnumerator), (void**)&pEnum);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] MMDeviceEnumerator\n"); CoUninitialize(); return false; }

  IMMDevice* pDevice = nullptr;
  hr = pEnum->GetDefaultAudioEndpoint(eCapture, eConsole, &pDevice);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] GetDefaultAudioEndpoint (麦克风不可用?)\n"); CoUninitialize(); return false; }

  WAVEFORMATEX* pMixFmt = nullptr;
  IAudioClient* pClient = nullptr;
  hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pClient);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] Activate IAudioClient\n"); CoUninitialize(); return false; }
  hr = pClient->GetMixFormat(&pMixFmt);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] GetMixFormat\n"); CoUninitialize(); return false; }

  WAVEFORMATEX want = {};
  want.wFormatTag = WAVE_FORMAT_PCM;
  want.nChannels = 1;
  want.nSamplesPerSec = 16000;
  want.wBitsPerSample = 16;
  want.nBlockAlign = 2;
  want.nAvgBytesPerSec = 32000;
  want.cbSize = 0;

  bool native_fallback = false;
  hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 10000000LL, 0, &want, nullptr);
  if (FAILED(hr)) {
    native_fallback = true;
    hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 10000000LL, 0, pMixFmt, nullptr);
    if (FAILED(hr)) { fprintf(stderr, "[FAIL] Initialize\n"); CoUninitialize(); return false; }
  }
  DWORD src_rate = native_fallback ? pMixFmt->nSamplesPerSec : 16000;
  DWORD src_ch = native_fallback ? pMixFmt->nChannels : 1;

  IAudioCaptureClient* pCapture = nullptr;
  hr = pClient->GetService(__uuidof(IAudioCaptureClient), (void**)&pCapture);
  if (FAILED(hr)) { fprintf(stderr, "[FAIL] GetService\n"); CoUninitialize(); return false; }

  std::vector<float> raw;
  HANDLE hEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
  pClient->SetEventHandle(hEvent);
  pClient->Start();

  while (!should_stop()) {
    WaitForSingleObject(hEvent, 200);
    UINT32 next = 0;
    HRESULT h2 = pCapture->GetNextPacketSize(&next);
    while (SUCCEEDED(h2) && next > 0) {
      BYTE* pData = nullptr;
      UINT32 frames = 0;
      DWORD flags = 0;
      h2 = pCapture->GetBuffer(&pData, &frames, &flags, nullptr, nullptr);
      if (SUCCEEDED(h2)) {
        const float* pf = reinterpret_cast<const float*>(pData);
        for (UINT32 i = 0; i < frames; ++i) raw.push_back(pf[i * src_ch]);
        pCapture->ReleaseBuffer(frames);
      }
      pCapture->GetNextPacketSize(&next);
    }
  }
  pClient->Stop();

  // 降采样到 16kHz
  const size_t frames_src = raw.size();
  const size_t frames_dst = frames_src * 16000 / src_rate;
  out16k.clear();
  out16k.reserve(frames_dst);
  for (size_t d = 0; d < frames_dst; ++d) {
    double pos = static_cast<double>(d) * src_rate / 16000.0;
    size_t i0 = static_cast<size_t>(pos);
    size_t i1 = i0 + 1 < frames_src ? i0 + 1 : i0;
    double frac = pos - static_cast<double>(i0);
    float v = static_cast<float>(raw[i0] * (1.0 - frac) + raw[i1] * frac);
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    out16k.push_back(v);
  }

  pCapture->Release();
  pClient->Release();
  pDevice->Release();
  pEnum->Release();
  CloseHandle(hEvent);
  CoTaskMemFree(pMixFmt);
  CoUninitialize();
  return true;
}

// ---- 识别（喂全量音频 → 解码 → 文本）----
static std::string Recognize(const std::vector<float>& samples) {
  const SherpaOnnxOnlineStream* stream = SherpaOnnxCreateOnlineStream(g_rec);
  if (!stream) return "";
  SherpaOnnxOnlineStreamAcceptWaveform(stream, 16000, samples.data(),
                                       static_cast<int32_t>(samples.size()));
  while (SherpaOnnxIsOnlineStreamReady(g_rec, stream)) {
    SherpaOnnxDecodeOnlineStream(g_rec, stream);
  }
  const SherpaOnnxOnlineRecognizerResult* r =
      SherpaOnnxGetOnlineStreamResult(g_rec, stream);
  std::string text = (r && r->text) ? r->text : "";
  if (r) SherpaOnnxDestroyOnlineRecognizerResult(r);
  SherpaOnnxDestroyOnlineStream(stream);
  return text;
}

// ---- 剪贴板（UTF-16）----
static void CopyToClipboard(const std::string& utf8) {
  int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
  if (wlen <= 1) return;
  if (!OpenClipboard(nullptr)) return;
  EmptyClipboard();
  HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, wlen * 2);
  if (h) {
    wchar_t* dst = static_cast<wchar_t*>(GlobalLock(h));
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, dst, wlen);
    GlobalUnlock(h);
    SetClipboardData(CF_UNICODETEXT, h);
  }
  CloseClipboard();
}

// ---- 热键是否仍按住 ----
static bool HotkeyHeld() {
  return (GetAsyncKeyState(g_hotKey) & 0x8000) != 0;
}
static bool HotkeyReleasedStop() {
  return !HotkeyHeld();
}

// ---- 录音线程 ----
static DWORD WINAPI RecordThreadProc(LPVOID) {
  g_recording = true;
  printf(">>> 录音中… 松开 %s 结束\n", HotkeyName());
  fflush(stdout);
  std::vector<float> samples;
  if (!CaptureUntilStop(samples, HotkeyReleasedStop)) {
    fprintf(stderr, "录音失败\n");
    g_recording = false;
    return 1;
  }
  g_recording = false;
  double secs = static_cast<double>(samples.size()) / 16000.0;
  printf(">>> 录音结束 (%.2fs)，识别中…\n", secs);
  fflush(stdout);
  std::string text = Recognize(samples);
  if (text.empty()) {
    printf("(未识别到语音)\n");
  } else {
    printf("\n=== 识别结果 ===\n%s\n\n(已复制到剪贴板，Ctrl+V 粘贴)\n", text.c_str());
    CopyToClipboard(text);
  }
  fflush(stdout);
  return 0;
}

int main() {
  LoadHotkeyFromSettings();
  printf("南风输入法 · 语音输入（按住 %s 说话，松开出字）\n", HotkeyName());
  printf("热键配置: %s（状态条 ⚙ 可改）\n", sw_settings::GetPath().c_str());
  printf("模型目录: %s\n", kModelDir);
  printf("加载模型中…\n");
  fflush(stdout);

  std::string enc = std::string(kModelDir) + "/encoder-epoch-20-avg-1-chunk-16-left-128.int8.onnx";
  std::string dec = std::string(kModelDir) + "/decoder-epoch-20-avg-1-chunk-16-left-128.onnx";
  std::string joi = std::string(kModelDir) + "/joiner-epoch-20-avg-1-chunk-16-left-128.int8.onnx";
  std::string tok = std::string(kModelDir) + "/tokens.txt";

  SherpaOnnxOnlineRecognizerConfig config;
  memset(&config, 0, sizeof(config));
  config.feat_config.sample_rate = 16000;
  config.feat_config.feature_dim = 80;
  config.model_config.tokens = tok.c_str();
  config.model_config.transducer.encoder = enc.c_str();
  config.model_config.transducer.decoder = dec.c_str();
  config.model_config.transducer.joiner = joi.c_str();
  config.model_config.num_threads = 2;
  config.model_config.provider = "cpu";
  config.decoding_method = "greedy_search";
  config.max_active_paths = 4;
  g_rec = SherpaOnnxCreateOnlineRecognizer(&config);
  if (!g_rec) {
    fprintf(stderr, "模型加载失败（检查 %s）\n", kModelDir);
    return 1;
  }
  printf("模型就绪。按住 %s 说话，松开自动识别（Ctrl+C 退出）\n\n", HotkeyName());
  fflush(stdout);

  if (!RegisterHotKey(nullptr, kHotKeyId, MOD_NOREPEAT, g_hotKey)) {
    fprintf(stderr, "%s 热键注册失败（可能被占用）\n", HotkeyName());
    return 1;
  }

  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0)) {
    if (msg.message == WM_HOTKEY && msg.wParam == kHotKeyId) {
      if (!g_recording) {
        HANDLE h = CreateThread(nullptr, 0, RecordThreadProc, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
      }
    } else {
      TranslateMessage(&msg);
      DispatchMessageA(&msg);
    }
  }
  return 0;
}
