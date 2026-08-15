#pragma once

#include <string>
#include <vector>

#include "southwind/common.h"

namespace sw::pinyin {

class PinyinParser {
 public:
  // 将原始拼音串（全小写 a-z）切分为音节序列；遇非法字符停止并返回已切分前缀
  std::vector<PinyinSyllable> Parse(const std::string& raw) const;

  // 判断给定串是否为合法音节
  static bool IsValidSyllable(const std::string& s);

  // 整音节是否可拆成两个连续合法音节（歧义检测，如 jian → ji+an，供后续阶段使用）
  static bool CanSplitIntoTwo(const std::string& syllable);
};

}  // namespace sw::pinyin
