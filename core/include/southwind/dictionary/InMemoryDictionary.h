#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "southwind/dictionary/Dictionary.h"

namespace sw::dict {

// 内存词库：排序数组 + 二分查找（加载快，无需哈希表构建）
// - entries_ 按 (pinyin, word) 排序，Lookup 用 lower_bound
// - 同一 pinyin 的词条连续存放
class InMemoryDictionary : public Dictionary {
 public:
  // 通用构造：内部排序（用于 CSV/测试）
  explicit InMemoryDictionary(std::vector<WordEntry> entries);
  explicit InMemoryDictionary(const std::string& csv_path);

  // 从已排序的 entries 构造（bin 加载路径，跳过排序）
  static std::shared_ptr<InMemoryDictionary> FromSorted(std::vector<WordEntry> entries);

  std::vector<WordEntry> Lookup(const std::string& syllable_seq) const override;
  // 前缀匹配：pinyin 以 syllable_prefix 开头（按音节边界）
  // limit：最多返回条数（0 = 不限）；内部按词频降序取 top
  std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix,
                                      size_t limit = 0) const override;

  // 简拼前缀匹配：pinyin 首字母序列以 initials 开头（搜狗式首字母联想）
  std::vector<WordEntry> LookupInitialPrefix(const std::string& initials,
                                             size_t limit = 0) const override;

  // 从 CSV（UTF-8，字段：word,pinyin,frequency,type；# 开头为注释）加载词条
  static std::vector<WordEntry> LoadFromCsv(const std::string& path);

 private:
  InMemoryDictionary(std::vector<WordEntry> entries, bool already_sorted);
  void Sort();
  void BuildInitialIndex();
  static std::string InitialsOf(const std::string& pinyin);

  // 按 pinyin 升序排序的词条（同 pinyin 内按词频降序）
  std::vector<WordEntry> sorted_;
  // 简拼索引：(首字母序列, sorted_ 下标)，按首字母序列升序
  std::vector<std::pair<std::string, size_t>> initial_index_;
};

}  // namespace sw::dict
