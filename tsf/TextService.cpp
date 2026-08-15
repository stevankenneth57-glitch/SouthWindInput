#include "TextService.h"

#include <cctype>
#include <cwchar>

namespace {

// UTF-8 → UTF-16（候选词/拼音缓冲均为 UTF-8 字节）
std::wstring Utf8ToWide(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return {};
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
  return w;
}

// 简易调试日志（MVP 用；Phase 2 换 spdlog）
void LogDbg(const char* fmt, ...) {
  char path[MAX_PATH];
  if (!GetTempPathA(MAX_PATH, path)) return;
  strcat_s(path, "SouthWindInput_tsf.log");
  FILE* f = nullptr;
  if (fopen_s(&f, path, "a") != 0 || f == nullptr) return;
  va_list args;
  va_start(args, fmt);
  vfprintf(f, fmt, args);
  va_end(args);
  fprintf(f, "\n");
  fclose(f);
}

}  // namespace

// ============ CTextService ============

namespace {

// 组合 sink：StartComposition 要求非空（本 SDK 传 NULL 返回 E_INVALIDARG）
// 应用主动终止组合时收到回调，通知服务清理状态
class CSouthWindCompSink : public ITfCompositionSink {
 public:
  explicit CSouthWindCompSink(CTextService* svc) : m_cRef(1), m_svc(svc) {}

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
    const LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }
  STDMETHODIMP OnCompositionTerminated(TfEditCookie ecWrite,
                                       ITfComposition* pComposition) override {
    if (m_svc != nullptr) {
      m_svc->OnCompositionTerminatedNotify();
    }
    return S_OK;
  }

 private:
  LONG m_cRef;
  CTextService* m_svc;
};

}  // namespace

