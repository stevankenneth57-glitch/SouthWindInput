#pragma once

#include <string>
#include <unordered_map>

namespace sw::freq {

// 动态词频追踪器：记录用户选过的词，查询时加权。
// 纯 C++17，持久化到 JSON 文件（用户目录，非项目目录）。
class FreqTracker {
 public:
  FreqTracker();
  ~FreqTracker();

  // 记录一次选词（词 -> 频率 +1）
  void OnSelect(const std::string& word);

  // 查询加权频率（基础 freq 上叠加用户词频）
  int EffectiveFrequency(const std::string& word, int baseFreq) const;

  // 用户词频（无记录返回 0）
  int UserFrequency(const std::string& word) const;

  // 显式保存/加载（构造时自动加载，析构时自动保存）
  void Save();
  void Load();

  // 数据文件路径（如 %APPDATA%/SouthWindInput/user_freq.json）
  static std::string DefaultPath();

 private:
  std::unordered_map<std::string, int> freq_;
  std::string path_;
  bool dirty_ = false;
};

}  // namespace sw::freq
