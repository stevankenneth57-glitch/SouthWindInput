#include "CandidateWindow.h"

#include <windowsx.h>

#include <cwchar>

namespace {

// UTF-8 → UTF-16（候选词为 UTF-8 字节）
std::wstring Utf8ToWide(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return {};
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
  return w;
}

// 模拟测试环境：不显示真实窗口（SW_SIM_TEST=1 时）
bool SimMode() {
  static const bool sim = [] {
    char buf[16] = {};
    GetEnvironmentVariableA("SW_SIM_TEST", buf, sizeof(buf));
    return buf[0] != '\0';
  }();
  return sim;
}

}  // namespace

CandidateWindow::CandidateWindow() {
  m_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

CandidateWindow::~CandidateWindow() {
  if (m_font != nullptr) {
    DeleteObject(m_font);
    m_font = nullptr;
  }
  Destroy();
}

HWND CandidateWindow::Create(HINSTANCE hInst) {
  if (m_hwnd != nullptr) return m_hwnd;
  if (SimMode()) return nullptr;  // 模拟测试不创建真实窗口

  WNDCLASSW wc = {};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = L"SouthWindCandidateWindow";
  RegisterClassW(&wc);  // 重复注册返回 0，忽略

  m_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                           L"SouthWindCandidateWindow", L"", WS_POPUP, 0, 0, 10, 10, nullptr,
                           nullptr, hInst, this);
  if (m_hwnd != nullptr) {
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  }
  return m_hwnd;
}

void CandidateWindow::Destroy() {
  if (m_hwnd != nullptr) {
    DestroyWindow(m_hwnd);
    m_hwnd = nullptr;
  }
  m_visible = false;
}

void CandidateWindow::Show(const std::vector<sw::Candidate>& candidates, int selected,
                           POINT anchor, const std::vector<std::string>& descs) {
  if (m_hwnd == nullptr) {
    Create(GetModuleHandleW(nullptr));
  }
  if (m_hwnd == nullptr) {
    FILE* f = nullptr;
    fopen_s(&f, "candidate_win.log", "a");
    if (f) {
      fprintf(f, "[cw] Show: Create FAILED, cannot show window (thread=%lu)\n",
              GetCurrentThreadId());
      fclose(f);
    }
    return;
  }

  m_candidates = candidates;
  m_selected = selected;
  m_descs = descs;
  Layout(m_hwnd);
  PositionNearAnchor(m_hwnd, anchor);
  ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
  InvalidateRect(m_hwnd, nullptr, TRUE);
  m_visible = true;

  FILE* f = nullptr;
  fopen_s(&f, "candidate_win.log", "a");
  if (f) {
    fprintf(f, "[cw] Show: %zu cands, hwnd=%p, thread=%lu, visible=1, anchor=(%d,%d)\n",
            candidates.size(), (void*)m_hwnd, GetCurrentThreadId(), anchor.x, anchor.y);
    fclose(f);
  }
}

void CandidateWindow::Hide() {
  m_visible = false;
  if (m_hwnd != nullptr) {
    ShowWindow(m_hwnd, SW_HIDE);
  }
}

void CandidateWindow::SetSelected(int index) {
  m_selected = index;
  if (m_hwnd != nullptr && m_visible) {
    InvalidateRect(m_hwnd, nullptr, TRUE);
  }
}