CTextService::CTextService() : m_cRef(1) {
  InterlockedIncrement(&g_cRefDll);
  m_compSink = new CSouthWindCompSink(this);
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
  } else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider)) {
    *ppvObj = static_cast<ITfDisplayAttributeProvider*>(this);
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

  // 结束残留组合（尽力而为）
  if (m_composition && m_context) {
    m_editAction = EditAction::Cancel;
    HRESULT hrSession = S_OK;
    m_context->RequestEditSession(m_clientId, this, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    m_editAction = EditAction::None;
    m_composition.Reset();
  }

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
  m_parsed.clear();
  m_bShiftPressed = false;
  m_bShiftAlone = false;
  HideCandidateWindow();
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
  // 焦点切换时结束当前组合（尽力而为；上下文可能被应用锁住导致失败，可接受）
  if (m_composition && m_context) {
    m_editAction = EditAction::Cancel;
    HRESULT hrSession = S_OK;
    m_context->RequestEditSession(m_clientId, this, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
    m_editAction = EditAction::None;
    m_composition.Reset();
  }

  m_docMgr = pdimFocus;
  m_context.Reset();
  if (m_docMgr) {
    m_docMgr->GetBase(&m_context);
  }
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_parsed.clear();
  HideCandidateWindow();
  return S_OK;
}

STDMETHODIMP CTextService::OnPushContext(ITfContext* pContext) { return S_OK; }
STDMETHODIMP CTextService::OnPopContext(ITfContext* pContext) { return S_OK; }

// ---- ITfKeyEventSink ----

STDMETHODIMP CTextService::OnSetFocus(BOOL fForeground) { return S_OK; }

STDMETHODIMP CTextService::OnTestKeyDown(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                         BOOL* pfEaten) {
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
  *pfEaten = FALSE;
  if (!m_activated) return S_OK;

  const UINT key = static_cast<UINT>(wParam);

  // Shift 状态跟踪（独立按下并释放 = 中/英切换）
  if (key == VK_SHIFT) {
    m_bShiftPressed = true;
    m_bShiftAlone = true;
    return S_OK;
  }
  if (m_bShiftPressed) {
    m_bShiftAlone = false;
  }

  // 英文模式：全部直通
  if (!m_chineseMode) {
    return S_OK;
  }

  // 使用 sink 提供的上下文（优先于焦点捕获）
  if (pContext != nullptr) {
    m_context = pContext;
  }
  EnsureDict();

  const bool composing = !m_pinyinBuffer.empty();

  // ---- 未组合：a-z 启动组合 ----
  if (!composing) {
    if (key >= 'A' && key <= 'Z') {
      *pfEaten = TRUE;
      m_pinyinBuffer.assign(1, static_cast<char>(key - 'A' + 'a'));
      RefreshCandidates();
      UpdateComposition();
      ShowCandidateWindow();
      return S_OK;
    }
    return S_OK;
  }

  // ---- 组合中 ----
  if (key >= 'A' && key <= 'Z') {
    *pfEaten = TRUE;
    m_pinyinBuffer.push_back(static_cast<char>(key - 'A' + 'a'));
    RefreshCandidates();
    UpdateComposition();
    ShowCandidateWindow();
    return S_OK;
  }

  if (key >= '0' && key <= '9') {
    *pfEaten = TRUE;
    const int index = (key == '0') ? 9 : static_cast<int>(key - '1');
    CommitSelected(index);
    return S_OK;
  }

  switch (key) {
    case VK_SPACE:
      *pfEaten = TRUE;
      CommitSelected(0);  // 上屏首选
      return S_OK;
    case VK_RETURN:
      *pfEaten = TRUE;
      CommitRawPinyin();  // 上屏拼音原文
      return S_OK;
    case VK_ESCAPE:
      *pfEaten = TRUE;
      CancelComposition();
      return S_OK;
    case VK_UP:
    case VK_DOWN: {
      *pfEaten = TRUE;
      if (m_candidates.empty()) {
        return S_OK;
      }
      const int delta = (key == VK_UP) ? -1 : 1;
      m_selectedIndex += delta;
      if (m_selectedIndex < 0) m_selectedIndex = static_cast<int>(m_candidates.size()) - 1;
      if (m_selectedIndex >= static_cast<int>(m_candidates.size())) m_selectedIndex = 0;
      ShowCandidateWindow();
      return S_OK;
    }
    case VK_BACK:
      *pfEaten = TRUE;
      m_pinyinBuffer.pop_back();
      if (m_pinyinBuffer.empty()) {
        CancelComposition();
      } else {
        RefreshCandidates();
        UpdateComposition();
        ShowCandidateWindow();
      }
      return S_OK;
    default:
      // 其他可打印键：先提交首选候选，再透传给应用
      CommitSelected(0);
      return S_OK;  // *pfEaten 保持 FALSE
  }
}

STDMETHODIMP CTextService::OnKeyUp(ITfContext* pContext, WPARAM wParam, LPARAM lParam,
                                   BOOL* pfEaten) {
  *pfEaten = FALSE;
  const UINT key = static_cast<UINT>(wParam);
  if (key == VK_SHIFT && m_bShiftPressed) {
    if (m_bShiftAlone) {
      m_chineseMode = !m_chineseMode;
    }
    m_bShiftPressed = false;
    m_bShiftAlone = false;
  }
  return S_OK;
}

STDMETHODIMP CTextService::OnPreservedKey(ITfContext* pContext, REFGUID rguid, BOOL* pfEaten) {
  *pfEaten = FALSE;
  return S_OK;
}

// ---- ITfEditSession ----

STDMETHODIMP CTextService::DoEditSession(TfEditCookie ec) {
  if (m_context == nullptr) {
    m_editAction = EditAction::None;
    return E_UNEXPECTED;
  }

  switch (m_editAction) {
    case EditAction::UpdateComposition: {
      // 组合不存在则先启动；已存在则覆盖其文本
      ComPtr<ITfRange> pRange;
      if (m_composition) {
        m_composition->GetRange(&pRange);
      } else {
        TF_SELECTION sel{};
        ULONG cFetched = 0;
        HRESULT hrSel = m_context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &cFetched);
        LogDbg("UpdateComposition: GetSelection hr=0x%08X fetched=%u", hrSel, cFetched);
        if (SUCCEEDED(hrSel) && cFetched > 0 && sel.range != nullptr) {
          HRESULT hr = StartNewComposition(ec, sel.range);
          if (SUCCEEDED(hr)) {
            m_composition->GetRange(&pRange);
          }
          sel.range->Release();
        }
        if (!pRange) {
          ComPtr<ITfRange> pStart;
          if (SUCCEEDED(m_context->GetStart(ec, &pStart))) {
            if (SUCCEEDED(StartNewComposition(ec, pStart.Get()))) {
              m_composition->GetRange(&pRange);
            }
          }
        }
      }
      if (pRange) {
        HRESULT hrSet = pRange->SetText(ec, 0, m_editText.c_str(),
                                        static_cast<LONG>(m_editText.size()));
        LogDbg("UpdateComposition: SetText(len=%zu) hr=0x%08X", m_editText.size(), hrSet);
        if (SUCCEEDED(hrSet)) {
          SetDisplayAttribute(ec, pRange.Get());
        }
      } else {
        LogDbg("UpdateComposition: no range (composition failed)");
      }
      break;
    }

    case EditAction::CommitSelected: {
      ComPtr<ITfRange> pRange;
      if (m_composition) {
        m_composition->GetRange(&pRange);
      }
      if (pRange) {
        if (!m_editText.empty()) {
          pRange->SetText(ec, 0, m_editText.c_str(), static_cast<LONG>(m_editText.size()));
        }
        m_composition->EndComposition(ec);
        m_composition.Reset();
      }
      // 剩余拼音：在插入点启动新组合继续输入
      if (!m_editRemaining.empty()) {
        TF_SELECTION sel{};
        ULONG cFetched = 0;
        if (SUCCEEDED(m_context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &cFetched)) &&
            cFetched > 0 && sel.range != nullptr) {
          if (SUCCEEDED(StartNewComposition(ec, sel.range))) {
            ComPtr<ITfRange> pCompRange;
            if (m_composition) {
              m_composition->GetRange(&pCompRange);
            }
            if (pCompRange) {
              pCompRange->SetText(ec, 0, m_editRemaining.c_str(),
                                  static_cast<LONG>(m_editRemaining.size()));
              SetDisplayAttribute(ec, pCompRange.Get());
            }
          }
          sel.range->Release();
        }
      }
      break;
    }

    case EditAction::Cancel: {
      ComPtr<ITfRange> pRange;
      if (m_composition) {
        m_composition->GetRange(&pRange);
      }
      if (pRange) {
        HRESULT hrClear = pRange->SetText(ec, 0, L"", 0);
        LogDbg("Cancel: clear composition text hr=0x%08X", hrClear);
      } else {
        LogDbg("Cancel: no composition range");
      }
      if (m_composition) {
        HRESULT hrEnd = m_composition->EndComposition(ec);
        LogDbg("Cancel: EndComposition hr=0x%08X", hrEnd);
        m_composition.Reset();
      }
      break;
    }

    default:
      break;
  }

  m_editAction = EditAction::None;
  return S_OK;
}

