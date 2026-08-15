#include <gtest/gtest.h>

#include "southwind/candidate/CandidateEngine.h"
#include "southwind/dictionary/InMemoryDictionary.h"

using sw::dict::InMemoryDictionary;
using sw::dict::WordEntry;
using sw::candidate::CandidateEngine;

namespace {

std::vector<WordEntry> MakeDict() {
  return {
      {"你好", "ni hao", 500, "common"},
      {"你", "ni", 800, "common"},
      {"好", "hao", 700, "common"},
      {"拟", "ni", 50, "common"},
      {"泥", "ni", 30, "common"},
      {"您好", "nin hao", 600, "common"},
      {"你好呀", "ni hao ya", 200, "common"},
  };
}

}  // namespace

TEST(CandidateEngine, FindsExactPhraseFirst) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("ni hao", 10);
  ASSERT_FALSE(cands.empty());
  EXPECT_EQ(cands[0].word, "你好");  // 整串匹配优先，即使 你(800) 词频更高
}

TEST(CandidateEngine, ExactGroupSortedByFrequency) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("ni", 10);
  ASSERT_FALSE(cands.empty());
  EXPECT_EQ(cands[0].word, "你");   // 800 最高
  size_t ni_pos = 0, ni_ni_pos = 0;
  for (size_t i = 0; i < cands.size(); ++i) {
    if (cands[i].word == "你") ni_pos = i;
    if (cands[i].word == "拟") ni_ni_pos = i;
  }
  EXPECT_LT(ni_pos, ni_ni_pos);     // 你(800) 在 拟(50) 之前
}

TEST(CandidateEngine, FallsBackToPrefixWords) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("ni", 10);
  bool has_nihao = false;
  for (const auto& c : cands) {
    if (c.word == "你好") has_nihao = true;
  }
  EXPECT_TRUE(has_nihao);  // 前缀补足：你好(ni hao) 首音节为 ni
}

TEST(CandidateEngine, PrefixRespectsSyllableBoundary) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("ni", 10);
  bool has_ninhao = false;
  for (const auto& c : cands) {
    if (c.word == "您好") has_ninhao = true;
  }
  EXPECT_FALSE(has_ninhao);  // 您好(nin hao) 首音节是 nin，不应出现在 ni 前缀里
}

TEST(CandidateEngine, LimitsResults) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("ni", 3);
  EXPECT_LE(cands.size(), 3u);
}

TEST(CandidateEngine, NoMatchReturnsEmpty) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  EXPECT_TRUE(eng.Query("zhzhzh", 10).empty());
}
