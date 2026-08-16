// 集成模拟测试：无 UI 条件下模拟 TSF 键盘事件，验证 nihao → 你好 全链路
// 运行前提：SouthWindInput.dll 已注册（tools/register.ps1）
//
// 关键点：CreateContext 的 punk 必须是带文本存储的对象（ITextStoreACP），
// 否则组合提交后文本无处落盘（探针验证：无存储时 EndComposition 后全文为空）。
#include <windows.h>
#include <msctf.h>
#include <shlobj.h>
#include <TextStor.h>

#include <wrl/client.h>

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "TextService.h"

using Microsoft::WRL::ComPtr;

namespace {

std::string WideToUtf8(const std::wstring& w) {
  if (w.empty()) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0,
                                    nullptr, nullptr);
  if (n <= 0) return {};
  std::string s(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr,
                      nullptr);
  return s;
}

// 输出：控制台只打 ASCII，中文结果写文件（避免 GBK 控制台 + wcout 中文坏流）
std::ofstream g_results("tsf_sim_results.txt");

void Report(const std::wstring& name, bool ok) {
  std::cout << (ok ? "[PASS] " : "[FAIL] ") << WideToUtf8(name) << std::endl;
  g_results << (ok ? "[PASS] " : "[FAIL] ") << WideToUtf8(name) << std::endl;
}

void ReportText(const std::wstring& label, const std::wstring& text) {
  std::wcout << L"    (" << label << L": [" << text << L"])" << std::endl;
  g_results << "    (" << WideToUtf8(label) << ": [" << WideToUtf8(text) << "])" << std::endl;
}

// ---- 最小文本存储：ITextStoreACP + ITfContextOwnerCompositionSink ----
class CTestTextStore : public ITextStoreACP, public ITfContextOwnerCompositionSink {
 public:
  CTestTextStore() : m_cRef(1) {}