// ---- ITfDisplayAttributeProvider ----

namespace {

// 组合串下划线属性描述
class CDisplayAttributeInfo : public ITfDisplayAttributeInfo {
 public:
  CDisplayAttributeInfo() : m_cRef(1) {}

  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (ppv == nullptr) return E_POINTER;
    *ppv = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfDisplayAttributeInfo)) {
      *ppv = static_cast<ITfDisplayAttributeInfo*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_cRef); }
  STDMETHODIMP_(ULONG) Release() override {
    const LONG c = InterlockedDecrement(&m_cRef);
    if (c == 0) delete this;
    return static_cast<ULONG>(c);
  }

  STDMETHODIMP GetGUID(GUID* pguid) override {
    if (pguid == nullptr) return E_POINTER;
    *pguid = GUID_SW_ATTR_COMPOSITION;
    return S_OK;
  }
  STDMETHODIMP GetDescription(BSTR* pbstrDesc) override {
    if (pbstrDesc == nullptr) return E_POINTER;
    *pbstrDesc = SysAllocString(L"SouthWind composition underline");
    return *pbstrDesc != nullptr ? S_OK : E_OUTOFMEMORY;
  }
  STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* pda) override {
    if (pda == nullptr) return E_POINTER;
    pda->crText.type = TF_CT_NONE;
    pda->crBk.type = TF_CT_NONE;
    pda->lsStyle = TF_LS_SOLID;  // 实线下划线
    pda->fBoldLine = TRUE;
    pda->crLine.type = TF_CT_NONE;
    pda->bAttr = TF_ATTR_INPUT;
    return S_OK;
  }
  STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE* pda) override { return E_NOTIMPL; }
  STDMETHODIMP Reset() override { return S_OK; }

 private:
  LONG m_cRef;
};

}  // namespace

