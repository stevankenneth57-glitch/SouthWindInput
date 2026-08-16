#include "TextService.h"

#include <algorithm>
#include <cctype>
#include <chrono>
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

// 中文标点映射（搜狗习惯，2026-08-16 实测确认：，。？！‘’《》【】…）
// 返回 nullptr = 非标点键。引号按配对状态输出（' → ‘ 下次 ’）
const wchar_t* ChinesePunctFor(UINT key, bool shift, bool& quoteSingle, bool& quoteDouble) {
  switch (key) {
    case VK_OEM_COMMA:   return shift ? L"《" : L"，";
    case VK_OEM_PERIOD:  return shift ? L"》" : L"。";
    case VK_OEM_1:       return shift ? L"：" : L"；";
    case VK_OEM_2:       return L"？";  // / 与 Shift+/ 都出 ？
    case VK_OEM_3:       return L"～";  // ` 与 ~
    case VK_OEM_4:       return shift ? L"｛" : L"【";
    case VK_OEM_5:       return L"／";  // \ 与 |
    case VK_OEM_6:       return shift ? L"｝" : L"】";
    case VK_OEM_7:  // ' 与 "（引号配对）
      if (shift) {
        quoteDouble = !quoteDouble;
        return quoteDouble ? L"“" : L"”";
      }
      quoteSingle = !quoteSingle;
      return quoteSingle ? L"‘" : L"’";
    case VK_OEM_MINUS:   return shift ? L"＿" : L"－";
    case VK_OEM_PLUS:    return shift ? L"＋" : L"＝";
    case '1':            return shift ? L"！" : nullptr;
    case '9':            return shift ? L"（" : nullptr;
    case '0':            return shift ? L"）" : nullptr;
    default:             return nullptr;
  }
}

// 判断是否为候选窗翻页键（组合中才有效；未组合时 + - 是标点）
bool IsPageKey(UINT key) {
  return key == VK_NEXT || key == VK_PRIOR || key == VK_OEM_PLUS ||
         key == VK_OEM_MINUS || key == VK_ADD || key == VK_SUBTRACT;
}

}  // namespace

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
  LogDbg("Deactivate: begin");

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
  if (m_statusBar) {
    m_statusBar->Hide();
  }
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

  // 键盘事件（fForeground=TRUE：前台 sink，激活时优先接收按键；FALSE 是后台 sink，
  // 只有在前台 TIP 不处理时才收到——输入法必须用 TRUE）
  ComPtr<ITfKeystrokeMgr> pKeystrokeMgr;
  if (SUCCEEDED(m_threadMgr->QueryInterface(IID_ITfKeystrokeMgr, &pKeystrokeMgr))) {
    HRESULT hrKey = pKeystrokeMgr->AdviseKeyEventSink(m_clientId,
                                                      static_cast<ITfKeyEventSink*>(this), TRUE);
    LogDbg("ActivateEx: AdviseKeyEventSink(foreground) -> 0x%08X", hrKey);
  }

  m_activated = true;
  LogDbg("ActivateEx: OK clientId=%u", tfClientId);
  UpdateStatusBar();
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

