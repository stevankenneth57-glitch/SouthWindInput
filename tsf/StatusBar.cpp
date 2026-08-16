#include "StatusBar.h"

#include <windowsx.h>

// DLL 实例句柄（dllmain.cpp 定义）
extern HINSTANCE g_hInst;

namespace {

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

StatusBar::~StatusBar() {
  if (m_font != nullptr) {
    DeleteObject(m_font);
    m_font = nullptr;
  }
  if (m_hwnd != nullptr) {
    DestroyWindow(m_hwnd);
    m_hwnd = nullptr;
  }
}

HWND StatusBar::Create(HINSTANCE hInst) {
  if (m_hwnd != nullptr) return m_hwnd;
  if (SimMode()) return nullptr;

  WNDCLASSW wc = {};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = L"SouthWindStatusBar";
  RegisterClassW(&wc);

  m_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

  m_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                           L"SouthWindStatusBar", L"", WS_POPUP, 0, 0, 120, 28, nullptr,
                           nullptr, hInst, this);
  if (m_hwnd != nullptr) {
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  }
  return m_hwnd;
}

void StatusBar::Show(bool chinese, bool fullWidth) {
  if (m_hwnd == nullptr) {
    Create(GetModuleHandleW(nullptr));
  }
  if (m_hwnd == nullptr) return;

  m_chinese = chinese;
  m_fullWidth = fullWidth;
  // 定位：右下角托盘上方
  RECT work{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  RECT rc{};
  GetWindowRect(m_hwnd, &rc);
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  SetWindowPos(m_hwnd, HWND_TOPMOST, work.right - w - 8, work.bottom - h - 40, w, h,
               SWP_NOACTIVATE);
  ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
  InvalidateRect(m_hwnd, nullptr, TRUE);
  m_visible = true;
}

void StatusBar::Hide() {
  m_visible = false;
  if (m_hwnd != nullptr) {
    ShowWindow(m_hwnd, SW_HIDE);
  }
}

void StatusBar::OnPaint(HWND hwnd) {
  PAINTSTRUCT ps{};
  HDC dc = BeginPaint(hwnd, &ps);
  RECT rcClient{};
  GetClientRect(hwnd, &rcClient);

  // 背景：浅蓝（激活态）或白
  FillRect(dc, &rcClient, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));

  const HFONT old = static_cast<HFONT>(SelectObject(dc, m_font));
  SetBkMode(dc, TRANSPARENT);

  // 中/英
  const wchar_t* lang = m_chinese ? L"中" : L"英";
  SetTextColor(dc, RGB(0x1a, 0x73, 0xe8));
  RECT rcLang = {4, 0, 40, rcClient.bottom};
  DrawTextW(dc, lang, -1, &rcLang, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

  // 分隔线
  HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xd0, 0xd7, 0xde));
  HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
  MoveToEx(dc, 44, 4, nullptr);
  LineTo(dc, 44, rcClient.bottom - 4);
  SelectObject(dc, oldPen);
  DeleteObject(pen);

  // 全/半角
  const wchar_t* width = m_fullWidth ? L"全" : L"半";
  SetTextColor(dc, RGB(0x1f, 0x29, 0x37));
  RECT rcWidth = {48, 0, 92, rcClient.bottom};
  DrawTextW(dc, width, -1, &rcWidth, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

  // 设置按钮 ⚙（右侧）
  SetTextColor(dc, RGB(0x6b, 0x72, 0x80));
  RECT rcGear = {92, 0, 118, rcClient.bottom};
  DrawTextW(dc, L"⚙", -1, &rcGear, DT_SINGLELINE | DT_VCENTER | DT_CENTER);

  SelectObject(dc, old);
  EndPaint(hwnd, &ps);
}

void StatusBar::LaunchSettings() {
  // 设置窗口与 DLL 同目录（build/tsf/settings.exe），找不到则试上一级 build\settings.exe
  wchar_t dllPath[MAX_PATH] = {};
  if (g_hInst != nullptr) {
    GetModuleFileNameW(g_hInst, dllPath, MAX_PATH);
  } else {
    GetModuleFileNameW(nullptr, dllPath, MAX_PATH);
  }
  wchar_t* slash = wcsrchr(dllPath, L'\\');
  if (slash != nullptr) *slash = L'\0';
  std::wstring exe = std::wstring(dllPath) + L"\\settings.exe";
  if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
    exe = std::wstring(dllPath) + L"\\..\\settings.exe";
  }
  STARTUPINFOW si = {};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi = {};
  if (CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                     &si, &pi)) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
}

LRESULT CALLBACK StatusBar::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  StatusBar* self = reinterpret_cast<StatusBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_PAINT:
      if (self != nullptr) {
        self->OnPaint(hwnd);
        return 0;
      }
      break;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
      if (self != nullptr) {
        const int x = GET_X_LPARAM(lParam);
        // 右侧 ⚙ 区域（92-118）
        if (x >= 92 && x <= 118) {
          self->LaunchSettings();
          return 0;
        }
      }
      break;
    }
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}
