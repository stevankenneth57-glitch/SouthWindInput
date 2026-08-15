#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "southwind/common.h"
#include "southwind/dictionary/Dictionary.h"

namespace sw::candidate {

// 候选引擎：按音节序列查询候选词
class CandidateEngine {
 public:
  explicit CandidateEngine(const dict::Dictionary& dict);

  // syllable_seq 为空格分隔的音节串（如 "ni hao"）
  // 规则：整串精确匹配优先（组内按词频降序），不足 limit 时按词频补足首音节前缀词
  std::vector<Candidate> Query(const std::string& syllable_seq, size_t limit = 10) const;

 private:
  const dict::Dictionary& dict_;
};

}  // namespace sw::candidate