STDMETHODIMP CTextService::OnSetFocus(BOOL fForeground) {
  LogDbg("KeySink OnSetFocus: fForeground=%d", (int)fForeground);
  return S_OK;
}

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
  LogDbg("OnKeyDown: vk=%u activated=%d chinese=%d composing=%zu", (UINT)wParam, (int)m_activated,
         (int)m_chineseMode, m_pinyinBuffer.size());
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
  // Shift+Space = 全/半角切换（搜狗/微软拼音惯例）
  if (key == VK_SPACE && m_bShiftPressed) {
    *pfEaten = TRUE;
    m_bFullWidth = !m_bFullWidth;
    UpdateStatusBar();
    return S_OK;
  }

  // CapsLock 开启 = 英文大写模式（搜狗/微软拼音行为）：字母直通为大写
  const bool capsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
  if (capsLock && key >= 'A' && key <= 'Z') {
    *pfEaten = TRUE;
    // 直通大写字母：直接提交当前字符（不组合）
    if (m_context) {
      std::wstring ch(1, static_cast<wchar_t>(key));
      m_editAction = EditAction::InsertText;
      m_editText = ch;
      RequestEditSession();
    }
    return S_OK;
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

  // ---- 未组合：a-z 启动组合（检测特殊模式）----
  if (!composing) {
    if (key >= 'A' && key <= 'Z') {
      *pfEaten = TRUE;
      m_pinyinBuffer.assign(1, static_cast<char>(key - 'A' + 'a'));
      m_page = 0;
      // 特殊模式检测：v/u 开头
      if (m_pinyinBuffer[0] == 'v' || m_pinyinBuffer[0] == 'u') {
        m_specialMode = (m_pinyinBuffer[0] == 'v') ? SpecialMode::V : SpecialMode::U;
        UpdateSpecialCandidates();
        ShowCandidateWindow();
        return S_OK;
      }
      RefreshCandidates();
      UpdateComposition();
      ShowCandidateWindow();
      return S_OK;
    }
    // 中文标点（搜狗习惯）：中文模式 + 未组合 + 标点键 → 输出中文标点
    const bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    const wchar_t* punct =
        ChinesePunctFor(key, shiftDown, m_quoteSingleOpen, m_quoteDoubleOpen);
    if (punct != nullptr) {
      *pfEaten = TRUE;
      m_editAction = EditAction::InsertText;
      m_editText = punct;
      RequestEditSession();
      return S_OK;
    }
    return S_OK;
  }

  // ---- 特殊模式：组合缓冲在特殊模式下继续吃键 ----
  if (IsSpecialMode()) {
    // V/U 模式：字母+数字都是输入内容（v123 / ufzhu / u1234），追加缓冲
    const bool isVU = (m_specialMode == SpecialMode::V || m_specialMode == SpecialMode::U);
    if (isVU) {
      // 主键盘数字 + 小键盘数字（VK_NUMPAD0-9）
      auto numpadDigit = [](UINT k) -> int {
        if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) return static_cast<int>(k - VK_NUMPAD0);
        return -1;
      };
      int nd = numpadDigit(key);
      // V 模式：所有数字+符号都是内容；U 模式：a-z 拼音 + 数字 1-5（笔画查询）
      const bool isV = (m_specialMode == SpecialMode::V);
      const bool isU = (m_specialMode == SpecialMode::U);
      const bool isContentKey =
          (key >= 'A' && key <= 'Z') || (isV && (key >= '0' && key <= '9')) ||
          (isV && nd >= 0) || (isU && nd >= 1 && nd <= 5) ||
          (isV && (key == '-' || key == '.' || key == '*' || key == '/' || key == '+'));
      if (isContentKey) {
        *pfEaten = TRUE;
        if (nd >= 0) {
          m_pinyinBuffer.push_back(static_cast<char>('0' + nd));
        } else {
          m_pinyinBuffer.push_back(
              static_cast<char>(std::tolower(static_cast<unsigned char>(key))));
        }
        UpdateSpecialCandidates();
        ShowCandidateWindow();
        return S_OK;
      }
      // V/U 模式控制键
      if (key == VK_SPACE) {
        *pfEaten = TRUE;
        CommitSpecial(0);
        return S_OK;
      }
      if (key == VK_RETURN) {
        *pfEaten = TRUE;
        CommitSpecial(-1);  // 原文
        return S_OK;
      }
      if (key == VK_ESCAPE) {
        *pfEaten = TRUE;
        CancelComposition();
        return S_OK;
      }
      if (key == VK_BACK) {
        *pfEaten = TRUE;
        m_pinyinBuffer.pop_back();
        if (m_pinyinBuffer.empty()) {
          m_specialMode = SpecialMode::None;
          CancelComposition();
        } else {
          UpdateSpecialCandidates();
          ShowCandidateWindow();
        }
        return S_OK;
      }
      // ↑↓ 移动选择
      if (key == VK_UP || key == VK_DOWN) {
        *pfEaten = TRUE;
        if (m_specialCandidates.empty()) return S_OK;
        const int delta = (key == VK_UP) ? -1 : 1;
        m_selectedIndex += delta;
        if (m_selectedIndex < 0) m_selectedIndex = static_cast<int>(m_specialCandidates.size()) - 1;
        if (m_selectedIndex >= static_cast<int>(m_specialCandidates.size())) m_selectedIndex = 0;
        ShowCandidateWindow();
        return S_OK;
      }
      // 其他键忽略（不直通，避免误输入）
      return S_OK;
    }

    // 符号/短语模式：数字选择，其他键退出特殊模式
    if (key >= '0' && key <= '9') {
      *pfEaten = TRUE;
      const int index = (key == '0') ? 9 : static_cast<int>(key - '1');
      CommitSpecial(index);
      return S_OK;
    }
    if (key == VK_SPACE) {
      *pfEaten = TRUE;
      CommitSpecial(0);
      return S_OK;
    }
    if (key == VK_RETURN) {
      *pfEaten = TRUE;
      CommitSpecial(-1);
      return S_OK;
    }
    if (key == VK_ESCAPE || key >= 'A' && key <= 'Z') {
      // Esc 或字母：退出符号/短语模式，交给普通拼音/取消
      *pfEaten = TRUE;
      m_specialMode = SpecialMode::None;
      m_specialCandidates.clear();
      m_specialDescs.clear();
      if (key == VK_ESCAPE) {
        CancelComposition();
      } else {
        // 当作普通拼音继续（重新进入普通组合流程）
        m_pinyinBuffer.clear();
        m_pinyinBuffer.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(key))));
        RefreshCandidates();
        UpdateComposition();
        ShowCandidateWindow();
      }
      return S_OK;
    }
    return S_OK;
  }

  // ---- 组合中（普通拼音）----
  if (key >= 'A' && key <= 'Z') {
    *pfEaten = TRUE;
    m_pinyinBuffer.push_back(static_cast<char>(key - 'A' + 'a'));
    m_page = 0;
    // 特殊模式触发词：fh -> 符号，jk -> 快捷短语
    if (m_pinyinBuffer == "fh") {
      m_specialMode = SpecialMode::Symbol;
      UpdateSpecialCandidates();
      ShowCandidateWindow();
      return S_OK;
    }
    if (m_pinyinBuffer == "jk") {
      m_specialMode = SpecialMode::QuickPhrase;
      UpdateSpecialCandidates();
      ShowCandidateWindow();
      return S_OK;
    }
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
    case VK_NEXT:    // PageDown 下一页
    case VK_PRIOR:   // PageUp 上一页
    case VK_OEM_PLUS:    // '+' 下一页（搜狗/主流输入法惯例）
    case VK_OEM_MINUS:   // '-' 上一页
    case VK_ADD:         // 小键盘 + 下一页
    case VK_SUBTRACT: {  // 小键盘 - 上一页
      *pfEaten = TRUE;
      const bool isNext = (key == VK_NEXT || key == VK_OEM_PLUS || key == VK_ADD);
      const int maxPage =
          static_cast<int>((m_totalCandidates + kPageSize - 1) / kPageSize) - 1;
      if (maxPage <= 0) {
        return S_OK;  // 只有一页无需翻
      }
      if (isNext) {
        if (m_page < maxPage) ++m_page;
      } else {
        if (m_page > 0) --m_page;
      }
      // 按新页码重新切当前页（m_parsed 是最近一次 RefreshCandidates 的切分结果）
      std::string seq;
      for (size_t i = 0; i < m_parsed.size(); ++i) {
        if (i > 0) seq += ' ';
        seq += m_parsed[i].raw;
      }
      const size_t start = static_cast<size_t>(m_page) * kPageSize;
      const size_t end = (start + kPageSize < m_totalCandidates) ? (start + kPageSize)
                                                                  : m_totalCandidates;
      sw::candidate::CandidateEngine::FreqFn freqFn = nullptr;
      if (m_freqTracker) {
        freqFn = [this](const std::string& word, int baseFreq) {
          return m_freqTracker->EffectiveFrequency(word, baseFreq);
        };
      }
      auto all = m_candidatesEngine->Query(seq, 1000, 0, freqFn);
      m_candidates.assign(all.begin() + static_cast<ptrdiff_t>(start),
                          all.begin() + static_cast<ptrdiff_t>(end));
      m_selectedIndex = 0;
      LogDbg("PageNav: page=%d/%d showing %zu", m_page, maxPage, m_candidates.size());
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
      UpdateStatusBar();
    }
    m_bShiftPressed = false;
    m_bShiftAlone = false;
  }
  return S_OK;
}

