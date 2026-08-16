// 南风输入法 · 语音「大概模型」：WASAPI 录音 N 秒 → sherpa-onnx 流式识别 → 打印文本
// 用法: voice_cmd.exe <seconds> [--model-dir=DIR] [--out=file.txt]
// 默认模型目录: C:/Users/Administrator/Documents/sherpa-onnx-runtime/models/zipformer-zh-int8
// 录音输出 16kHz 单声道 float[-1,1]，直接喂流式识别器（sherpa 内部处理特征）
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

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

static const char* kDefaultModelDir =
    "C:/Users/Administrator/Documents/sherpa-onnx-runtime/models/zipformer-zh-int8";

static void Fail(const char* msg, HRESULT hr) {
  fprintf(stderr, "[FAIL] %s hr=0x%08X\n", msg, hr);
}

// 录音：返回 16kHz 单声道 float 样本
static bool RecordSeconds(int seconds, std::vector<float>& out) {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  if (FAILED(hr)) { Fail("CoInitializeEx", hr); return false; }

  IMMDeviceEnumerator* pEnum = nullptr;
  hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                        __uuidof(IMMDeviceEnumerator), (void**)&pEnum);
  if (FAILED(hr)) { Fail("Create MMDeviceEnumerator", hr); CoUninitialize(); return false; }

  IMMDevice* pDevice = nullptr;
  hr = pEnum->GetDefaultAudioEndpoint(eCapture, eConsole, &pDevice);
  if (FAILED(hr)) { Fail("GetDefaultAudioEndpoint", hr); CoUninitialize(); return false; }

  WAVEFORMATEX* pMixFmt = nullptr;
  IAudioClient* pClient = nullptr;
  hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pClient);
  if (FAILED(hr)) { Fail("Activate IAudioClient", hr); CoUninitialize(); return false; }
  hr = pClient->GetMixFormat(&pMixFmt);
  if (FAILED(hr)) { Fail("GetMixFormat", hr); CoUninitialize(); return false; }

  WAVEFORMATEX want = {};
  want.wFormatTag = WAVE_FORMAT_PCM;
  want.nChannels = 1;
  want.nSamplesPerSec = 16000;
  want.wBitsPerSample = 16;
  want.nBlockAlign = 2;
  want.nAvgBytesPerSec = 32000;
  want.cbSize = 0;

  bool native_fallback = false;
  REFERENCE_TIME hns = static_cast<REFERENCE_TIME>(seconds) * 10000000LL;
  hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, hns, 0, &want, nullptr);
  if (FAILED(hr)) {
    native_fallback = true;
    hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, hns, 0, pMixFmt, nullptr);
    if (FAILED(hr)) { Fail("Initialize(mix)", hr); CoUninitialize(); return false; }
  }

  DWORD src_rate = native_fallback ? pMixFmt->nSamplesPerSec : 16000;
  DWORD src_ch = native_fallback ? pMixFmt->nChannels : 1;

  IAudioCaptureClient* pCapture = nullptr;
  hr = pClient->GetService(__uuidof(IAudioCaptureClient), (void**)&pCapture);
  if (FAILED(hr)) { Fail("GetService capture", hr); CoUninitialize(); return false; }

  // 原生格式采样
  std::vector<float> raw;
  std::vector<int16_t> raw16;
  bool src_is_pcm16 = native_fallback &&
                      (pMixFmt->wFormatTag == WAVE_FORMAT_PCM && pMixFmt->wBitsPerSample == 16);

  HANDLE hEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
  pClient->SetEventHandle(hEvent);
  pClient->Start();
  printf("recording %d seconds... speak now\n", seconds);

  const UINT64 target = static_cast<UINT64>(seconds) * src_rate;
  UINT64 captured = 0;
  while (captured < target) {
    WaitForSingleObject(hEvent, 3000);
    UINT32 next = 0;
    HRESULT h2 = pCapture->GetNextPacketSize(&next);
    while (SUCCEEDED(h2) && next > 0) {
      BYTE* pData = nullptr;
      UINT32 frames = 0;
      DWORD flags = 0;
      h2 = pCapture->GetBuffer(&pData, &frames, &flags, nullptr, nullptr);
      if (SUCCEEDED(h2)) {
        if (src_is_pcm16) {
          const int16_t* p16 = reinterpret_cast<const int16_t*>(pData);
          for (UINT32 i = 0; i < frames; ++i) raw16.push_back(p16[i * src_ch]);
        } else {
          const float* pf = reinterpret_cast<const float*>(pData);
          for (UINT32 i = 0; i < frames; ++i) raw.push_back(pf[i * src_ch]);
        }
        captured += frames;
        pCapture->ReleaseBuffer(frames);
      }
      pCapture->GetNextPacketSize(&next);
    }
  }
  pClient->Stop();
  printf("captured %llu frames @%uHz (ch=%u)\n",
         (unsigned long long)captured, src_rate, src_ch);

  // 转为 16kHz float
  out.clear();
  if (src_is_pcm16) {
    if (src_rate == 16000) {
      out.reserve(raw16.size());
      for (int16_t v : raw16) out.push_back(static_cast<float>(v) / 32768.0f);
    } else {
      for (int16_t v : raw16) raw.push_back(static_cast<float>(v) / 32768.0f);
      src_is_pcm16 = false;
      // 下面走降采样（raw 已填充）
    }
  }
  if (!src_is_pcm16) {
    const size_t frames_src = raw.size();
    const size_t frames_dst = frames_src * 16000 / src_rate;
    out.reserve(frames_dst);
    for (size_t d = 0; d < frames_dst; ++d) {
      double pos = static_cast<double>(d) * src_rate / 16000.0;
      size_t i0 = static_cast<size_t>(pos);
      size_t i1 = i0 + 1 < frames_src ? i0 + 1 : i0;
      double frac = pos - static_cast<double>(i0);
      float v = static_cast<float>(raw[i0] * (1.0 - frac) + raw[i1] * frac);
      if (v > 1.0f) v = 1.0f;
      if (v < -1.0f) v = -1.0f;
      out.push_back(v);
    }
  }
  size_t target16 = static_cast<size_t>(seconds) * 16000;
  if (out.size() > target16) out.resize(target16);

  pCapture->Release();
  pClient->Release();
  pDevice->Release();
  pEnum->Release();
  CloseHandle(hEvent);
  CoTaskMemFree(pMixFmt);
  CoUninitialize();
  return true;
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    printf("usage: voice_cmd.exe <seconds> [--model-dir=DIR] [--out=file.txt]\n");
    return 1;
  }
  int seconds = atoi(argv[1]);
  std::string model_dir = kDefaultModelDir;
  std::string out_path;
  for (int i = 2; i < argc; ++i) {
    std::string a = argv[i];
    if (a.rfind("--model-dir=", 0) == 0) model_dir = a.substr(12);
    else if (a.rfind("--out=", 0) == 0) out_path = a.substr(6);
  }

  // 1. 录音
  std::vector<float> samples;
  if (!RecordSeconds(seconds, samples)) {
    fprintf(stderr, "recording failed\n");
    return 1;
  }
  printf("got %zu samples (%.2fs @16k)\n", samples.size(),
         static_cast<double>(samples.size()) / 16000.0);

  // 2. 加载流式识别器
  std::string enc = model_dir + "/encoder-epoch-20-avg-1-chunk-16-left-128.int8.onnx";
  std::string dec = model_dir + "/decoder-epoch-20-avg-1-chunk-16-left-128.onnx";
  std::string joi = model_dir + "/joiner-epoch-20-avg-1-chunk-16-left-128.int8.onnx";
  std::string tok = model_dir + "/tokens.txt";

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
  config.model_config.debug = 0;
  config.decoding_method = "greedy_search";
  config.max_active_paths = 4;

  const SherpaOnnxOnlineRecognizer* rec = SherpaOnnxCreateOnlineRecognizer(&config);
  if (!rec) {
    fprintf(stderr, "failed to create recognizer (model files under %s?)\n", model_dir.c_str());
    return 1;
  }

  // 3. 喂音频 + 解码
  const SherpaOnnxOnlineStream* stream = SherpaOnnxCreateOnlineStream(rec);
  SherpaOnnxOnlineStreamAcceptWaveform(stream, 16000, samples.data(),
                                       static_cast<int32_t>(samples.size()));
  while (SherpaOnnxIsOnlineStreamReady(rec, stream)) {
    SherpaOnnxDecodeOnlineStream(rec, stream);
  }
  const SherpaOnnxOnlineRecognizerResult* r =
      SherpaOnnxGetOnlineStreamResult(rec, stream);
  const char* text = (r && r->text) ? r->text : "";

  printf("\n=== 识别结果 ===\n%s\n", text);
  if (!out_path.empty()) {
    FILE* f = nullptr;
    if (fopen_s(&f, out_path.c_str(), "wb") == 0 && f) {
      fwrite(text, 1, strlen(text), f);
      fclose(f);
      printf("(saved to %s)\n", out_path.c_str());
    }
  }

  if (r) SherpaOnnxDestroyOnlineRecognizerResult(r);
  SherpaOnnxDestroyOnlineStream(stream);
  SherpaOnnxDestroyOnlineRecognizer(rec);
  return 0;
}
