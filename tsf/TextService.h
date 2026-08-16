#pragma once

#include <windows.h>
#include <msctf.h>

#include <oleauto.h>
#include <wrl/client.h>

#include <memory>
#include <string>
#include <vector>

#include "southwind/candidate/CandidateEngine.h"
#include "southwind/common.h"
#include "southwind/convert/UConverter.h"
#include "southwind/convert/VConverter.h"
#include "southwind/dictionary/InMemoryDictionary.h"
#include "southwind/freq/FreqTracker.h"
#include "southwind/pinyin/PinyinParser.h"

#include "CandidateWindow.h"
#include "StatusBar.h"

using Microsoft::WRL::ComPtr;

// ---- 稳定 GUID（一经发布不可更改；语言档案/类别注册均引用它们）----
// CLSID_SouthWindInput: bbfbef2e-36bf-4a9f-992d-61cfe5e241d0
inline constexpr CLSID CLSID_SouthWindInput = {0xbbfbef2e, 0x36bf, 0x4a9f,
                                               {0x99, 0x2d, 0x61, 0xcf, 0xe5, 0xe2, 0x41, 0xd0}};
// GUID_PROFILE_SOUTHWIND: 4738d629-6f49-4eb1-80a0-5b9dec337e76
inline constexpr GUID GUID_PROFILE_SOUTHWIND = {0x4738d629, 0x6f49, 0x4eb1,
                                                {0x80, 0xa0, 0x5b, 0x9d, 0xec, 0x33, 0x7e, 0x76}};
// 组合串下划线显示属性（本 SDK 已移除 GUID_ATTR_INPUT，走自定义 provider）
// GUID_SW_ATTR_COMPOSITION: 62dd522c-8ebc-467b-8a03-f298ff95b598
inline constexpr GUID GUID_SW_ATTR_COMPOSITION = {0x62dd522c, 0x8ebc, 0x467b,
                                                  {0x8a, 0x03, 0xf2, 0x98, 0xff, 0x95, 0xb5, 0x98}};

// 南风输入法 TSF 文本服务（裸 COM + WRL，无 ATL）
class CTextService : public ITfTextInputProcessorEx,
                     public ITfThreadMgrEventSink,
                     public ITfKeyEventSink,
                     public ITfEditSession,
                     public ITfDisplayAttributeProvider {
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

  // ---- ITfDisplayAttributeProvider ----
  STDMETHODIMP GetDisplayAttributeInfo(REFGUID rguid, ITfDisplayAttributeInfo** ppInfo) override;
  STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) override;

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

  // 供 tsf_sim_test 使用：读写状态
  bool m_chineseMode = true;             // 中/英模式
  std::string m_pinyinBuffer;            // 当前拼音缓冲（小写 a-z）
  std::vector<sw::Candidate> m_candidates;  // 当前候选列表（当前页）
  int m_selectedIndex = 0;               // 当前选中候选下标（页内）
  int m_page = 0;                        // 当前候选页（0 起）
  size_t m_totalCandidates = 0;          // 全部候选数（翻页上限用）
  enum : size_t { kPageSize = 5 };       // 每页候选数（搜狗实测：每页 5 个）

  // 组合被应用终止时的回调（由 CSouthWindCompSink 调用）
  void OnCompositionTerminatedNotify();

 private:
  // 编辑会话动作
  enum class EditAction { None, UpdateComposition, CommitSelected, Cancel, InsertText };
  EditAction m_editAction = EditAction::None;
  std::wstring m_editText;       // UpdateComposition 的显示文本 / CommitSelected 的上屏词
  std::wstring m_editRemaining;  // CommitSelected 后剩余拼音（继续组合）

  long m_cRef;
  bool m_activated = false;

  ComPtr<ITfThreadMgr> m_threadMgr;
  ComPtr<ITfDocumentMgr> m_docMgr;   // 当前焦点文档
  ComPtr<ITfContext> m_context;      // 当前焦点上下文
  TfClientId m_clientId = 0;
  DWORD m_dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;

  // 核心引擎（懒加载；shared_ptr 支持进程级共享复用）
  std::shared_ptr<sw::dict::InMemoryDictionary> m_dict;
  std::shared_ptr<sw::candidate::CandidateEngine> m_candidatesEngine;
  std::unique_ptr<sw::freq::FreqTracker> m_freqTracker;  // 动态词频（用户自学习）
  sw::pinyin::PinyinParser m_parser;
  std::vector<sw::PinyinSyllable> m_parsed;  // 当前缓冲的切分结果

  // 组合状态
  ComPtr<ITfComposition> m_composition;
  ComPtr<ITfCompositionSink> m_compSink;  // StartComposition 要求非空 sink（本 SDK）
  TfGuidAtom m_inputAttrAtom = TF_INVALID_GUIDATOM;
  POINT m_compAnchor = {0, 0};  // 组合文本的屏幕坐标（候选窗定位锚点，DoEditSession 内更新）

  // Shift 中/英切换
  bool m_bShiftPressed = false;
  bool m_bShiftAlone = false;
  bool m_bFullWidth = false;   // 全角模式（Shift+Space 切换；默认半角）

  // 中文标点引号配对状态（搜狗习惯：' 键 → ‘ 下次 ’；" 键 → “ 下次 ”）
  bool m_quoteSingleOpen = false;
  bool m_quoteDoubleOpen = false;

  // 特殊输入模式（搜狗式功能）
  enum class SpecialMode { None, V, U, Symbol, QuickPhrase };
  SpecialMode m_specialMode = SpecialMode::None;
  std::vector<sw::Candidate> m_specialCandidates;  // 特殊模式候选（word=上屏文本）
  std::vector<std::string> m_specialDescs;         // 特殊模式候选副标注

  std::unique_ptr<CandidateWindow> m_candidateWindow;  // 候选窗（M0-8）
  std::unique_ptr<StatusBar> m_statusBar;              // 状态条（中/英 · 全/半角）

  // ---- 内部方法 ----
  void EnsureDict();
  std::string FindDictPath();
  void RefreshCandidates();
  void RequestEditSession();
  bool GetRangeScreenExt(TfEditCookie ec, ITfRange* pRange, RECT* prc);
  void UpdateComposition();
  void CommitSelected(int index);
  void CommitRawPinyin();
  void CancelComposition();
  HRESULT StartNewComposition(TfEditCookie ec, ITfRange* pRange);
  void SetDisplayAttribute(TfEditCookie ec, ITfRange* pRange);
  void ShowCandidateWindow();  // M0-8 实现
  void HideCandidateWindow();
  static int CountSyllables(const std::string& pinyin);
  // 特殊模式（搜狗式功能）
  void UpdateSpecialCandidates();       // 根据 m_specialMode + 缓冲刷新候选
  void CommitSpecial(int index);        // 特殊模式选词上屏
  bool IsSpecialMode() const { return m_specialMode != SpecialMode::None; }
  void UpdateStatusBar();               // 刷新状态条（中/英 · 全/半角）
};

// dllmain 使用的全局量
extern HINSTANCE g_hInst;
extern long g_cRefDll;
extern long g_cLockCount;

// TSFRegister.cpp
HRESULT RegisterServer();
HRESULT UnregisterServer();
