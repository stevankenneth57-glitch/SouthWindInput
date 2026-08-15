#pragma once

#include <vector>

#include "southwind/common.h"

namespace sw::ranking {

// 排序引擎：综合词频（预留用户/上下文权重）对候选排序
class RankingEngine {
 public:
  // 就地按 score 降序排序（stable：同分保持原相对顺序）
  // MVP 评分：score = 基础词频（frequency）
  // 扩展预留（Phase 3）：score = 基础词频*w1 + 用户词频*w2 + 上下文得分*w3
  static void Rank(std::vector<Candidate>& candidates);
};

}  // namespace sw::ranking
