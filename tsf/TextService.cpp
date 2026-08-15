#include "TextService.h"

// ============ CTextService ============

CTextService::CTextService() : m_cRef(1) {
  InterlockedIncrement(&g_cRefDll);
}

CTextService::~CTextService() {
  InterlockedDecrement(&g_cRefDll);
}

STDMETHODIMP CTextService::QueryInterface(REFIID riid, void** ppvObj) {
  if (ppvObj == nullptr) return E_POINTER;
  *ppvObj = nullptr;

  if (IsEqualIID(riid, IID_IUnknown)) {
    *ppvObj = static_cast<ITfTextInputProcessorEx*>(this);
  } else if (IsEqualIID(riid, IID_ITfTextInputProcessor)) {
    *ppvObj = static_cast<ITfTextInputProcessor*>(this);
  } else if (IsEqualIID(riid, IID_ITfTextInputProcessorEx)) {
    *ppvObj = static_cast<ITfTextInputProcessorEx*>(this);
  } else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) {
    *ppvObj = static_cast<ITfThreadMgrEventSink*>(this);
  } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
    *ppvObj = static_cast<ITfKeyEventSink*>(this);
  } else if (IsEqualIID(riid, IID_ITfEditSession)) {
    *ppvObj = static_cast<ITfEditSession*>(this);
  } else {
    return E_NOINTERFACE;
  }
  AddRef();
  return S_OK;
}

STDMETHODIMP_(ULONG) CTextService::AddRef() {
  return static_cast<ULONG>(InterlockedIncrement(&m_cRef));
}

STDMETHODIMP_(ULONG) CTextService::Release() {
  long cRef = InterlockedDecrement(&m_cRef);
  if (cRef == 0) {
    delete this;
  }
  return static_cast<ULONG>(cRef);
}

// ---- ITfTextInputProcessor ----

STDMETHODIMP CTextService::Activate(ITfThreadMgr* pThreadMgr, TfClientId tfClientId) {
  return ActivateEx(pThreadMgr, tfClientId, 0);
}

STDMETHODIMP CTextService::Deactivate() {
  if (!m_activated) return E_FAIL;

  // 解除键盘事件
  ComPtr<ITfKeystrokeMgr> pKeystrokeMgr;
  if (m_threadMgr && SUCCEEDED(m_threadMgr->QueryInterface(IID_ITfKeystrokeMgr, &pKeystrokeMgr))) {
    pKeystrokeMgr->UnadviseKeyEventSink(m_clientId);
  }
  // 解除线程管理器事件
  ComPtr<ITfSource> pSource;
  if (m_threadMgr && SUCCEEDED(m_threadMgr->QueryInterface(IID_ITfSource, &pSource))) {
    pSource->UnadviseSink(m_dwThreadMgrEventSinkCookie);
  }

  m_context.Reset();
  m_docMgr.Reset();
  m_threadMgr.Reset();
  m_clientId = 0;
  m_dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_activated = false;
  return S_OK;
}

// ---- ITfTextInputProcessorEx ----

STDMETHODIMP CTextService::ActivateEx(ITfThreadMgr* pThreadMgr, TfClientId tfClientId,
                                      DWORD dwFlags) {
  if (pThreadMgr == nullptr) return E_INVALIDARG;
  if (m_activated) return E_FAIL;

  m_threadMgr = pThreadMgr;
  m_clientId = tfClientId;

  // 线程管理器事件（焦点变化）
  ComPtr<ITfSource> pSource;
  if (SUCCEEDED(m_threadMgr->QueryInterface(IID_ITfSource, &pSource))) {
    pSource->AdviseSink(IID_ITfThreadMgrEventSink,
                        static_cast<ITfThreadMgrEventSink*>(this),
                        &m_dwThreadMgrEventSinkCookie);
  }

  // 键盘事件
  ComPtr<ITfKeystrokeMgr> pKeystrokeMgr;
  if (SUCCEEDED(m_threadMgr->QueryInterface(IID_ITfKeystrokeMgr, &pKeystrokeMgr))) {
    pKeystrokeMgr->AdviseKeyEventSink(m_clientId, static_cast<ITfKeyEventSink*>(this), FALSE);
  }

  m_activated = true;
  return S_OK;
}

