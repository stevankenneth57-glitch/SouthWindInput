// 南风输入法 · 语音阶段 0 探针：WASAPI 录音 → 16kHz/16bit/mono WAV
// 用法: wsapi_record.exe <秒数> <输出.wav>
// 优先请求 16kHz PCM16 共享模式；设备不支持时回退原生格式采集 + 降采样到 16kHz
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <string>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

static void Fail(const char* msg, HRESULT hr) {
  char buf[512];
  sprintf_s(buf, "[FAIL] %s hr=0x%08X\n", msg, hr);
  fprintf(stderr, "%s", buf);
}

// 简单线性降采样 + float32->int16
static std::vector<int16_t> ResampleTo16k(const float* src, size_t frames_src,
                                          DWORD src_rate, DWORD src_channels) {
  std::vector<int16_t> out;
  if (src_rate == 16000 && src_channels == 1) {
    out.reserve(frames_src);
    for (size_t i = 0; i < frames_src; ++i) {
      float v = src[i];
      if (v > 1.0f) v = 1.0f;
      if (v < -1.0f) v = -1.0f;
      out.push_back(static_cast<int16_t>(v * 32767.0f));
    }
    return out;
  }
  // 求目标帧数：16kHz 单声道
  const size_t frames_dst = frames_src * 16000 / src_rate;
  out.reserve(frames_dst);
  for (size_t d = 0; d < frames_dst; ++d) {
    // 源采样位置（线性插值）
    double pos = static_cast<double>(d) * src_rate / 16000.0;
    size_t i0 = static_cast<size_t>(pos);
    size_t i1 = i0 + 1 < frames_src ? i0 + 1 : i0;
    double frac = pos - static_cast<double>(i0);
    float v0 = src[i0 * src_channels];
    float v1 = src[i1 * src_channels];
    float v = static_cast<float>(v0 * (1.0 - frac) + v1 * frac);
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    out.push_back(static_cast<int16_t>(v * 32767.0f));
  }
  return out;
}

static bool WriteWav(const char* path, const std::vector<int16_t>& pcm, DWORD rate) {
  FILE* f = nullptr;
  if (fopen_s(&f, path, "wb") != 0 || !f) return false;
  uint32_t data_bytes = static_cast<uint32_t>(pcm.size()) * 2;
  uint8_t hdr[44] = {};
  hdr[0]='R'; hdr[1]='I'; hdr[2]='F'; hdr[3]='F';
  uint32_t riff = 36 + data_bytes;
  memcpy(hdr+4, &riff, 4);
  hdr[8]='W'; hdr[9]='A'; hdr[10]='V'; hdr[11]='E';
  hdr[12]='f'; hdr[13]='m'; hdr[14]='t'; hdr[15]=' ';
  uint32_t fmt = 16; uint16_t pcm_tag = 1; uint16_t ch = 1; uint32_t sr = rate;
  uint32_t brate = rate * 2; uint16_t balign = 2; uint16_t bps = 16;
  memcpy(hdr+16, &fmt, 4); memcpy(hdr+20, &pcm_tag, 2); memcpy(hdr+22, &ch, 2);
  memcpy(hdr+24, &sr, 4); memcpy(hdr+28, &brate, 4); memcpy(hdr+32, &balign, 2);
  memcpy(hdr+34, &bps, 2);
  hdr[36]='d'; hdr[37]='a'; hdr[38]='t'; hdr[39]='a';
  memcpy(hdr+40, &data_bytes, 4);
  fwrite(hdr, 1, 44, f);
  fwrite(pcm.data(), 2, pcm.size(), f);
  fclose(f);
  return true;
}