STDMETHODIMP CTextService::GetDisplayAttributeInfo(REFGUID rguid,
                                                   ITfDisplayAttributeInfo** ppInfo) {
  if (ppInfo == nullptr) return E_POINTER;
  *ppInfo = nullptr;
  if (IsEqualGUID(rguid, GUID_SW_ATTR_COMPOSITION)) {
    *ppInfo = new CDisplayAttributeInfo();
    return *ppInfo != nullptr ? S_OK : E_OUTOFMEMORY;
  }
  return E_INVALIDARG;
}

STDMETHODIMP CTextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
  if (ppEnum == nullptr) return E_POINTER;
  *ppEnum = nullptr;
  return E_NOTIMPL;  // MVP 不枚举；按 GUID 直接查询已够用
}

// ---- 内部方法 ----

void CTextService::EnsureDict() {
  if (m_dict) return;
  const std::string path = FindDictPath();
  if (path.empty()) return;  // 词库缺失时不崩溃，只是无候选
  auto entries = sw::dict::InMemoryDictionary::LoadFromCsv(path);
  m_dict = std::make_unique<sw::dict::InMemoryDictionary>(std::move(entries));
  m_candidatesEngine = std::make_unique<sw::candidate::CandidateEngine>(*m_dict);
}

std::string CTextService::FindDictPath() {
  wchar_t szDllPath[MAX_PATH];
  if (!GetModuleFileNameW(g_hInst, szDllPath, MAX_PATH)) return {};

  wchar_t dir[MAX_PATH];
  wcscpy_s(dir, szDllPath);
  wchar_t* slash = wcsrchr(dir, L'\\');
  if (slash != nullptr) *slash = L'\0';

  const auto exists = [](const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
  };

  // 1) DLL 同目录（构建时 POST_BUILD 复制 / 生产安装包）
  const std::wstring p1 = std::wstring(dir) + L"\\basic_dict.csv";
  if (exists(p1)) {
    char buf[MAX_PATH];
    if (WideCharToMultiByte(CP_UTF8, 0, p1.c_str(), -1, buf, MAX_PATH, nullptr, nullptr) > 0) {
      return buf;
    }
  }
  // 2) 开发目录回退：build/tsf/../../core/src/dictionary/
  const std::wstring p2 = std::wstring(dir) + L"\\..\\..\\core\\src\\dictionary\\basic_dict.csv";
  if (exists(p2)) {
    char buf[MAX_PATH];
    if (WideCharToMultiByte(CP_UTF8, 0, p2.c_str(), -1, buf, MAX_PATH, nullptr, nullptr) > 0) {
      return buf;
    }
  }
  return {};
}

void CTextService::RefreshCandidates() {
  if (!m_candidatesEngine) return;
  m_parsed = m_parser.Parse(m_pinyinBuffer);

  std::string seq;
  for (size_t i = 0; i < m_parsed.size(); ++i) {
    if (i > 0) seq += ' ';
    seq += m_parsed[i].raw;
  }
  if (seq.empty()) {
    m_candidates.clear();
    m_selectedIndex = 0;
    return;
  }
  m_candidates = m_candidatesEngine->Query(seq, 10);
  m_selectedIndex = 0;
}

void CTextService::RequestEditSession() {
  if (!m_context) {
    LogDbg("RequestEditSession: no context");
    return;
  }
  HRESULT hrSession = E_FAIL;
  HRESULT hr = m_context->RequestEditSession(m_clientId, this, TF_ES_SYNC | TF_ES_READWRITE,
                                             &hrSession);
  LogDbg("RequestEditSession(action=%d) -> hr=0x%08X sessionHr=0x%08X", (int)m_editAction, hr,
         hrSession);
}

void CTextService::UpdateComposition() {
  if (m_pinyinBuffer.empty()) return;
  m_editAction = EditAction::UpdateComposition;
  m_editText = Utf8ToWide(m_pinyinBuffer);
  m_editRemaining.clear();
  RequestEditSession();
}