// ---- ITfThreadMgrEventSink ----

STDMETHODIMP CTextService::OnInitDocumentMgr(ITfDocumentMgr* pdim) { return S_OK; }
STDMETHODIMP CTextService::OnUninitDocumentMgr(ITfDocumentMgr* pdim) { return S_OK; }

STDMETHODIMP CTextService::OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) {
  // M0-7: 捕获新焦点上下文，刷新组合状态
  m_docMgr = pdimFocus;
  if (m_docMgr) {
    m_docMgr->GetBase(&m_context);
  } else {
    m_context.Reset();
  }
  return S_OK;
}

STDMETHODIMP CTextService::OnPushContext(ITfContext* pContext) { return S_OK; }
STDMETHODIMP CTextService::OnPopContext(ITfContext* pContext) { return S_OK; }

// ---- ITfKeyEventSink ----

STDMETHODIMP CTextService::OnSetFocus(BOOL fForeground) { return S_OK; }

STDMETHODIMP CTextService::OnTestKeyDown(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                         BOOL* pfEaten) {
  // M0-7: 组合中的相关按键返回 TRUE
  *pfEaten = FALSE;
  return S_OK;
}

STDMETHODIMP CTextService::OnTestKeyUp(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                       BOOL* pfEaten) {
  *pfEaten = FALSE;
  return S_OK;
}

STDMETHODIMP CTextService::OnKeyDown(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                     BOOL* pfEaten) {
  // M0-7: 键盘状态机
  *pfEaten = FALSE;
  return S_OK;
}

STDMETHODIMP CTextService::OnKeyUp(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                   BOOL* pfEaten) {
  *pfEaten = FALSE;
  return S_OK;
}

STDMETHODIMP CTextService::OnPreservedKey(ITfContext* pContext, REFGUID rguid, BOOL* pfEaten) {
  *pfEaten = FALSE;
  return S_OK;
}

// ---- ITfEditSession ----

STDMETHODIMP CTextService::DoEditSession(TfEditCookie ec) {
  // M0-7: 组合/上屏编辑操作
  return S_OK;
}

// ============ CClassFactory ============

STDMETHODIMP CTextService::CClassFactory::QueryInterface(REFIID riid, void** ppvObj) {
  if (ppvObj == nullptr) return E_POINTER;
  *ppvObj = nullptr;
  if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
    *ppvObj = static_cast<IClassFactory*>(this);
    AddRef();
    return S_OK;
  }
  return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) CTextService::CClassFactory::AddRef() {
  return static_cast<ULONG>(InterlockedIncrement(&m_cRef));
}

STDMETHODIMP_(ULONG) CTextService::CClassFactory::Release() {
  long cRef = InterlockedDecrement(&m_cRef);
  if (cRef == 0) {
    delete this;
  }
  return static_cast<ULONG>(cRef);
}

STDMETHODIMP CTextService::CClassFactory::CreateInstance(IUnknown* pUnkOuter, REFIID riid,
                                                         void** ppvObj) {
  if (pUnkOuter != nullptr) return CLASS_E_NOAGGREGATION;
  CTextService* pService = new CTextService();
  if (pService == nullptr) return E_OUTOFMEMORY;
  HRESULT hr = pService->QueryInterface(riid, ppvObj);
  pService->Release();
  return hr;
}

STDMETHODIMP CTextService::CClassFactory::LockServer(BOOL fLock) {
  if (fLock) {
    InterlockedIncrement(&g_cLockCount);
  } else {
    InterlockedDecrement(&g_cLockCount);
  }
  return S_OK;
}
