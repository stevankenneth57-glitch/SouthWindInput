#include <windows.h>
#include <msctf.h>

#include <wrl/client.h>

#include <string>

#include "TextService.h"

using Microsoft::WRL::ComPtr;

namespace {

std::wstring GuidToString(const GUID& g) {
  wchar_t buf[64];
  swprintf_s(buf, L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g.Data1, g.Data2,
             g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5],
             g.Data4[6], g.Data4[7]);
  return buf;
}

// TSF 类别注册表（文本服务 + 能力标记）
// 注意：本 SDK 中键盘类文本服务类别为 GUID_TFCAT_TIP_KEYBOARD（旧版 SDK 名为 GUID_TFCAT_TIP）
const GUID* const kTipCategories[] = {
    &GUID_TFCAT_TIP_KEYBOARD,
    &GUID_TFCAT_TIPCAP_COMLESS,
    &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
    &GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
    &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
};
constexpr int kTipCategoryCount = static_cast<int>(sizeof(kTipCategories) / sizeof(kTipCategories[0]));

HRESULT RegisterComServer() {
  wchar_t szDllPath[MAX_PATH];
  if (!GetModuleFileNameW(g_hInst, szDllPath, MAX_PATH)) return E_FAIL;

  const std::wstring subkey = L"CLSID\\" + GuidToString(CLSID_SouthWindInput);

  HKEY hkClsid = nullptr;
  LSTATUS st = RegCreateKeyExW(HKEY_CLASSES_ROOT, subkey.c_str(), 0, nullptr, 0, KEY_WRITE,
                               nullptr, &hkClsid, nullptr);
  if (st != ERROR_SUCCESS) return HRESULT_FROM_WIN32(st);
  const wchar_t* desc = L"南风输入法 (SouthWind Input)";
  RegSetValueExW(hkClsid, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(desc),
                 static_cast<DWORD>((wcslen(desc) + 1) * sizeof(wchar_t)));
  RegCloseKey(hkClsid);

  const std::wstring inproc = subkey + L"\\InprocServer32";
  HKEY hkInproc = nullptr;
  st = RegCreateKeyExW(HKEY_CLASSES_ROOT, inproc.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr,
                       &hkInproc, nullptr);
  if (st != ERROR_SUCCESS) return HRESULT_FROM_WIN32(st);
  RegSetValueExW(hkInproc, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(szDllPath),
                 static_cast<DWORD>((wcslen(szDllPath) + 1) * sizeof(wchar_t)));
  const wchar_t* model = L"Apartment";
  RegSetValueExW(hkInproc, L"ThreadingModel", 0, REG_SZ,
                 reinterpret_cast<const BYTE*>(model),
                 static_cast<DWORD>((wcslen(model) + 1) * sizeof(wchar_t)));
  RegCloseKey(hkInproc);
  return S_OK;
}

HRESULT UnregisterComServer() {
  const std::wstring subkey = L"CLSID\\" + GuidToString(CLSID_SouthWindInput);
  RegDeleteTreeW(HKEY_CLASSES_ROOT, subkey.c_str());
  return S_OK;
}

HRESULT RegisterCategories() {
  ComPtr<ITfCategoryMgr> pCategoryMgr;
  HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                IID_ITfCategoryMgr, &pCategoryMgr);
  if (FAILED(hr)) return hr;
  for (int i = 0; i < kTipCategoryCount; ++i) {
    hr = pCategoryMgr->RegisterCategory(CLSID_SouthWindInput, *kTipCategories[i],
                                        CLSID_SouthWindInput);
    if (FAILED(hr)) return hr;
  }
  return S_OK;
}

HRESULT UnregisterCategories() {
  ComPtr<ITfCategoryMgr> pCategoryMgr;
  HRESULT hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                IID_ITfCategoryMgr, &pCategoryMgr);
  if (FAILED(hr)) return hr;
  for (int i = 0; i < kTipCategoryCount; ++i) {
    pCategoryMgr->UnregisterCategory(CLSID_SouthWindInput, *kTipCategories[i],
                                     CLSID_SouthWindInput);
  }
  return S_OK;
}

HRESULT RegisterProfile() {
  wchar_t szDllPath[MAX_PATH];
  if (!GetModuleFileNameW(g_hInst, szDllPath, MAX_PATH)) return E_FAIL;

  ComPtr<ITfInputProcessorProfiles> pProfiles;
  HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                IID_ITfInputProcessorProfiles, &pProfiles);
  if (FAILED(hr)) return hr;

  // langid 0x0804 = 简体中文；uIconIndex 0 指向 DLL 内 IDI_SOUTHWIND
  const wchar_t* desc = L"南风输入法";
  hr = pProfiles->AddLanguageProfile(CLSID_SouthWindInput, 0x0804, GUID_PROFILE_SOUTHWIND, desc,
                                     static_cast<ULONG>(wcslen(desc)), szDllPath,
                                     static_cast<ULONG>(wcslen(szDllPath)), 0);
  if (FAILED(hr)) return hr;

  // 启用该档案（使设置/语言栏可见）
  pProfiles->EnableLanguageProfile(CLSID_SouthWindInput, 0x0804, GUID_PROFILE_SOUTHWIND, TRUE);
  return S_OK;
}

HRESULT UnregisterProfile() {
  ComPtr<ITfInputProcessorProfiles> pProfiles;
  HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                IID_ITfInputProcessorProfiles, &pProfiles);
  if (FAILED(hr)) return hr;
  pProfiles->RemoveLanguageProfile(CLSID_SouthWindInput, 0x0804, GUID_PROFILE_SOUTHWIND);
  return S_OK;
}

}  // namespace

HRESULT RegisterServer() {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return hr;

  hr = RegisterComServer();
  if (FAILED(hr)) goto done;
  hr = RegisterCategories();
  if (FAILED(hr)) goto done;
  hr = RegisterProfile();

done:
  CoUninitialize();
  return hr;
}

HRESULT UnregisterServer() {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return hr;

  UnregisterProfile();
  UnregisterCategories();
  UnregisterComServer();

  CoUninitialize();
  return S_OK;
}
