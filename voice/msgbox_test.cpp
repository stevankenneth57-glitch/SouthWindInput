// 最小 MessageBox 验证：WINDOWS 子系统 + wWinMain 后台启动
#define NOMINMAX
#include <windows.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  MessageBoxW(nullptr, L"settings-exe test: click OK", L"test", MB_OK);
  return 0;
}
