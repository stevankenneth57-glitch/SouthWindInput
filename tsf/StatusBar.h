#pragma once

#include <windows.h>

#include <string>

// 输入法状态条（仿搜狗最小工具条）：
// 显示 中/英 + 全/半角 + ⚙ 设置入口，置顶小窗，不抢焦点。
class StatusBar {
 public:
  StatusBar() = default;
  ~StatusBar();

  // 创建窗口（惰性）
  HWND Create(HINSTANCE hInst);

  // 更新并显示状态。chinese=true 显示「中」；fullWidth=true 显示「全」
  void Show(bool chinese, bool fullWidth);
  void Hide();
  bool IsVisible() const { return m_visible; }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
  void OnPaint(HWND hwnd);
  // 点击右侧 ⚙ 区域：启动同目录 settings.exe（设置窗口）
  void LaunchSettings();

  HWND m_hwnd = nullptr;
  bool m_visible = false;
  bool m_chinese = true;
  bool m_fullWidth = false;
  HFONT m_font = nullptr;
};
