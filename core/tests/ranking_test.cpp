#include <gtest/gtest.h>

#include "southwind/ranking/RankingEngine.h"

using sw::Candidate;
using sw::ranking::RankingEngine;

TEST(RankingEngine, SortsByFrequencyDesc) {
  std::vector<Candidate> cands = {
      {"拟", "ni", 50},
      {"你", "ni", 800},
      {"泥", "ni", 30},
  };
  RankingEngine::Rank(cands);
  ASSERT_EQ(cands.size(), 3u);
  EXPECT_EQ(cands[0].word, "你");
  EXPECT_EQ(cands[1].word, "拟");
  EXPECT_EQ(cands[2].word, "泥");
}

TEST(RankingEngine, StableForEqualFrequency) {
  std::vector<Candidate> cands = {
      {"好", "hao", 100},
      {"号", "hao", 100},
  };
  RankingEngine::Rank(cands);
  EXPECT_EQ(cands[0].word, "好");  // 同频保持输入相对顺序
}

TEST(RankingEngine, EmptyInputOk) {
  std::vector<Candidate> cands;
  RankingEngine::Rank(cands);
  EXPECT_TRUE(cands.empty());
}
