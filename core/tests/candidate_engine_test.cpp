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
  // 多音节未完成输入：前缀补足（"ni h" 匹配 你好/你好呀）
  auto cands = eng.Query("ni h", 10);
  bool has_nihao = false;
  for (const auto& c : cands) {
    if (c.word == "你好") has_nihao = true;
  }
  EXPECT_TRUE(has_nihao);
  // 单音节完整输入：不出多字词（搜狗行为：单音节候选以单字为主）
  auto cands2 = eng.Query("ni", 10);
  bool has_nihao2 = false;
  for (const auto& c : cands2) {
    if (c.word == "你好") has_nihao2 = true;
  }
  EXPECT_FALSE(has_nihao2);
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

// 简拼：首字母序列匹配（搜狗式联想）
TEST(CandidateEngine, InitialsMatchPhrase) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  // "nh" 不是合法音节串，应走简拼：你好(nh)/您好(nh)
  auto cands = eng.Query("nh", 10);
  ASSERT_FALSE(cands.empty());
  EXPECT_EQ(cands[0].word, "您好");  // 600 高于 你好(500)
  bool has_nihao = false;
  for (const auto& c : cands) {
    if (c.word == "你好") has_nihao = true;
  }
  EXPECT_TRUE(has_nihao);
}

// 简拼：单字母输入（非合法音节）全部走简拼，按词频排序
TEST(CandidateEngine, InitialsSingleLetterSorted) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("n", 10);
  ASSERT_FALSE(cands.empty());
  // "n" 不是合法音节 → 全拼前缀为空，简拼组按词频降序：你(800) 您好(600) 你好(500)…
  EXPECT_EQ(cands[0].word, "你");
  bool has_nihao = false, has_ninhao = false, has_nihaoya = false;
  for (size_t i = 0; i < cands.size(); ++i) {
    if (cands[i].word == "你好") has_nihao = true;
    if (cands[i].word == "您好") has_ninhao = true;
    if (cands[i].word == "你好呀") has_nihaoya = true;
  }
  EXPECT_TRUE(has_nihao && has_ninhao && has_nihaoya);
}

// 简拼去重：同一词条全拼+简拼同时命中只保留一次
TEST(CandidateEngine, InitialsDedup) {
  InMemoryDictionary dict(MakeDict());
  CandidateEngine eng(dict);
  auto cands = eng.Query("n", 10);
  int ni_count = 0;
  for (const auto& c : cands) {
    if (c.word == "你") ni_count++;
  }
  EXPECT_EQ(ni_count, 1);  // 你 全拼命中后简拼不再重复
}