  // 测试可读状态
  std::wstring m_text;
  LONG m_selStart = 0;
  LONG m_selEnd = 0;

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown)) {
      *ppv = static_cast<ITextStoreACP*>(this);
    } else if (IsEqualIID(riid, IID_ITextStoreACP)) {
      *ppv = static_cast<ITextStoreACP*>(this);
    } else if (IsEqualIID(riid, IID_ITfContextOwnerCompositionSink)) {
      *ppv = static_cast<ITfContextOwnerCompositionSink*>(this);
    } else {
      return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_cRef); }
  STDMETHODIMP_(ULONG) Release() override {
    const LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }

  // ---- ITextStoreACP（核心实现）----
  STDMETHODIMP AdviseSink(REFIID riid, IUnknown* punk, DWORD dwMask) override {
    if (!IsEqualIID(riid, IID_ITextStoreACPSink) || punk == nullptr) return E_INVALIDARG;
    if (m_sink != nullptr) return E_UNEXPECTED;  // 仅支持一个 sink
    ITextStoreACPSink* pSink = nullptr;
    HRESULT hr = punk->QueryInterface(IID_ITextStoreACPSink, reinterpret_cast<void**>(&pSink));
    if (FAILED(hr)) return hr;
    m_sink = pSink;  // 持有 QI 的引用
    m_sinkMask = dwMask;
    return S_OK;
  }
  STDMETHODIMP UnadviseSink(IUnknown* punk) override {
    if (m_sink != nullptr) {
      m_sink->Release();
      m_sink = nullptr;
      m_sinkMask = 0;
    }
    return S_OK;
  }
  STDMETHODIMP RequestLock(DWORD dwLockFlags, HRESULT* phrResult) override {
    if (m_sink == nullptr) {
      *phrResult = E_FAIL;
      return E_FAIL;
    }
    ++m_lockCount;
    m_readOnly = (dwLockFlags & TS_LF_READWRITE) == 0;
    HRESULT hr = m_sink->OnLockGranted(dwLockFlags);  // TSF 在此回调内执行文本操作
    --m_lockCount;
    *phrResult = hr;
    return S_OK;
  }
  STDMETHODIMP GetStatus(TS_STATUS* pdcs) override {
    pdcs->dwDynamicFlags = 0;
    pdcs->dwStaticFlags = 0;  // 可读写
    return S_OK;
  }
  STDMETHODIMP QueryInsert(LONG acpTestStart, LONG acpTestEnd, ULONG cch, LONG* pacpResultStart,
                           LONG* pacpResultEnd) override {
    *pacpResultStart = acpTestStart;
    *pacpResultEnd = acpTestEnd;
    return S_OK;
  }
  STDMETHODIMP SetSelection(ULONG ulCount, const TS_SELECTION_ACP* pSelection) override {
    if (m_readOnly) return TS_E_READONLY;
    if (ulCount < 1 || pSelection == nullptr) return E_INVALIDARG;
    m_selStart = pSelection[0].acpStart;
    m_selEnd = pSelection[0].acpEnd;
    if (m_sink != nullptr && (m_sinkMask & TS_AS_SEL_CHANGE)) {
      m_sink->OnSelectionChange();
    }
    return S_OK;
  }
  STDMETHODIMP GetText(LONG acpStart, LONG acpEnd, WCHAR* pchPlain, ULONG cchPlainReq,
                       ULONG* pcchPlainRet, TS_RUNINFO* prgRunInfo, ULONG cRunInfoReq,
                       ULONG* pcRunInfoRet, LONG* pacpNext) override {
    if (acpEnd < 0 || acpEnd > static_cast<LONG>(m_text.size())) acpEnd = static_cast<LONG>(m_text.size());
    if (acpStart < 0) acpStart = 0;
    if (acpStart > static_cast<LONG>(m_text.size())) acpStart = static_cast<LONG>(m_text.size());
    ULONG n = static_cast<ULONG>(acpEnd - acpStart);
    if (n > cchPlainReq) n = cchPlainReq;
    if (pchPlain != nullptr && n > 0) {
      memcpy(pchPlain, m_text.c_str() + acpStart, n * sizeof(wchar_t));
    }
    if (pcchPlainRet != nullptr) *pcchPlainRet = n;
    if (pcRunInfoRet != nullptr) *pcRunInfoRet = 0;
    if (pacpNext != nullptr) *pacpNext = acpStart + static_cast<LONG>(n);
    return S_OK;
  }
  STDMETHODIMP SetText(DWORD dwFlags, LONG acpStart, LONG acpEnd, const WCHAR* pchText, ULONG cch,
                       TS_TEXTCHANGE* pChange) override {
    std::wstring ins(pchText, cch);
    if (m_readOnly) return TS_E_READONLY;
    if (acpStart < 0 || acpStart > static_cast<LONG>(m_text.size())) return TS_E_INVALIDPOS;
    const LONG oldEnd = (acpEnd == -1) ? static_cast<LONG>(m_text.size()) : acpEnd;
    if (oldEnd < acpStart || oldEnd > static_cast<LONG>(m_text.size())) return TS_E_INVALIDPOS;
    m_text.replace(static_cast<size_t>(acpStart), static_cast<size_t>(oldEnd - acpStart), ins);
    const LONG newEnd = acpStart + static_cast<LONG>(ins.size());
    // 模拟真实应用：文本变化后光标移到插入点末尾
    // （真实应用中这是应用收到 OnTextChange 后的自身行为）
    m_selStart = newEnd;
    m_selEnd = newEnd;
    if (pChange != nullptr) {
      pChange->acpStart = acpStart;
      pChange->acpOldEnd = oldEnd;
      pChange->acpNewEnd = newEnd;
    }
    if (m_sink != nullptr && (m_sinkMask & TS_AS_TEXT_CHANGE)) {
      TS_TEXTCHANGE chg = {acpStart, oldEnd, newEnd};
      m_sink->OnTextChange(0, &chg);
    }
    return S_OK;
  }
  STDMETHODIMP GetEndACP(LONG* pacp) override {
    *pacp = static_cast<LONG>(m_text.size());
    return S_OK;
  }
  STDMETHODIMP GetSelection(ULONG ulIndex, ULONG ulCount, TS_SELECTION_ACP* pSelection,
                            ULONG* pcFetched) override {
    if (ulIndex == TS_DEFAULT_SELECTION) ulIndex = 0;
    if (ulIndex >= 1) {
      *pcFetched = 0;
      return TS_E_NOSELECTION;
    }
    const ULONG n = ulCount > 0 ? 1 : 0;
    if (n > 0) {
      pSelection[0].acpStart = m_selStart;
      pSelection[0].acpEnd = m_selEnd;
      pSelection[0].style.ase = TS_AE_END;
      pSelection[0].style.fInterimChar = FALSE;
    }
    if (pcFetched != nullptr) *pcFetched = n;
    return n > 0 ? S_OK : E_INVALIDARG;
  }
  STDMETHODIMP GetActiveView(TsViewCookie* pvcView) override {
    *pvcView = 0;  // 哑视图 cookie
    return S_OK;
  }
  STDMETHODIMP GetWnd(TsViewCookie vcView, HWND* phwnd) override {
    // 用隐藏窗口（GetConsoleWindow 在 stdout 重定向时为 NULL，可能导致 TSF 崩溃）
    static HWND s_hidden = [] {
      return ::CreateWindowExW(0, L"STATIC", L"SouthWindTest", 0, 0, 0, 0, 0, nullptr, nullptr,
                               ::GetModuleHandleW(nullptr), nullptr);
    }();
    *phwnd = s_hidden;
    return S_OK;
  }
  STDMETHODIMP GetFormattedText(LONG acpStart, LONG acpEnd, IDataObject** ppDataObject) override {
    *ppDataObject = nullptr;
    return E_NOTIMPL;
  }
  STDMETHODIMP GetEmbedded(LONG acpPos, REFGUID rguidService, REFIID riid,
                           IUnknown** ppunk) override {
    *ppunk = nullptr;
    return E_NOTIMPL;
  }
  STDMETHODIMP QueryInsertEmbedded(const GUID* pguidService, const FORMATETC* pFormatEtc,
                                   BOOL* pfInsertable) override {
    *pfInsertable = FALSE;
    return S_OK;
  }
  STDMETHODIMP InsertEmbedded(DWORD dwFlags, LONG acpStart, LONG acpEnd, IDataObject* pDataObject,
                              TS_TEXTCHANGE* pChange) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP InsertTextAtSelection(DWORD dwFlags, const WCHAR* pchText, ULONG cch,
                                     LONG* pacpStart, LONG* pacpEnd,
                                     TS_TEXTCHANGE* pChange) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP InsertEmbeddedAtSelection(DWORD dwFlags, IDataObject* pDataObject, LONG* pacpStart,
                                         LONG* pacpEnd, TS_TEXTCHANGE* pChange) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestSupportedAttrs(DWORD dwFlags, ULONG cFilterAttrs,
                                     const TS_ATTRID* paFilterAttrs) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestAttrsAtPosition(LONG acpPos, ULONG cFilterAttrs,
                                      const TS_ATTRID* paFilterAttrs, DWORD dwFlags) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestAttrsTransitioningAtPosition(LONG acpPos, ULONG cFilterAttrs,
                                                   const TS_ATTRID* paFilterAttrs,
                                                   DWORD dwFlags) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP FindNextAttrTransition(LONG acpStart, LONG acpHalt, ULONG cFilterAttrs,
                                      const TS_ATTRID* paFilterAttrs, DWORD dwFlags, LONG* pacpNext,
                                      BOOL* pfFound, LONG* plFoundOffset) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RetrieveRequestedAttrs(ULONG ulCount, TS_ATTRVAL* paAttrVals,
                                      ULONG* pcFetched) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetACPFromPoint(TsViewCookie vcView, const POINT* ptScreen, DWORD dwFlags,
                               LONG* pacp) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetTextExt(TsViewCookie vcView, LONG acpStart, LONG acpEnd, RECT* prc,
                          BOOL* pfClipped) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetScreenExt(TsViewCookie vcView, RECT* prc) override { return E_NOTIMPL; }

  // ---- ITfContextOwnerCompositionSink ----
  STDMETHODIMP OnStartComposition(ITfCompositionView* pComposition, BOOL* pfOk) override {
    *pfOk = TRUE;
    return S_OK;
  }
  STDMETHODIMP OnUpdateComposition(ITfCompositionView* pComposition, ITfRange* pRangeNew) override {
    return S_OK;  // 真实应用在这里读取并绘制组合文本（回调无编辑 cookie）
  }
  STDMETHODIMP OnEndComposition(ITfCompositionView* pComposition) override { return S_OK; }

 private:
  LONG m_cRef;
  ITextStoreACPSink* m_sink = nullptr;
  DWORD m_sinkMask = 0;
  LONG m_lockCount = 0;
  BOOL m_readOnly = FALSE;
};

