// 最小 Win32 窗口测试：验证后台启动时窗口/消息循环是否正常
#define NOMINMAX
#include <windows.h>
#include <cstdio>

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM, LPARAM) {
  switch (msg) {
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(hwnd, msg, 0, 0);
  }
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
  FILE* dbg = nullptr;
  fopen_s(&dbg, "C:\\Users\\Administrator\\Documents\\SouthWindInput\\build\\minwin_dbg.log",
          "wb");
  auto log = [&](const char* s) {
    if (dbg) { fwrite(s, 1, strlen(s), dbg); fflush(dbg); }
  };
  log("0 start\n");
  {
    char buf[128];
    sprintf_s(buf, "0a hInst=%p\n", hInst);
    log(buf);
  }
  WNDCLASSW wc = {};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.lpszClassName = L"MinWinTest";
  if (!RegisterClassW(&wc)) {
    char buf[128];
    sprintf_s(buf, "1 reg fail err=%lu\n", GetLastError());
    log(buf);
    fclose(dbg);
    return 1;
  }
  log("1 reg ok\n");
  HWND hwnd = CreateWindowExW(0, L"MinWinTest", L"test", WS_OVERLAPPEDWINDOW,
                              CW_USEDEFAULT, CW_USEDEFAULT, 200, 100, nullptr, nullptr,
                              hInst, nullptr);
  if (!hwnd) {
    char buf[128];
    sprintf_s(buf, "2 create fail err=%lu\n", GetLastError());
    log(buf);
    fclose(dbg);
    return 1;
  }
  log("2 create ok\n");
  ShowWindow(hwnd, SW_SHOW);
  log("3 shown\n");
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  log("4 loop exit\n");
  fclose(dbg);
  return 0;
}
