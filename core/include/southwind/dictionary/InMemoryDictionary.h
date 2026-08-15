#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "southwind/dictionary/Dictionary.h"

namespace sw::dict {

// 内存词库（MVP 实现；Phase 2 以 SqliteDictionary 替换）
class InMemoryDictionary : public Dictionary {
 public:
  explicit InMemoryDictionary(std::vector<WordEntry> entries);
  explicit InMemoryDictionary(const std::string& csv_path);

  std::vector<WordEntry> Lookup(const std::string& syllable_seq) const override;
  std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix) const override;

  // 从 CSV（UTF-8，字段：word,pinyin,frequency,type；# 开头为注释）加载词条
  static std::vector<WordEntry> LoadFromCsv(const std::string& path);

 private:
  std::unordered_map<std::string, std::vector<WordEntry>> exact_;  // 音节串 -> 词条
};

}  // namespace sw::dict
