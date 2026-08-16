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
  // limit：最多返回条数（0 = 不限）；内部按词频降序取 top（避免全量排序）
  virtual std::vector<WordEntry> LookupPrefix(const std::string& syllable_prefix,
                                              size_t limit = 0) const = 0;

  // 首字母（简拼）前缀匹配：pinyin 首字母序列（"ni hao" → "nh"）以 initials 开头
  // 例：LookupInitialPrefix("nh") → 你好/内耗/年华…（搜狗式简拼联想）
  virtual std::vector<WordEntry> LookupInitialPrefix(const std::string& initials,
                                                     size_t limit = 0) const = 0;
};

// 二进制序列化工具（加速启动加载：73万词 CSV 解析 ~6s，bin 读取 <200ms）
// 格式：magic "SWD1" + u32 词条数 + 每词条 [u32 word_len][word][u32 py_len][py][i32 freq][u8 type_len][type]
bool SaveBinary(const std::vector<WordEntry>& entries, const std::string& path);
std::vector<WordEntry> LoadBinary(const std::string& path);

}  // namespace sw::dict
