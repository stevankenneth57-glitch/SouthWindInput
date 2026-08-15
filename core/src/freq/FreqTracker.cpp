#include "southwind/freq/FreqTracker.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace sw::freq {

FreqTracker::FreqTracker() {
  path_ = DefaultPath();
  Load();
}

FreqTracker::~FreqTracker() {
  if (dirty_) Save();
}

std::string FreqTracker::DefaultPath() {
#ifdef _WIN32
  wchar_t buf[MAX_PATH] = {};
  if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf))) {
    std::wstring dir = buf;
    // 确保目录存在
    std::wstring full = dir + L"\\SouthWindInput";
    CreateDirectoryW(full.c_str(), nullptr);
    // 转 UTF-8
    int n = WideCharToMultiByte(CP_UTF8, 0, full.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n > 0) {
      std::string out(n - 1, '\0');
      WideCharToMultiByte(CP_UTF8, 0, full.c_str(), -1, &out[0], n, nullptr, nullptr);
      return out + "\\user_freq.json";
    }
  }
  return "user_freq.json";  // 兜底：当前目录
#else
  return "user_freq.json";
#endif
}

void FreqTracker::OnSelect(const std::string& word) {
  if (word.empty()) return;
  freq_[word] += 1;
  dirty_ = true;
}

int FreqTracker::UserFrequency(const std::string& word) const {
  auto it = freq_.find(word);
  return it == freq_.end() ? 0 : it->second;
}

int FreqTracker::EffectiveFrequency(const std::string& word, int baseFreq) const {
  return baseFreq + UserFrequency(word) * 50;  // 每次选词 +50 权重
}

void FreqTracker::Save() {
  if (path_.empty()) return;
  std::ofstream f(path_, std::ios::trunc);
  if (!f) return;
  f << "{\n";
  bool first = true;
  for (const auto& [word, cnt] : freq_) {
    if (!first) f << ",\n";
    first = false;
    // 简单 JSON 转义（词里一般无特殊字符，稳妥起见转义引号和反斜杠）
    std::string w = word;
    std::string esc;
    for (char c : w) {
      if (c == '"' || c == '\\') {
        esc += '\\';
      }
      esc += c;
    }
    f << "  \"" << esc << "\": " << cnt;
  }
  f << "\n}\n";
  dirty_ = false;
}

void FreqTracker::Load() {
  if (path_.empty()) return;
  std::ifstream f(path_);
  if (!f) return;
  std::stringstream ss;
  ss << f.rdbuf();
  std::string content = ss.str();

  // 极简 JSON 解析：{"word": 123, "word2": 45}
  size_t i = 0;
  while (i < content.size()) {
    // 找 "
    size_t q1 = content.find('"', i);
    if (q1 == std::string::npos) break;
    size_t q2 = content.find('"', q1 + 1);
    if (q2 == std::string::npos) break;
    std::string word = content.substr(q1 + 1, q2 - q1 - 1);
    // 找数字
    size_t colon = content.find(':', q2);
    if (colon == std::string::npos) break;
    size_t numStart = colon + 1;
    while (numStart < content.size() && (content[numStart] == ' ' || content[numStart] == '\t' ||
                                         content[numStart] == '\r' || content[numStart] == '\n'))
      ++numStart;
    size_t numEnd = numStart;
    while (numEnd < content.size() && content[numEnd] >= '0' && content[numEnd] <= '9') ++numEnd;
    if (numEnd > numStart) {
      freq_[word] = std::atoi(content.substr(numStart, numEnd - numStart).c_str());
    }
    i = numEnd;
  }
  dirty_ = false;
}

}  // namespace sw::freq
