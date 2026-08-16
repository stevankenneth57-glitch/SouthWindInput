// 候选窗演示/自检：显示候选列表 2 秒，模拟鼠标点击第 3 行，验证回调
#include <windows.h>

#include <iostream>
#include <vector>

#include "CandidateWindow.h"

int wmain() {
  // 模拟点击回调
  int selectedIndex = -1;

  CandidateWindow cw;
  cw.SetSelectCallback([&](int index) { selectedIndex = index; });

  std::vector<sw::Candidate> cands = {
      {"你好", "ni hao", 500},
      {"你", "ni", 800},
      {"您好", "nin hao", 600},
      {"拟", "ni", 50},
      {"泥", "ni", 30},
  };
  cw.Show(cands, 0, {100, 100});
  std::cout << "candidate window visible: " << cw.IsVisible()
            << " hwnd=" << (void*)cw.GetHwnd() << std::endl;

  // 消息循环 2 秒（窗口绘制需要）
  MSG msg{};
  const DWORD t0 = GetTickCount();
  while (GetTickCount() - t0 < 2000) {
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
    Sleep(10);
  }

  // 模拟点击第 3 行（index 2 = 您好）：y = 2 * 24 + 12
  if (cw.GetHwnd() != nullptr) {
    SendMessageW(cw.GetHwnd(), WM_LBUTTONDOWN, 0, MAKELPARAM(5, 2 * 24 + 12));
  }

  std::cout << "selected index: " << selectedIndex << std::endl;
  cw.Hide();
  return selectedIndex == 2 ? 0 : 1;
}
