#pragma once

#include <cstddef>
#include <functional>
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
  // page/limit 支持分页：第 0 页为最匹配的词，offset = page * limit
  // freq（可选）：动态词频回调，返回词的加权频率（nullptr 则用词条基础频率）
  using FreqFn = std::function<int(const std::string& word, int baseFreq)>;
  std::vector<Candidate> Query(const std::string& syllable_seq, size_t limit = 10,
                               size_t page = 0, const FreqFn& freq = nullptr) const;

 private:
  const dict::Dictionary& dict_;
};

}  // namespace sw::candidate
