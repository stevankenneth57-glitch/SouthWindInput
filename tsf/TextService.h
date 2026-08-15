#pragma once

#include <windows.h>
#include <msctf.h>

#include <wrl/client.h>

#include <string>
#include <vector>

#include "southwind/common.h"

using Microsoft::WRL::ComPtr;

// ---- 稳定 GUID（一经发布不可更改；语言档案/类别注册均引用它们）----
// CLSID_SouthWindInput: bbfbef2e-36bf-4a9f-992d-61cfe5e241d0
inline constexpr CLSID CLSID_SouthWindInput = {0xbbfbef2e, 0x36bf, 0x4a9f,
                                               {0x99, 0x2d, 0x61, 0xcf, 0xe5, 0xe2, 0x41, 0xd0}};
// GUID_PROFILE_SOUTHWIND: 4738d629-6f49-4eb1-80a0-5b9dec337e76
inline constexpr GUID GUID_PROFILE_SOUTHWIND = {0x4738d629, 0x6f49, 0x4eb1,
                                                {0x80, 0xa0, 0x5b, 0x9d, 0xec, 0x33, 0x7e, 0x76}};

// 南风输入法 TSF 文本服务（裸 COM + WRL，无 ATL）
class CTextService : public ITfTextInputProcessorEx,
                     public ITfThreadMgrEventSink,
                     public ITfKeyEventSink,
                     public ITfEditSession {
 public:
  CTextService();
  virtual ~CTextService();

  // ---- IUnknown ----
  STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override;
  STDMETHODIMP_(ULONG) AddRef() override;
  STDMETHODIMP_(ULONG) Release() override;

  // ---- ITfTextInputProcessor ----
  STDMETHODIMP Activate(ITfThreadMgr* pThreadMgr, TfClientId tfClientId) override;
  STDMETHODIMP Deactivate() override;

  // ---- ITfTextInputProcessorEx ----
  STDMETHODIMP ActivateEx(ITfThreadMgr* pThreadMgr, TfClientId tfClientId,
                          DWORD dwFlags) override;

  // ---- ITfThreadMgrEventSink ----
  STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr* pdim) override;
  STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr* pdim) override;
  STDMETHODIMP OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) override;
  STDMETHODIMP OnPushContext(ITfContext* pContext) override;
  STDMETHODIMP OnPopContext(ITfContext* pContext) override;

  // ---- ITfKeyEventSink ----
  STDMETHODIMP OnSetFocus(BOOL fForeground) override;
  STDMETHODIMP OnTestKeyDown(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                             BOOL* pfEaten) override;
  STDMETHODIMP OnTestKeyUp(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                           BOOL* pfEaten) override;
  STDMETHODIMP OnKeyDown(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                         BOOL* pfEaten) override;
  STDMETHODIMP OnKeyUp(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                       BOOL* pfEaten) override;
  STDMETHODIMP OnPreservedKey(ITfContext* pContext, REFGUID rguid, BOOL* pfEaten) override;

  // ---- ITfEditSession ----
  STDMETHODIMP DoEditSession(TfEditCookie ec) override;

  // ---- IClassFactory（内嵌）----
  class CClassFactory : public IClassFactory {
   public:
    CClassFactory() : m_cRef(1) {}
    virtual ~CClassFactory() = default;

    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObj) override;
    STDMETHODIMP LockServer(BOOL fLock) override;

   private:
    long m_cRef;
  };

  // 键盘/组合状态（M0-7 填充）
  bool m_chineseMode = true;      // 中/英模式
  std::string m_pinyinBuffer;     // 当前拼音缓冲（小写 a-z）
  std::vector<sw::Candidate> m_candidates;  // 当前候选列表
  int m_selectedIndex = 0;        // 当前选中候选下标

 private:
  long m_cRef;
  bool m_activated = false;

  ComPtr<ITfThreadMgr> m_threadMgr;
  ComPtr<ITfDocumentMgr> m_docMgr;   // 当前焦点文档
  ComPtr<ITfContext> m_context;      // 当前焦点上下文
  TfClientId m_clientId = 0;
  DWORD m_dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;

  HWND m_candidateWnd = nullptr;    // 候选窗（M0-8）
};

// dllmain 使用的全局量
extern HINSTANCE g_hInst;
extern long g_cRefDll;
extern long g_cLockCount;

// TSFRegister.cpp
HRESULT RegisterServer();
HRESULT UnregisterServer();