// 刷新状态条（中/英 · 全/半角）
void CTextService::UpdateStatusBar() {
  if (m_statusBar == nullptr) {
    m_statusBar = std::make_unique<StatusBar>();
  }
  m_statusBar->Show(m_chineseMode, m_bFullWidth);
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
          // 记录组合文本屏幕坐标（候选窗定位锚点）
          RECT rc{};
          if (GetRangeScreenExt(ec, pRange.Get(), &rc)) {
            m_compAnchor = {rc.left, rc.bottom};
            LogDbg("UpdateComposition: anchor=(%d,%d)", rc.left, rc.bottom);
          } else {
            GetCursorPos(&m_compAnchor);
          }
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
        // 提交后把光标移到提交文本末尾：用组合 range 克隆折叠到 END（pRange 覆盖
        // 刚上屏的「你好」，其 end 就是文本末尾）。不能用 EndComposition 后
        // GetSelection 的空 range——它停在文本前面，折叠无意义。
        ComPtr<ITfRange> pCaret;
        if (SUCCEEDED(pRange->Clone(&pCaret))) {
          HRESULT hrCollapse = pCaret->Collapse(ec, TF_ANCHOR_END);
          TF_SELECTION newSel{};
          newSel.range = pCaret.Get();
          newSel.style.ase = TF_AE_END;
          newSel.style.fInterimChar = FALSE;
          HRESULT hrSetSel = m_context->SetSelection(ec, 1, &newSel);
          LogDbg("CommitSelected: caret to comp-end collapse=0x%08X setsel=0x%08X", hrCollapse,
                 hrSetSel);
        }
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
              RECT rc{};
              if (GetRangeScreenExt(ec, pCompRange.Get(), &rc)) {
                m_compAnchor = {rc.left, rc.bottom};
              }
            }
          }
          sel.range->Release();
        }
      }
      break;
    }

    case EditAction::InsertText: {
      // 特殊模式（V/U/符号/短语）在光标处直接插入文本，无组合
      if (m_editText.empty()) break;
      TF_SELECTION sel{};
      ULONG cFetched = 0;
      HRESULT hrSel = m_context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &cFetched);
      if (SUCCEEDED(hrSel) && cFetched > 0 && sel.range != nullptr) {
        HRESULT hrSet = sel.range->SetText(ec, 0, m_editText.c_str(),
                                           static_cast<LONG>(m_editText.size()));
        LogDbg("InsertText: SetText(len=%zu) hr=0x%08X", m_editText.size(), hrSet);
        if (SUCCEEDED(hrSet)) {
          // 光标移到插入文本末尾
          ComPtr<ITfRange> pCaret;
          if (SUCCEEDED(sel.range->Clone(&pCaret))) {
            pCaret->Collapse(ec, TF_ANCHOR_END);
            TF_SELECTION newSel{};
            newSel.range = pCaret.Get();
            newSel.style.ase = TF_AE_END;
            newSel.style.fInterimChar = FALSE;
            m_context->SetSelection(ec, 1, &newSel);
          }
        }
        sel.range->Release();
      } else {
        LogDbg("InsertText: no selection");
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

namespace {

// 进程级共享词库：TSF 每次切换输入法/焦点都会创建新 CTextService 实例，
// 若每个实例都重新加载 29MB 词库会卡顿。用全局单例缓存，所有实例复用。
// 词库不可变（静态数据），线程安全无需锁（首次加载完成后只读）。
std::shared_ptr<sw::dict::InMemoryDictionary>& SharedDict() {
  static std::shared_ptr<sw::dict::InMemoryDictionary> s_dict;
  return s_dict;
}
std::shared_ptr<sw::candidate::CandidateEngine>& SharedEngine() {
  static std::shared_ptr<sw::candidate::CandidateEngine> s_engine;
  return s_engine;
}

}  // namespace

void CTextService::EnsureDict() {
  if (m_dict) return;
  // 复用进程级共享词库（切换输入法不重复加载 29MB）
  if (SharedDict()) {
    m_dict = SharedDict();
    m_candidatesEngine = SharedEngine();
    if (!m_freqTracker) {
      m_freqTracker = std::make_unique<sw::freq::FreqTracker>();  // 自动加载用户词频
    }
    return;
  }
  const std::string csvPath = FindDictPath();
  if (csvPath.empty()) {
    LogDbg("EnsureDict: FindDictPath FAILED (dll dir has no basic_dict.csv)");
    return;  // 词库缺失时不崩溃，只是无候选
  }
  // 优先加载二进制缓存（73万词 CSV 解析 ~6s，bin 读取 ~1s）
  std::string binPath = csvPath;
  if (binPath.size() > 4 && binPath.compare(binPath.size() - 4, 4, ".csv") == 0) {
    binPath.replace(binPath.size() - 4, 4, ".bin");
  }
  auto entries = sw::dict::LoadBinary(binPath);
  if (entries.empty()) {
    // bin 不存在或损坏：解析 CSV 并生成 bin
    auto t0 = std::chrono::steady_clock::now();
    entries = sw::dict::InMemoryDictionary::LoadFromCsv(csvPath);
    auto t1 = std::chrono::steady_clock::now();
    sw::dict::SaveBinary(entries, binPath);
    auto t2 = std::chrono::steady_clock::now();
    LogDbg("EnsureDict: CSV parsed %zu entries (%.0fms), bin saved (%.0fms)",
           entries.size(),
           std::chrono::duration<double, std::milli>(t1 - t0).count(),
           std::chrono::duration<double, std::milli>(t2 - t1).count());
    // CSV 解析后构造会排序（FromSorted 的 already_sorted=false 路径）
    m_dict = std::make_shared<sw::dict::InMemoryDictionary>(std::move(entries));
  } else {
    LogDbg("EnsureDict: loaded %zu entries from %s", entries.size(), binPath.c_str());
    // bin 已排序，跳过排序直接构造
    m_dict = sw::dict::InMemoryDictionary::FromSorted(std::move(entries));
  }
  m_candidatesEngine = std::make_shared<sw::candidate::CandidateEngine>(*m_dict);
  // 存入进程级共享（后续实例复用，零加载）
  SharedDict() = m_dict;
  SharedEngine() = m_candidatesEngine;
  if (!m_freqTracker) {
    m_freqTracker = std::make_unique<sw::freq::FreqTracker>();  // 自动加载用户词频
  }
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
  if (!m_candidatesEngine) {
    LogDbg("RefreshCandidates: engine null (dict not loaded)");
    return;
  }
  LogDbg("RefreshCandidates: INPUT buffer='%s' len=%zu", m_pinyinBuffer.c_str(),
         m_pinyinBuffer.size());
  m_parsed = m_parser.Parse(m_pinyinBuffer);
  LogDbg("RefreshCandidates: parsed %zu blocks", m_parsed.size());

  std::string seq;
  for (size_t i = 0; i < m_parsed.size(); ++i) {
    if (i > 0) seq += ' ';
    seq += m_parsed[i].raw;
  }
  LogDbg("RefreshCandidates: seq='%s'", seq.c_str());
  if (seq.empty()) {
    m_candidates.clear();
    m_selectedIndex = 0;
    m_page = 0;
    m_totalCandidates = 0;
    return;
  }
  // 查全量（上限 1000，覆盖翻页），自己切片 + 记录总数
  // 动态词频回调：引擎在精确/前缀组内按有效频率排序（用户选过的词逐步提前）
  sw::candidate::CandidateEngine::FreqFn freqFn = nullptr;
  if (m_freqTracker) {
    freqFn = [this](const std::string& word, int baseFreq) {
      return m_freqTracker->EffectiveFrequency(word, baseFreq);
    };
  }
  auto all = m_candidatesEngine->Query(seq, 1000, 0, freqFn);
  // 时间智能（搜狗习惯）：输入 shijian/sj 时注入当前日期时间候选（第 2/3 位）
  // 实测搜狗：sj → 数据(1) 2026年8月16日23:20:56(2) 2026-8-16 23:20:56(3)
  if (seq == "shijian" || seq == "sj") {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char t1[64] = {}, t2[64] = {};
    sprintf_s(t1, "%d年%d月%d日%d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour,
              st.wMinute, st.wSecond);
    sprintf_s(t2, "%d-%d-%d %d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour,
              st.wMinute, st.wSecond);
    const sw::Candidate c1{t1, seq, 990};
    const sw::Candidate c2{t2, seq, 985};
    if (all.size() >= 1) all.insert(all.begin() + 1, c1);
    else all.push_back(c1);
    if (all.size() >= 2) all.insert(all.begin() + 2, c2);
    else all.push_back(c2);
    LogDbg("TimeSmart: injected '%s'/'%s'", t1, t2);
  }
  // 中英混输（搜狗习惯）：nihaoabc → 你好ABC
  // 全拼无结果时，从尾部剥离连续英文字母（>=2），前段拼音重新查询，英文转大写拼进候选
  if (all.empty() && !m_pinyinBuffer.empty()) {
    const std::string py = m_pinyinBuffer;
    size_t cut = py.size();
    while (cut > 0 && py[cut - 1] >= 'a' && py[cut - 1] <= 'z') --cut;
    if (cut > 0 && py.size() - cut >= 2) {
      const std::string head = py.substr(0, cut);
      const std::string tail = py.substr(cut);
      const auto parsed2 = m_parser.Parse(head);
      std::string seq2;
      for (size_t i = 0; i < parsed2.size(); ++i) {
        if (i > 0) seq2 += ' ';
        seq2 += parsed2[i].raw;
      }
      auto all2 = m_candidatesEngine->Query(seq2, 1000, 0, freqFn);
      if (!all2.empty()) {
        std::string tailUp;
        for (char c : tail) tailUp += static_cast<char>(toupper(static_cast<unsigned char>(c)));
        for (auto& c : all2) c.word += tailUp;  // 你好 + ABC
        all = std::move(all2);
        LogDbg("ChineseEnglishMix: '%s' -> '%s'+'%s'", py.c_str(), head.c_str(), tailUp.c_str());
      }
    }
  }
  // 自造词合并：用户组合过的词优先（内网+通 -> 内网通）
  if (m_freqTracker && !m_freqTracker->UserWords().empty()) {
    std::vector<sw::Candidate> merged;
    merged.reserve(all.size() + 16);
    for (const auto& uw : m_freqTracker->UserWords()) {
      // 拼音完全匹配或作为前缀匹配（"nei wang tong" 匹配 seq）
      const bool a = uw.pinyin.size() >= seq.size() &&
                     uw.pinyin.compare(0, seq.size(), seq) == 0;
      const bool b = seq.size() >= uw.pinyin.size() &&
                     seq.compare(0, uw.pinyin.size(), uw.pinyin) == 0;
      if ((a || b) && uw.freq > 0) {
        merged.push_back({uw.word, uw.pinyin, 900 + uw.freq});  // 自造词高权重
      }
    }
    // 去重后拼接基础候选
    for (auto& c : all) {
      bool dup = false;
      for (auto& m : merged) {
        if (m.word == c.word) {
          dup = true;
          break;
        }
      }
      if (!dup) merged.push_back(std::move(c));
    }
    all = std::move(merged);
  }
  LogDbg("RefreshCandidates: merged top=%s/%s/%s", all.size() > 0 ? all[0].word.c_str() : "-",
         all.size() > 1 ? all[1].word.c_str() : "-", all.size() > 2 ? all[2].word.c_str() : "-");
  m_totalCandidates = all.size();
  const size_t maxPage = (m_totalCandidates + kPageSize - 1) / kPageSize;
  if (m_page < 0) m_page = 0;
  if (m_page >= static_cast<int>(maxPage) && maxPage > 0) m_page = static_cast<int>(maxPage) - 1;
  const size_t start = static_cast<size_t>(m_page) * kPageSize;
  const size_t end = (start + kPageSize < m_totalCandidates) ? (start + kPageSize)
                                                             : m_totalCandidates;
  m_candidates.assign(all.begin() + static_cast<ptrdiff_t>(start),
                      all.begin() + static_cast<ptrdiff_t>(end));
  m_selectedIndex = 0;
  LogDbg("RefreshCandidates: seq='%s' -> %zu total, page=%d/%zu, showing %zu", seq.c_str(),
         m_totalCandidates, m_page, maxPage, m_candidates.size());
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

// 获取 range 的屏幕矩形（候选窗定位用）。
// 标准 TSF 方式：ITfContext::GetActiveView -> ITfContextView::GetTextExt(ec, range)
bool CTextService::GetRangeScreenExt(TfEditCookie ec, ITfRange* pRange, RECT* prc) {
  if (pRange == nullptr || prc == nullptr) return false;
  ComPtr<ITfContextView> pView;
  if (m_context && SUCCEEDED(m_context->GetActiveView(&pView))) {
    BOOL fClipped = FALSE;
    if (SUCCEEDED(pView->GetTextExt(ec, pRange, prc, &fClipped))) {
      if (prc->right > prc->left || prc->bottom > prc->top) {
        return true;  // 矩形有效
      }
    }
  }
  return false;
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

  // 动态词频：记录用户选词（含拼音，供自造词拼接）
  if (m_freqTracker) {
    m_freqTracker->OnSelect(cand.word, cand.pinyin);
  }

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
    ShowCandidateWindow();  // 剩余音节继续组合，候选窗保持显示
  } else {
    m_pinyinBuffer.clear();
    m_candidates.clear();
    m_parsed.clear();
    HideCandidateWindow();
  }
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
  m_specialMode = SpecialMode::None;
  m_specialCandidates.clear();
  m_specialDescs.clear();
  HideCandidateWindow();
}

// 特殊模式：根据当前模式 + 缓冲刷新候选列表
void CTextService::UpdateSpecialCandidates() {
  m_specialCandidates.clear();
  m_specialDescs.clear();
  std::string body = m_pinyinBuffer;
  if (body.empty()) {
    ShowCandidateWindow();
    return;
  }
  switch (m_specialMode) {
    case SpecialMode::V: {
      // body = v + 内容，去掉开头的 v
      std::string content = body.substr(1);
      auto results = sw::convert::VConverter::Convert(content);
      if (results.empty()) {
        // 未匹配任何转换规则：提示
        m_specialCandidates.push_back({body, "", 0});
        m_specialDescs.push_back("V 模式：v+数字/日期/算式=");
      }
      for (auto& r : results) {
        m_specialCandidates.push_back({r.word, "", 0});
        m_specialDescs.push_back(r.desc);
      }
      break;
    }
    case SpecialMode::U: {
      std::string content = body.substr(1);
      auto results = sw::convert::UConverter::Convert(content);
      if (results.empty()) {
        // 拆字未命中：回退到拼音候选查询（u+gongchang -> 工厂/公/工...）
        if (m_candidatesEngine && !content.empty()) {
          // 先把原始串切分为音节（"gongchang" -> "gong chang"）再查询
          auto parsed = m_parser.Parse(content);
          std::string seq;
          for (size_t i = 0; i < parsed.size(); ++i) {
            if (i > 0) seq += ' ';
            seq += parsed[i].raw;
          }
          if (!seq.empty()) {
            auto cands = m_candidatesEngine->Query(seq, 10, 0);
            for (auto& c : cands) {
              m_specialCandidates.push_back({c.word, "", 0});
              m_specialDescs.push_back("拼音");
            }
          }
          if (!m_specialCandidates.empty()) break;
        }
        // 仍无候选：提示
        m_specialCandidates.push_back({body, "", 0});
        m_specialDescs.push_back("U 模式：u+部首读音/笔画 或 u+拼音");
      }
      for (auto& r : results) {
        m_specialCandidates.push_back({r.word, "", 0});
        m_specialDescs.push_back(r.desc);
      }
      break;
    }
    case SpecialMode::Symbol: {
      // 每个分类作为一行候选，点击上屏该分类的全部符号（MVP 简化）
      const auto& cats = sw::convert::SymbolCategories();
      for (const auto& c : cats) {
        m_specialCandidates.push_back({c.symbols, "", 0});
        m_specialDescs.push_back(std::string(c.name));
      }
      m_specialDescs.push_back("");
      break;
    }
    case SpecialMode::QuickPhrase: {
      const auto& phrases = sw::convert::QuickPhrases();
      for (const auto& p : phrases) {
        m_specialCandidates.push_back({p, "", 0});
        m_specialDescs.push_back("快捷短语");
      }
      break;
    }
    default:
      break;
  }
  LogDbg("UpdateSpecialCandidates: mode=%d buffer='%s' -> %zu",
         static_cast<int>(m_specialMode), m_pinyinBuffer.c_str(), m_specialCandidates.size());
}

// 特殊模式选词上屏：index=-1 表示上屏原始输入；index>=0 选中候选
void CTextService::CommitSpecial(int index) {
  std::wstring text;
  if (index == -1) {
    text = Utf8ToWide(m_pinyinBuffer);  // 原文（V/U 模式的原始串）
  } else if (index >= 0 && index < static_cast<int>(m_specialCandidates.size())) {
    text = Utf8ToWide(m_specialCandidates[static_cast<size_t>(index)].word);
  }
  // 直接插入光标处（无组合，用 InsertText 分支）
  m_editAction = EditAction::InsertText;
  m_editText = text;
  RequestEditSession();
  m_pinyinBuffer.clear();
  m_candidates.clear();
  m_parsed.clear();
  m_specialMode = SpecialMode::None;
  m_specialCandidates.clear();
  m_specialDescs.clear();
  HideCandidateWindow();
  LogDbg("CommitSpecial: text len=%zu", text.size());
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
  // 特殊模式：显示特殊候选
  if (IsSpecialMode()) {
    if (m_specialCandidates.empty()) {
      LogDbg("ShowCandidateWindow: special EMPTY, hiding");
      HideCandidateWindow();
      return;
    }
    // 特殊模式无组合，锚点未更新时用鼠标位置（候选窗跟随光标附近）
    POINT anchor = m_compAnchor;
    if (anchor.x == 0 && anchor.y == 0) {
      GetCursorPos(&anchor);
    }
    if (!m_candidateWindow) {
      m_candidateWindow = std::make_unique<CandidateWindow>();
      m_candidateWindow->SetSelectCallback([this](int index) { CommitSpecial(index); });
      LogDbg("ShowCandidateWindow: created CandidateWindow object");
    }
    LogDbg("ShowCandidateWindow: special %zu candidates sel=%d anchor=(%d,%d)",
           m_specialCandidates.size(), m_selectedIndex, anchor.x, anchor.y);
    m_candidateWindow->Show(m_specialCandidates, m_selectedIndex, anchor, m_specialDescs);
    return;
  }
  if (m_candidates.empty()) {
    LogDbg("ShowCandidateWindow: candidates EMPTY, hiding");
    HideCandidateWindow();
    return;
  }
  if (!m_candidateWindow) {
    m_candidateWindow = std::make_unique<CandidateWindow>();
    m_candidateWindow->SetSelectCallback([this](int index) { CommitSelected(index); });
    LogDbg("ShowCandidateWindow: created CandidateWindow object");
  }
  LogDbg("ShowCandidateWindow: showing %zu candidates sel=%d", m_candidates.size(),
         m_selectedIndex);
  m_candidateWindow->Show(m_candidates, m_selectedIndex, m_compAnchor);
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
