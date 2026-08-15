// 探针：隔离 StartComposition E_INVALIDARG 的原因
#include <windows.h>
#include <msctf.h>

#include <wrl/client.h>

#include <iostream>

using Microsoft::WRL::ComPtr;

class CContextSink : public ITfContextOwnerCompositionSink {
 public:
  CContextSink() : m_cRef(1) {}
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfContextOwnerCompositionSink)) {
      *ppv = static_cast<ITfContextOwnerCompositionSink*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_cRef); }
  STDMETHODIMP_(ULONG) Release() override {
    LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }
  STDMETHODIMP OnStartComposition(ITfCompositionView* pComposition, BOOL* pfOk) override {
    *pfOk = TRUE;
    return S_OK;
  }
  STDMETHODIMP OnUpdateComposition(ITfCompositionView* pComposition, ITfRange* pRangeNew) override {
    return S_OK;
  }
  STDMETHODIMP OnEndComposition(ITfCompositionView* pComposition) override { return S_OK; }

 private:
  LONG m_cRef;
};

class CDummyCompSink : public ITfCompositionSink {
 public:
  CDummyCompSink() : m_cRef(1) {}
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfCompositionSink)) {
      *ppv = static_cast<ITfCompositionSink*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_cRef); }
  STDMETHODIMP_(ULONG) Release() override {
    LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }
  STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override {
    return S_OK;
  }

 private:
  LONG m_cRef;
};

class CProbe : public ITfEditSession {
 public:
  CProbe(ITfContext* ctx, TfClientId tid) : m_cRef(1), m_ctx(ctx), m_tid(tid) {}
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
      *ppv = static_cast<ITfEditSession*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_cRef); }
  STDMETHODIMP_(ULONG) Release() override {
    LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }
  STDMETHODIMP DoEditSession(TfEditCookie ec) override {
    // 1) GetSelection
    TF_SELECTION sel{};
    ULONG fetched = 0;
    HRESULT hrSel = m_ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched);
    std::cout << "  GetSelection hr=0x" << std::hex << hrSel << " fetched=" << std::dec << fetched
              << std::endl;
    if (hrSel == S_OK && fetched > 0 && sel.range != nullptr) {
      std::cout << "  sel.range=" << (void*)sel.range << std::endl;
    }

    // 2) GetStart
    ComPtr<ITfRange> pStart;
    HRESULT hrStart = m_ctx->GetStart(ec, &pStart);
    std::cout << "  GetStart hr=0x" << std::hex << hrStart
              << " range=" << (void*)pStart.Get() << std::endl;

    // 3) InsertTextAtSelection 空文本拿插入点 range
    ComPtr<ITfInsertAtSelection> pInsert;
    HRESULT hrInsQI = m_ctx->QueryInterface(IID_ITfInsertAtSelection, &pInsert);
    ComPtr<ITfRange> pIns;
    HRESULT hrIns = E_FAIL;
    if (SUCCEEDED(hrInsQI)) {
      hrIns = pInsert->InsertTextAtSelection(ec, 0, nullptr, 0, &pIns);
    }
    std::cout << "  QI(InsertAtSelection) hr=0x" << std::hex << hrInsQI
              << " InsertTextAtSelection hr=0x" << hrIns << " range=" << (void*)pIns.Get()
              << std::endl;

    // 4) StartComposition 变体
    ComPtr<ITfContextComposition> pComp;
    HRESULT hrQI = m_ctx->QueryInterface(IID_ITfContextComposition, &pComp);
    std::cout << "  QI(ITfContextComposition) hr=0x" << std::hex << hrQI << std::endl;

    CDummyCompSink sink;
    ComPtr<ITfComposition> pComp1, pComp2, pComp3;
    HRESULT hr1 = E_FAIL, hr2 = E_FAIL, hr3 = E_FAIL;
    ComPtr<ITfRange> pCompRange;
    if (SUCCEEDED(hrQI)) {
      if (sel.range != nullptr) {
        hr1 = pComp->StartComposition(ec, sel.range, nullptr, &pComp1);
        std::cout << "  StartComp(sel.range, sink=NULL) hr=0x" << std::hex << hr1 << std::endl;
        hr2 = pComp->StartComposition(ec, sel.range, &sink, &pComp2);
        std::cout << "  StartComp(sel.range, sink=dummy) hr=0x" << std::hex << hr2 << std::endl;
      }
      if (pStart) {
        hr3 = pComp->StartComposition(ec, pStart.Get(), &sink, &pComp3);
        std::cout << "  StartComp(GetStart, sink=dummy) hr=0x" << std::hex << hr3 << std::endl;
        if (SUCCEEDED(hr3)) {
          pComp3->GetRange(&pCompRange);
        }
      }
    }
    m_result = (SUCCEEDED(hr1) || SUCCEEDED(hr2) || SUCCEEDED(hr3)) ? 0 : 1;

    // 5) 组合写入 + 读回（验证文本操作是否可用）
    if (pCompRange) {
      HRESULT hrSet = pCompRange->SetText(ec, 0, L"nihao", 5);
      std::cout << "  SetText(composition) hr=0x" << std::hex << hrSet << std::endl;
      // 组合范围内读回
      wchar_t buf[64] = {};
      ULONG got = 0;
      HRESULT hrGet = pCompRange->GetText(ec, 0, buf, 63, &got);
      std::cout << "  GetText(composition) hr=0x" << std::hex << hrGet << " got=" << std::dec
                << got << " text=[" << std::string(buf, buf + got) << "]" << std::endl;
      HRESULT hrEnd = pComp3->EndComposition(ec);
      std::cout << "  EndComposition hr=0x" << std::hex << hrEnd << std::endl;
      // 全文读回
      ComPtr<ITfRange> pAll;
      HRESULT hrAll = m_ctx->GetStart(ec, &pAll);
      if (SUCCEEDED(hrAll)) {
        LONG cch = 0;
        pAll->ShiftEnd(ec, 0, &cch, nullptr);
        wchar_t buf2[128] = {};
        ULONG got2 = 0;
        HRESULT hrGet2 = pAll->GetText(ec, 0, buf2, 127, &got2);
        std::cout << "  GetText(full) hr=0x" << std::hex << hrGet2 << " got=" << std::dec << got2
                  << " text=[" << std::string(buf2, buf2 + got2) << "]" << std::endl;
      }
    }

    if (sel.range != nullptr) sel.range->Release();
    return S_OK;
  }
  int m_result = 1;

 private:
  LONG m_cRef;
  ITfContext* m_ctx;
  TfClientId m_tid;
};