void CTextService::CommitSelected(int index) {
  if (m_candidates.empty()) {
    CommitRawPinyin();
    return;
  }
  if (index < 0 || index >= static_cast<int>(m_candidates.size())) {
    index = 0;
  }
  const sw::Candidate& cand = m_candidates[static_cast<size_t>(index)];

  // 候选词消费部分音节时，剩余音节继续组合
  const int consumed = CountSyllables(cand.pinyin);
  std::string remaining;
  if (consumed < static_cast<int>(m_parsed.size())) {
    for (size_t i = static_cast<size_t>(consumed); i < m_parsed.size(); ++i) {
      if (!remaining.empty()) remaining += ' ';
      remaining += m_parsed[i].raw;
    }
  }

  m_editAction = EditAction::CommitSelected;
  m_editText = Utf8ToWide(cand.word);
  m_editRemaining = Utf8ToWide(remaining);
  RequestEditSession();

  if (!remaining.empty()) {
    m_pinyinBuffer.clear();
    for (char ch : remaining) {
      if (ch != ' ') m_pinyinBuffer.push_back(ch);
    }
    RefreshCandidates();
    UpdateComposition();
  } else {
    m_pinyinBuffer.clear();
    m_candidates.clear();
    m_parsed.clear();
  }
  HideCandidateWindow();
}

void CTextService::CommitRawPinyin() {
  m_editAction = EditAction::CommitSelected;  // 复用：SetText(拼音原文) + EndComposition
  m_editText = Utf8ToWide(m_pinyinBuffer);
  m_editRemaining.clear();
  RequestEditSession();
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_parsed.clear();
  HideCandidateWindow();
}

void CTextService::CancelComposition() {
  if (m_composition) {
    m_editAction = EditAction::Cancel;
    RequestEditSession();
  }
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_parsed.clear();
  HideCandidateWindow();
}

HRESULT CTextService::StartNewComposition(TfEditCookie ec, ITfRange* pRange) {
  // 本 SDK 中 StartComposition 位于 ITfContextComposition（而非 ITfContext），
  // 且要求非空 ITfCompositionSink
  ComPtr<ITfContextComposition> pComp;
  HRESULT hr = m_context->QueryInterface(IID_ITfContextComposition, &pComp);
  if (FAILED(hr)) {
    LogDbg("StartNewComposition: QI ITfContextComposition failed 0x%08X", hr);
    return hr;
  }
  hr = pComp->StartComposition(ec, pRange, m_compSink.Get(), &m_composition);
  LogDbg("StartNewComposition: StartComposition -> 0x%08X", hr);
  return hr;
}

void CTextService::OnCompositionTerminatedNotify() {
  m_composition.Reset();
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_parsed.clear();
  HideCandidateWindow();
}

void CTextService::SetDisplayAttribute(TfEditCookie ec, ITfRange* pRange) {
  if (m_inputAttrAtom == TF_INVALID_GUIDATOM) {
    ComPtr<ITfCategoryMgr> pCat;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfCategoryMgr, &pCat))) {
      pCat->RegisterGUID(GUID_SW_ATTR_COMPOSITION, &m_inputAttrAtom);
    }
  }
  if (m_inputAttrAtom == TF_INVALID_GUIDATOM || pRange == nullptr) return;

  ComPtr<ITfProperty> pProp;
  if (SUCCEEDED(m_context->GetProperty(GUID_PROP_ATTRIBUTE, &pProp))) {
    VARIANT var = {};
    var.vt = VT_I4;
    var.lVal = static_cast<LONG>(m_inputAttrAtom);
    pProp->SetValue(ec, pRange, &var);
  }
}

void CTextService::ShowCandidateWindow() {
  if (m_candidates.empty()) {
    HideCandidateWindow();
    return;
  }
  if (!m_candidateWindow) {
    m_candidateWindow = std::make_unique<CandidateWindow>();
    m_candidateWindow->SetSelectCallback([this](int index) { CommitSelected(index); });
  }
  m_candidateWindow->Show(m_candidates, m_selectedIndex);
}

void CTextService::HideCandidateWindow() {
  if (m_candidateWindow) {
    m_candidateWindow->Hide();
  }
}

int CTextService::CountSyllables(const std::string& pinyin) {
  int n = 1;
  for (char ch : pinyin) {
    if (ch == ' ') ++n;
  }
  return n;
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