void CandidateWindow::Layout(HWND hwnd) {
  HDC dc = GetDC(hwnd);
  const HFONT old = static_cast<HFONT>(SelectObject(dc, m_font));
  int maxW = 0;
  wchar_t buf[256];
  for (size_t i = 0; i < m_candidates.size(); ++i) {
    const std::wstring w = Utf8ToWide(m_candidates[i].word);
    swprintf_s(buf, L"%zu. %s", i + 1, w.c_str());
    SIZE s{};
    GetTextExtentPoint32W(dc, buf, static_cast<int>(wcslen(buf)), &s);
    if (s.cx > maxW) maxW = s.cx;
  }
  SelectObject(dc, old);
  ReleaseDC(hwnd, dc);

  const int w = maxW + m_padding * 2;
  const int h = static_cast<int>(m_candidates.size()) * m_lineHeight;
  SetWindowPos(hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void CandidateWindow::PositionNearAnchor(HWND hwnd, POINT anchor) {
  // 兜底：anchor 无效（0,0 或不在任何屏幕内）时改用鼠标位置
  if ((anchor.x == 0 && anchor.y == 0) ||
      MonitorFromPoint(anchor, MONITOR_DEFAULTTONULL) == nullptr) {
    GetCursorPos(&anchor);
  }
  RECT rc{};
  GetWindowRect(hwnd, &rc);
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  int x = anchor.x;
  int y = anchor.y + 24;  // 组合文本下方偏移

  // 屏幕边界钳制（多显示器感知）
  HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{sizeof(mi)};
  if (GetMonitorInfoW(mon, &mi)) {
    if (x + w > mi.rcWork.right) x = mi.rcWork.right - w;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y + h > mi.rcWork.bottom) y = mi.rcWork.bottom - h;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
  }
  SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

void CandidateWindow::OnPaint(HWND hwnd) {
  PAINTSTRUCT ps{};
  HDC dc = BeginPaint(hwnd, &ps);

  RECT rcClient{};
  GetClientRect(hwnd, &rcClient);
  FillRect(dc, &rcClient, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));

  const HFONT old = static_cast<HFONT>(SelectObject(dc, m_font));
  SetBkMode(dc, TRANSPARENT);

  wchar_t buf[256];
  for (size_t i = 0; i < m_candidates.size(); ++i) {
    RECT rcRow{0, static_cast<int>(i) * m_lineHeight, rcClient.right,
               static_cast<int>(i + 1) * m_lineHeight};
    if (static_cast<int>(i) == m_selected) {
      HBRUSH hl = CreateSolidBrush(RGB(0xe3, 0xf2, 0xfd));  // 主色浅 #e3f2fd
      FillRect(dc, &rcRow, hl);
      DeleteObject(hl);
    }
    const std::wstring w = Utf8ToWide(m_candidates[i].word);
    swprintf_s(buf, L"%zu. %s", i + 1, w.c_str());
    SetTextColor(dc, RGB(0x1f, 0x29, 0x37));
    RECT rcText = rcRow;
    rcText.left += m_padding;
    DrawTextW(dc, buf, -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    // 副标注（右侧灰色小字）
    if (i < m_descs.size() && !m_descs[i].empty()) {
      const std::wstring d = Utf8ToWide(m_descs[i]);
      SetTextColor(dc, RGB(0x6b, 0x72, 0x80));
      RECT rcDesc = rcRow;
      rcDesc.left = rcClient.right - m_padding * 3 - static_cast<int>(d.size()) * 12;
      DrawTextW(dc, d.c_str(), -1, &rcDesc, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
      SetTextColor(dc, RGB(0x1f, 0x29, 0x37));
    }
  }

  SelectObject(dc, old);
  EndPaint(hwnd, &ps);
}

void CandidateWindow::OnMouseClick(HWND hwnd, LPARAM lParam) {
  const int y = GET_Y_LPARAM(lParam);
  const int index = y / m_lineHeight;
  if (index >= 0 && index < static_cast<int>(m_candidates.size())) {
    Hide();
    if (m_onSelect) {
      m_onSelect(index);
    }
  }
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  CandidateWindow* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_PAINT:
      if (self != nullptr) {
        self->OnPaint(hwnd);
        return 0;
      }
      break;
    case WM_LBUTTONDOWN:
      if (self != nullptr) {
        self->OnMouseClick(hwnd, lParam);
        return 0;
      }
      break;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;  // 不抢焦点
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}