// ---- 读取当前文档文本 ----
// 注意：真实 TSF 应用的文档文本就是自己的文本存储（store.m_text），
// TSF 通过 ITextStoreACP 回调与应用交互；应用从不通过 ITfRange 读文档。
// 因此测试断言直接读 store.m_text（模拟应用的显示层）。
std::wstring StoreText(const CTestTextStore& store) {
  return store.m_text;
}

}  // namespace

int wmain() {
  // 模拟测试：不创建真实候选窗（SW_SIM_TEST=1）
  SetEnvironmentVariableW(L"SW_SIM_TEST", L"1");
  // 清理用户词频文件，保证测试确定性（不残留上次运行的自造词/词频）
  {
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf))) {
      std::wstring f = std::wstring(buf) + L"\\SouthWindInput\\user_freq.json";
      DeleteFileW(f.c_str());
    }
  }

  int failures = 0;
  const auto check = [&failures](const wchar_t* name, bool ok) {
    Report(name, ok);
    if (!ok) ++failures;
  };

  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) {
    std::cout << "CoInitializeEx failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }

  // 线程管理器 + 注册客户端获取真实 TfClientId（CreateContext 会校验）
  ComPtr<ITfThreadMgr> pThreadMgr;
  hr = CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr,
                        &pThreadMgr);
  if (FAILED(hr)) {
    std::cout << "ThreadMgr failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }
  TfClientId kTestClientId = 0;
  ComPtr<ITfThreadMgrEx> pThreadMgrEx;
  if (SUCCEEDED(pThreadMgr->QueryInterface(IID_ITfThreadMgrEx, &pThreadMgrEx))) {
    pThreadMgrEx->ActivateEx(&kTestClientId, 0);
  }
  if (kTestClientId == 0) {
    std::cout << "ActivateEx(client) failed" << std::endl;
    return 1;
  }

  ComPtr<ITfDocumentMgr> pDocMgr;
  hr = pThreadMgr->CreateDocumentMgr(&pDocMgr);
  if (FAILED(hr)) {
    std::cout << "CreateDocumentMgr failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }

  // 上下文 = 带文本存储的 punk（真实应用模式；多重继承需显式转 IUnknown）
  CTestTextStore store;
  ComPtr<ITfContext> pContext;
  TfEditCookie ecTextStore = 0;
  hr = pDocMgr->CreateContext(kTestClientId, 0,
                              static_cast<ITextStoreACP*>(&store), &pContext, &ecTextStore);
  if (FAILED(hr)) {
    std::cout << "CreateContext failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }
  pDocMgr->Push(pContext.Get());
  pThreadMgr->SetFocus(pDocMgr.Get());

  // 激活文本服务
  ComPtr<ITfTextInputProcessor> pTip;
  hr = CoCreateInstance(CLSID_SouthWindInput, nullptr, CLSCTX_INPROC_SERVER,
                        IID_ITfTextInputProcessor, &pTip);
  if (FAILED(hr)) {
    std::cout << "CreateInstance(SouthWindInput) failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }
  hr = pTip->Activate(pThreadMgr.Get(), kTestClientId);
  if (FAILED(hr)) {
    std::cout << "Activate failed: 0x" << std::hex << hr << std::endl;
    return 1;
  }

  // 捕获焦点上下文
  ComPtr<ITfThreadMgrEventSink> pEventSink;
  pTip->QueryInterface(IID_ITfThreadMgrEventSink, &pEventSink);
  pEventSink->OnSetFocus(pDocMgr.Get(), nullptr);

  ComPtr<ITfKeyEventSink> pKeySink;
  pTip->QueryInterface(IID_ITfKeyEventSink, &pKeySink);

  BOOL eaten = FALSE;
  const auto typeText = [&](const std::string& s) {
    for (char c : s) {
      eaten = FALSE;
      pKeySink->OnKeyDown(pContext.Get(), static_cast<WPARAM>(toupper(c)), 0, &eaten);
    }
  };
  const auto press = [&](UINT vk) {
    eaten = FALSE;
    pKeySink->OnKeyDown(pContext.Get(), static_cast<WPARAM>(vk), 0, &eaten);
  };
  const auto toggleEnglish = [&]() {
    BOOL e1 = FALSE, e2 = FALSE;
    pKeySink->OnKeyDown(pContext.Get(), VK_SHIFT, 0, &e1);
    pKeySink->OnKeyUp(pContext.Get(), VK_SHIFT, 0, &e2);
  };

  std::wstring text;

  // 1) nihao → 组合文本 "nihao"
  typeText("nihao");
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"1. nihao composes as 'nihao'", text == L"nihao");

  // 2) 按 1 → 上屏"你好"
  press('1');
  std::cout << "[store.m_text] '" << WideToUtf8(store.m_text) << "'" << std::endl;
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"2. press 1 -> 你好", text == L"你好");

  // 3) Space → 首选"你好"
  typeText("nihao");
  press(VK_SPACE);
  text = StoreText(store);
  check(L"3. space -> 你好", text == L"你好你好");

  // 4) Enter → 上屏拼音原文
  typeText("nihao");
  press(VK_RETURN);
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"4. enter -> raw pinyin", text == L"你好你好nihao");

  // 5) Esc → 取消组合（只清组合文本；test 4 Enter 提交的 nihao 保留在文档中）
  typeText("nihao");
  press(VK_ESCAPE);
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"5. esc cancels composition", text == L"你好你好nihao");

  // 6) Backspace ×2 → 组合文本 "nih"（接在 Enter 提交的 nihao 之后）
  typeText("nihao");
  press(VK_BACK);
  press(VK_BACK);
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"6. backspace x2 -> 'nih'", text == L"你好你好nihaonih");

  // 7) 部分消费：nihao 选「你」（index 4 = 按 5，emoji/颜文字词条插入后漂移）剩余 "hao" 继续组合
  press(VK_ESCAPE);  // 清掉残留组合
  typeText("nihao");
  press('5');
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"7. press 5 -> 你 + remaining hao", text == L"你好你好nihao你hao");

  // 8) 剩余音节选词：按 1 → "好"
  press('1');
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"8. commit remaining -> 你好", text == L"你好你好nihao你好");

  // 9) 英文模式：Shift 切换后 a-z 直通（不吃键、不组合）
  toggleEnglish();
  eaten = FALSE;
  pKeySink->OnKeyDown(pContext.Get(), static_cast<WPARAM>('H'), 0, &eaten);
  check(L"9a. english mode passes keys through", eaten == FALSE);
  text = StoreText(store);
  ReportText(L"actual", text);
  check(L"9b. english mode no composition", text == L"你好你好nihao你好");
  toggleEnglish();  // 切回中文

  // 10) 中文模式 a-z 吃键
  eaten = FALSE;
  pKeySink->OnKeyDown(pContext.Get(), static_cast<WPARAM>('N'), 0, &eaten);
  check(L"10. chinese mode eats a-z", eaten == TRUE);

  pTip->Deactivate();
  CoUninitialize();

  g_results.flush();
  std::cout << (failures == 0 ? "=== ALL SIM TESTS PASSED ===" : "=== SOME TESTS FAILED ===")
            << " (" << failures << " failures)" << std::endl;
  return failures == 0 ? 0 : 1;
}
