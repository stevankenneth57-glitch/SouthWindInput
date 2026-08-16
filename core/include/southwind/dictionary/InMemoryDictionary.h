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
  // 前缀匹配：pinyin 以 syllable_prefix 开头（按音节边界）
  // limit：最多返回条数（0 = 不限）；内部按词频降序取 top
  std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix,
                                      size_t limit = 0) const override;

  // 从 CSV（UTF-8，字段：word,pinyin,frequency,type；# 开头为注释）加载词条
  static std::vector<WordEntry> LoadFromCsv(const std::string& path);

 private:
  std::unordered_map<std::string, std::vector<WordEntry>> exact_;  // 音节串 -> 词条
  // 首音节索引：首音节 -> 该首音节下的 key 列表（LookupPrefix 加速，避免全表扫描）
  std::unordered_map<std::string, std::vector<std::string>> first_syl_keys_;
};

}  // namespace sw::dict
