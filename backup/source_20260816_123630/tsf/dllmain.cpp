#include <windows.h>

#include "TextService.h"

HINSTANCE g_hInst = nullptr;
long g_cRefDll = 0;
long g_cLockCount = 0;

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID) {
  if (fdwReason == DLL_PROCESS_ATTACH) {
    g_hInst = hinstDLL;
    DisableThreadLibraryCalls(hinstDLL);
  }
  return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
  if (ppv == nullptr) return E_POINTER;
  if (!IsEqualCLSID(rclsid, CLSID_SouthWindInput)) return CLASS_E_CLASSNOTAVAILABLE;

  CTextService::CClassFactory* pFactory = new CTextService::CClassFactory();
  if (pFactory == nullptr) return E_OUTOFMEMORY;
  HRESULT hr = pFactory->QueryInterface(riid, ppv);
  pFactory->Release();
  return hr;
}

STDAPI DllCanUnloadNow() {
  return (g_cRefDll == 0 && g_cLockCount == 0) ? S_OK : S_FALSE;
}

STDAPI DllRegisterServer() {
  return RegisterServer();
}

STDAPI DllUnregisterServer() {
  return UnregisterServer();
}
