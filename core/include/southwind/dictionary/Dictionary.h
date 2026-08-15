#pragma once

#include <string>
#include <vector>

namespace sw::dict {

// 词条
struct WordEntry {
  std::string word;       // 汉字词条，如 "你好"
  std::string pinyin;     // 空格分隔音节串，如 "ni hao"
  int frequency = 0;      // 基础词频
  std::string type;       // common / industry / user ...
};

// 词库抽象接口（Phase 2 提供 SQLite 实现）
class Dictionary {
 public:
  virtual ~Dictionary() = default;

  // 精确匹配：pinyin 与 syllable_seq（空格分隔）完全一致
  virtual std::vector<WordEntry> Lookup(const std::string& syllable_seq) const = 0;

  // 前缀匹配：pinyin 以 syllable_prefix 开头（按音节边界）
  virtual std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix) const = 0;
};

}  // namespace sw::dict
