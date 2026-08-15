#pragma once

#include <windows.h>

#include <functional>
#include <vector>

#include "southwind/common.h"

// 候选词窗口（Win32 自绘 popup，MVP 实现）
// 特性：跟随光标、屏幕边界钳制、数字键/↑↓/鼠标选词、不抢焦点
class CandidateWindow {
 public:
  using SelectCallback = std::function<void(int index)>;

  CandidateWindow();
  ~CandidateWindow();

  // 创建窗口（惰性：首次 Show 时创建）
  HWND Create(HINSTANCE hInst);
  void Destroy();

  void Show(const std::vector<sw::Candidate>& candidates, int selected, POINT anchor,
            const std::vector<std::string>& descs = {});
  void Hide();
  bool IsVisible() const { return m_visible; }

  void SetSelected(int index);
  void SetSelectCallback(SelectCallback cb) { m_onSelect = std::move(cb); }

  HWND GetHwnd() const { return m_hwnd; }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

  void OnPaint(HWND hwnd);
  void OnMouseClick(HWND hwnd, LPARAM lParam);
  void Layout(HWND hwnd);
  void PositionNearAnchor(HWND hwnd, POINT anchor);

  HWND m_hwnd = nullptr;
  bool m_visible = false;
  std::vector<sw::Candidate> m_candidates;
  std::vector<std::string> m_descs;  // 候选副标注（如 V 模式的"大写"）
  int m_selected = 0;
  SelectCallback m_onSelect;
  HFONT m_font = nullptr;
  int m_lineHeight = 24;  // 每行高度（px）
  int m_padding = 10;     // 左右内边距
};