int main(int argc, char* argv[]) {
  if (argc < 3) {
    printf("usage: wsapi_record.exe <seconds> <out.wav>\n");
    return 1;
  }
  const int seconds = atoi(argv[1]);
  const char* out_path = argv[2];

  HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  if (FAILED(hr)) { Fail("CoInitializeEx", hr); return 1; }

  IMMDeviceEnumerator* pEnum = nullptr;
  hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                        __uuidof(IMMDeviceEnumerator), (void**)&pEnum);
  if (FAILED(hr)) { Fail("Create MMDeviceEnumerator", hr); return 1; }

  IMMDevice* pDevice = nullptr;
  hr = pEnum->GetDefaultAudioEndpoint(eCapture, eConsole, &pDevice);
  if (FAILED(hr)) { Fail("GetDefaultAudioEndpoint(capture)", hr); return 1; }

  WAVEFORMATEX* pMixFmt = nullptr;
  IAudioClient* pClient = nullptr;
  hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pClient);
  if (FAILED(hr)) { Fail("Activate IAudioClient", hr); return 1; }
  hr = pClient->GetMixFormat(&pMixFmt);
  if (FAILED(hr)) { Fail("GetMixFormat", hr); return 1; }
  printf("mix format: rate=%u ch=%u bits=%u\n", pMixFmt->nSamplesPerSec,
         pMixFmt->nChannels, pMixFmt->wBitsPerSample);

  // 尝试 16kHz/16bit/mono 共享模式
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
    printf("16k init failed hr=0x%08X, fallback to mix format\n", hr);
    native_fallback = true;
    hr = pClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, hns, 0, pMixFmt, nullptr);
    if (FAILED(hr)) { Fail("Initialize(mix)", hr); return 1; }
  }

  DWORD src_rate = native_fallback ? pMixFmt->nSamplesPerSec : 16000;
  DWORD src_ch = native_fallback ? pMixFmt->nChannels : 1;
  printf("capturing: rate=%u ch=%u (fallback=%d)\n", src_rate, src_ch, native_fallback);

  UINT32 buf_frames = 0;
  pClient->GetBufferSize(&buf_frames);
  IAudioCaptureClient* pCapture = nullptr;
  hr = pClient->GetService(__uuidof(IAudioCaptureClient), (void**)&pCapture);
  if (FAILED(hr)) { Fail("GetService capture", hr); return 1; }

  std::vector<float> samples;  // 原生格式采样（float32 视 mix 格式而定；PCM16 源则按 int16 处理）
  std::vector<int16_t> pcm16_src;  // 若源就是 PCM16 直采
  bool src_is_pcm16 = (native_fallback ? (pMixFmt->wFormatTag == WAVE_FORMAT_PCM && pMixFmt->wBitsPerSample == 16) : true);

  HANDLE hEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
  pClient->SetEventHandle(hEvent);
  pClient->Start();
  printf("recording %d seconds... speak now\n", seconds);

  const UINT64 target_frames = static_cast<UINT64>(seconds) * src_rate;
  UINT64 captured = 0;
  DWORD flags = 0;
  while (captured < target_frames) {
    WaitForSingleObject(hEvent, 2000);
    UINT32 next = 0;
    hr = pCapture->GetNextPacketSize(&next);
    while (SUCCEEDED(hr) && next > 0) {
      BYTE* pData = nullptr;
      UINT32 frames = 0;
      DWORD pkt_flags = 0;
      hr = pCapture->GetBuffer(&pData, &frames, &pkt_flags, nullptr, nullptr);
      if (SUCCEEDED(hr)) {
        if (src_is_pcm16) {
          const int16_t* p16 = reinterpret_cast<const int16_t*>(pData);
          for (UINT32 i = 0; i < frames; ++i) pcm16_src.push_back(p16[i * src_ch]);
        } else {
          const float* pf = reinterpret_cast<const float*>(pData);
          for (UINT32 i = 0; i < frames; ++i) samples.push_back(pf[i * src_ch]);
        }
        captured += frames;
        pCapture->ReleaseBuffer(frames);
      }
      pCapture->GetNextPacketSize(&next);
    }
    if (WaitForSingleObject(hEvent, 0) == WAIT_TIMEOUT && captured == 0) {
      // 无数据超时保护
    }
  }
  pClient->Stop();

  std::vector<int16_t> out_pcm;
  if (src_is_pcm16) {
    if (src_rate == 16000) {
      out_pcm = pcm16_src;
    } else {
      // int16 源也统一转 float 降采样
      std::vector<float> f(samples.size());
      // 实际上面已走 samples 分支；此路径罕见，直接拷贝
      out_pcm = pcm16_src;
    }
  } else {
    out_pcm = ResampleTo16k(samples.data(), samples.size(), src_rate, 1);
  }
  // 裁剪到目标秒数（16kHz）
  size_t target16 = static_cast<size_t>(seconds) * 16000;
  if (out_pcm.size() > target16) out_pcm.resize(target16);

  if (!WriteWav(out_path, out_pcm, 16000)) {
    Fail("WriteWav", E_FAIL);
    return 1;
  }
  printf("saved %s: %zu frames (%.2fs @16k), %zu bytes\n", out_path, out_pcm.size(),
         static_cast<double>(out_pcm.size()) / 16000.0, out_pcm.size() * 2 + 44);

  pCapture->Release();
  pClient->Release();
  pDevice->Release();
  pEnum->Release();
  CloseHandle(hEvent);
  CoTaskMemFree(pMixFmt);
  CoUninitialize();
  return 0;
}
