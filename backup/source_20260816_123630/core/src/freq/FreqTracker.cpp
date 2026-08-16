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
  // 加载后不继承历史上屏词（自造词拼接只从本次会话的连续上屏开始）
  prev_word_.clear();
  prev_pinyin_.clear();
}

FreqTracker::FreqTracker(const std::string& custom_path) : path_(custom_path) {
  Load();
  prev_word_.clear();
  prev_pinyin_.clear();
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

void FreqTracker::OnSelect(const std::string& word, const std::string& pinyin) {
  if (word.empty()) return;
  freq_[word] += 1;
  dirty_ = true;

  // 自造词拼接：上次上屏词 + 本次选词
  MaybeComposeUserWord(prev_word_, prev_pinyin_, word, pinyin);
  prev_word_ = word;
  prev_pinyin_ = pinyin;
}

void FreqTracker::MaybeComposeUserWord(const std::string& prev_word, const std::string& prev_py,
                                       const std::string& cur_word, const std::string& cur_py) {
  // 需要前一个词（1-3 字）和当前词都非空，且都是纯中文
  if (prev_word.empty() || cur_word.empty() || prev_py.empty() || cur_py.empty()) return;
  const auto isCn = [](const std::string& s) {
    for (unsigned char c : s) {
      if (c < 0x80) return false;  // 含 ASCII = 非纯中文
    }
    return true;
  };
  if (!isCn(prev_word) || !isCn(cur_word)) return;
  // 字数 = 字节数 / 3（UTF-8 汉字 3 字节）
  const size_t prev_chars = prev_word.size() / 3;
  const size_t cur_chars = cur_word.size() / 3;
  if (prev_chars == 0 || cur_chars == 0 || prev_chars > 3 || cur_chars > 3) return;
  // 同一词重复上屏（你好+你好）不拼接；prev 已含 cur（内网+内）不拼接
  if (prev_word == cur_word) return;
  if (prev_word.find(cur_word) != std::string::npos) return;

  // 拼接词（内网 + 通 -> 内网通），限 6 字内
  std::string combined = prev_word + cur_word;
  if (combined.size() / 3 > 6) return;
  std::string combined_py = prev_py + " " + cur_py;

  // 已存在则加权
  for (auto& uw : user_words_) {
    if (uw.word == combined) {
      uw.freq += 5;
      dirty_ = true;
      return;
    }
  }
  // 新自造词
  user_words_.push_back({combined, combined_py, 10});
  dirty_ = true;
}

int FreqTracker::UserFrequency(const std::string& word) const {
  auto it = freq_.find(word);
  return it == freq_.end() ? 0 : it->second;
}

int FreqTracker::EffectiveFrequency(const std::string& word, int baseFreq) const {
  // 每次选词 +200 权重：选 3 次即可超过大部分常用词，使用越多越靠前
  return baseFreq + UserFrequency(word) * 200;
}

void FreqTracker::Save() {
  if (path_.empty()) return;
  std::ofstream f(path_, std::ios::trunc);
  if (!f) return;
  auto esc = [](const std::string& s) {
    std::string e;
    for (char c : s) {
      if (c == '"' || c == '\\') e += '\\';
      e += c;
    }
    return e;
  };
  f << "{\n";
  bool first = true;
  for (const auto& [word, cnt] : freq_) {
    if (!first) f << ",\n";
    first = false;
    f << "  \"" << esc(word) << "\": " << cnt;
  }
  // 自造词
  if (!user_words_.empty()) {
    f << ",\n  \"user_words\": [";
    bool wfirst = true;
    for (const auto& uw : user_words_) {
      if (!wfirst) f << ",";
      wfirst = false;
      f << "\n    {\"w\":\"" << esc(uw.word) << "\",\"p\":\"" << esc(uw.pinyin)
        << "\",\"f\":" << uw.freq << "}";
    }
    f << "\n  ]";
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

  // 极简 JSON 解析：{"word": 123, "word2": 45, "user_words": [{"w":"...","p":"...","f":10}]}
  size_t i = 0;
  while (i < content.size()) {
    // 找 "user_words" 段
    size_t uw = content.find("\"user_words\"", i);
    if (uw == std::string::npos) break;
    size_t arrStart = content.find('[', uw);
    if (arrStart == std::string::npos) break;
    size_t arrEnd = content.find(']', arrStart);
    if (arrEnd == std::string::npos) break;
    std::string arr = content.substr(arrStart, arrEnd - arrStart);
    // 解析 {"w":"...","p":"...","f":N}
    size_t pos = 0;
    while (pos < arr.size()) {
      size_t wq = arr.find("\"w\":\"", pos);
      if (wq == std::string::npos) break;
      size_t wEnd = arr.find('"', wq + 5);
      if (wEnd == std::string::npos) break;
      std::string w = arr.substr(wq + 5, wEnd - wq - 5);
      size_t pq = arr.find("\"p\":\"", wEnd);
      if (pq == std::string::npos) break;
      size_t pEnd = arr.find('"', pq + 5);
      if (pEnd == std::string::npos) break;
      std::string p = arr.substr(pq + 5, pEnd - pq - 5);
      size_t fq = arr.find("\"f\":", pEnd);
      size_t fEnd = (fq == std::string::npos) ? std::string::npos
                                              : arr.find_first_of(",}", fq + 4);
      int fr = 10;
      if (fq != std::string::npos && fEnd != std::string::npos) {
        fr = std::atoi(arr.substr(fq + 4, fEnd - fq - 4).c_str());
      }
      user_words_.push_back({w, p, fr});
      pos = (fEnd == std::string::npos) ? arr.size() : fEnd;
    }
    i = arrEnd + 1;
  }

  // 常规 freq 解析（跳过 user_words 段）
  i = 0;
  while (i < content.size()) {
    size_t q1 = content.find('"', i);
    if (q1 == std::string::npos) break;
    size_t q2 = content.find('"', q1 + 1);
    if (q2 == std::string::npos) break;
    std::string word = content.substr(q1 + 1, q2 - q1 - 1);
    if (word == "user_words") {
      size_t close = content.find(']', q2);
      i = (close == std::string::npos) ? content.size() : close + 1;
      continue;
    }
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
