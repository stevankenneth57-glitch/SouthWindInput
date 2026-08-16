#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace sw::freq {

struct UserWord {
  std::string word;
  std::string pinyin;
  int freq = 0;
};

// 动态词频 + 自造词追踪器：
// - 记录用户选过的词，查询时加权（动态词频）
// - 连续上屏的词自动拼接成新词（词组记忆：内网+通 -> 内网通）
// 纯 C++17，持久化到 JSON 文件（用户目录，非项目目录）。
class FreqTracker {
 public:
  FreqTracker();
  explicit FreqTracker(const std::string& custom_path);  // 测试/自定义路径
  ~FreqTracker();

  // 记录一次选词（词 -> 频率 +1；附带拼音供自造词拼接）
  void OnSelect(const std::string& word, const std::string& pinyin);

  // 查询加权频率（基础 freq 上叠加用户词频）
  int EffectiveFrequency(const std::string& word, int baseFreq) const;

  // 用户词频（无记录返回 0）
  int UserFrequency(const std::string& word) const;

  // 自造词列表（用户连续输入组合出的新词）
  const std::vector<UserWord>& UserWords() const { return user_words_; }

  // 显式保存/加载（构造时自动加载，析构时自动保存）
  void Save();
  void Load();

  // 数据文件路径（如 %APPDATA%/SouthWindInput/user_freq.json）
  static std::string DefaultPath();

 private:
  // 自造词拼接：上次上屏词 + 本次选词，若拼接结果非空且不在基础词库，则记为新词
  void MaybeComposeUserWord(const std::string& prev_word, const std::string& prev_py,
                            const std::string& cur_word, const std::string& cur_py);

  std::unordered_map<std::string, int> freq_;   // 词 -> 用户选择次数
  std::vector<UserWord> user_words_;            // 自造词
  std::string prev_word_;                       // 上次上屏的词（自造词拼接用）
  std::string prev_pinyin_;
  std::string path_;
  bool dirty_ = false;
};

}  // namespace sw::freq