int wmain() {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) return 1;

  ComPtr<ITfThreadMgr> pThreadMgr;
  CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr,
                   &pThreadMgr);
  TfClientId tid = 0;
  ComPtr<ITfThreadMgrEx> pThreadMgrEx;
  if (SUCCEEDED(pThreadMgr->QueryInterface(IID_ITfThreadMgrEx, &pThreadMgrEx))) {
    pThreadMgrEx->ActivateEx(&tid, 0);
  }
  std::cout << "tid=" << tid << std::endl;

  ComPtr<ITfDocumentMgr> pDocMgr;
  pThreadMgr->CreateDocumentMgr(&pDocMgr);

  CContextSink sink;
  ComPtr<ITfContext> pContext;
  TfEditCookie ecStore = 0;
  hr = pDocMgr->CreateContext(tid, 0, &sink, &pContext, &ecStore);
  std::cout << "CreateContext hr=0x" << std::hex << hr << std::endl;
  if (FAILED(hr)) return 1;

  pDocMgr->Push(pContext.Get());
  pThreadMgr->SetFocus(pDocMgr.Get());

  CProbe probe(pContext.Get(), tid);
  HRESULT hrSession = E_FAIL;
  hr = pContext->RequestEditSession(tid, &probe, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
  std::cout << "RequestEditSession hr=0x" << std::hex << hr << " sessionHr=0x" << hrSession
            << std::endl;
  std::cout << "probe result: " << (probe.m_result == 0 ? "OK" : "FAIL") << std::endl;

  CoUninitialize();
  return probe.m_result;
}
