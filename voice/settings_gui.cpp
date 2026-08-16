// 南风输入法 · 设置窗口（settings.exe）
// 可配置：语音输入热键（按住说话，全局生效）
// 存储：%APPDATA%\SouthWindInput\settings.json
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>

#include "settings_util.h"

#pragma comment(lib, "shell32.lib")

namespace {

const wchar_t* kTitle = L"南风输入法 · 设置";

struct HotkeyOption {
  const char* name;  // settings.json 中的值
  const wchar_t* label;
};

const HotkeyOption kHotkeys[] = {
    {"F8", L"F8（推荐）"},
    {"F9", L"F9"},
    {"Insert", L"Insert"},
    {"Scroll Lock", L"Scroll Lock"},
    {"F1", L"F1"},
};

HWND g_radios[5] = {};
HWND g_saveBtn = nullptr;
std::string g_current;  // 当前选中

void CenterWindow(HWND hwnd) {
  RECT rc{};
  GetWindowRect(hwnd, &rc);
  const int w = rc.right - rc.left, h = rc.bottom - rc.top;
  const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
  SetWindowPos(hwnd, nullptr, (sw - w) / 2, (sh - h) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void LoadCurrent() {
  g_current = sw_settings::LoadVoiceHotkey();
}

// 保存并关闭
void DoSave(HWND hwnd) {
  for (int i = 0; i < 5; ++i) {
    if (SendMessageW(g_radios[i], BM_GETCHECK, 0, 0) == BST_CHECKED) {
      g_current = kHotkeys[i].name;
      break;
    }
  }
  const wchar_t* label = L"";
  for (int i = 0; i < 5; ++i) {
    if (g_current == kHotkeys[i].name) {
      label = kHotkeys[i].label;
      break;
    }
  }
  if (sw_settings::SaveVoiceHotkey(g_current)) {
    MessageBoxW(hwnd, (L"已保存，语音热键 = " + std::wstring(label) +
                       L"\n下次启动 voice_ptt 生效。").c_str(),
                L"南风输入法", MB_OK | MB_ICONINFORMATION);
  } else {
    MessageBoxW(hwnd, L"保存失败（检查 %APPDATA% 目录权限）", L"南风输入法",
                MB_OK | MB_ICONERROR);
  }
  DestroyWindow(hwnd);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
    case WM_COMMAND:
      if (LOWORD(wParam) == 1) {  // 保存
        DoSave(hwnd);
        return 0;
      }
      if (LOWORD(wParam) == 2) {  // 取消
        DestroyWindow(hwnd);
        return 0;
      }
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
  LoadCurrent();

  WNDCLASSW wc = {};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = L"SouthWindSettings";
  RegisterClassW(&wc);

  const int W = 320, H = 320;
  HWND hwnd = CreateWindowExW(0, L"SouthWindSettings", kTitle, WS_OVERLAPPED | WS_CAPTION |
                                 WS_SYSMENU | WS_MINIMIZEBOX,
                              CW_USEDEFAULT, CW_USEDEFAULT, W, H, nullptr, nullptr, hInst,
                              nullptr);
  if (!hwnd) return 1;

  HFONT font = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

  // 标题
  CreateWindowExW(0, L"STATIC", L"语音输入热键（按住说话，全局生效）", WS_CHILD | WS_VISIBLE,
                  16, 14, 288, 22, hwnd, nullptr, hInst, nullptr);
  // 单选按钮组
  int sel = 0;
  for (int i = 0; i < 5; ++i) {
    if (g_current == kHotkeys[i].name) sel = i;
  }
  for (int i = 0; i < 5; ++i) {
    g_radios[i] = CreateWindowExW(0, L"BUTTON", kHotkeys[i].label,
                                  WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON, 24,
                                  46 + i * 30, 200, 24, hwnd, nullptr, hInst, nullptr);
    SendMessageW(g_radios[i], WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    if (i == sel) SendMessageW(g_radios[i], BM_SETCHECK, BST_CHECKED, 0);
  }
  // 提示
  CreateWindowExW(0, L"STATIC", L"推荐 F8：浏览器/记事本均不占用", WS_CHILD | WS_VISIBLE,
                  24, 200, 270, 20, hwnd, nullptr, hInst, nullptr);
  // 按钮
  g_saveBtn = CreateWindowExW(0, L"BUTTON", L"保存设置", WS_CHILD | WS_VISIBLE |
                              BS_DEFPUSHBUTTON, 96, 236, 96, 30, hwnd, (HMENU)1, hInst,
                              nullptr);
  CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE, 200, 236, 96, 30, hwnd,
                  (HMENU)2, hInst, nullptr);
  for (HWND h : g_radios) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  SendMessageW(g_saveBtn, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

  CenterWindow(hwnd);
  ShowWindow(hwnd, SW_SHOW);

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  DeleteObject(font);
  return 0;
}
