// 校验工具：
// 1) 枚举 0x0804 语言下的输入法档案，确认南风输入法可见
// 2) 用真实 ITfThreadMgr 实例化文本服务并走 Activate/Deactivate 冒烟
#include <windows.h>
#include <msctf.h>

#include <wrl/client.h>

#include <iostream>

#include "TextService.h"

using Microsoft::WRL::ComPtr;

int wmain() {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) {
    std::cout << "CoInitializeEx failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }

  // ---- 1) 语言档案枚举 ----
  {
    ComPtr<ITfInputProcessorProfiles> pProfiles;
    hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                          IID_ITfInputProcessorProfiles, &pProfiles);
    if (FAILED(hr)) {
      std::cout << "CoCreateInstance(InputProcessorProfiles) failed: 0x" << std::hex << hr
                << std::endl;
      return 1;
    }
    ComPtr<IEnumTfLanguageProfiles> pEnum;
    hr = pProfiles->EnumLanguageProfiles(0x0804, &pEnum);
    if (FAILED(hr)) {
      std::cout << "EnumLanguageProfiles failed: 0x" << std::hex << hr << std::endl;
      return 1;
    }
    TF_LANGUAGEPROFILE lp{};
    bool found = false;
    while (pEnum->Next(1, &lp, nullptr) == S_OK) {
      if (IsEqualGUID(lp.clsid, CLSID_SouthWindInput)) {
        found = true;
        std::cout << "[1] FOUND SouthWind profile: fActive=" << lp.fActive << std::endl;
      }
    }
    if (!found) {
      std::cout << "[1] NOT FOUND: SouthWind missing from 0x0804 profiles" << std::endl;
      return 2;
    }
  }

  // ---- 2) 真实激活冒烟：ITfThreadMgr -> ITfTextInputProcessor::Activate/Deactivate ----
  {
    ComPtr<ITfThreadMgr> pThreadMgr;
    hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr,
                          &pThreadMgr);
    if (FAILED(hr)) {
      std::cout << "[2] CoCreateInstance(ThreadMgr) failed: 0x" << std::hex << hr << std::endl;
      return 3;
    }
    ComPtr<ITfTextInputProcessor> pTip;
    hr = CoCreateInstance(CLSID_SouthWindInput, nullptr, CLSCTX_INPROC_SERVER,
                          IID_ITfTextInputProcessor, &pTip);
    if (FAILED(hr)) {
      std::cout << "[2] CoCreateInstance(SouthWindInput) failed: 0x" << std::hex << hr
                << std::endl;
      return 4;
    }
    hr = pTip->Activate(pThreadMgr.Get(), 1);  // clientId=1（仅测试）
    if (FAILED(hr)) {
      std::cout << "[2] Activate failed: 0x" << std::hex << hr << std::endl;
      return 5;
    }
    std::cout << "[2] Activate OK" << std::endl;
    hr = pTip->Deactivate();
    std::cout << "[2] Deactivate: 0x" << std::hex << hr << std::endl;
  }

  CoUninitialize();
  std::cout << "ALL CHECKS PASSED" << std::endl;
  return 0;
}
