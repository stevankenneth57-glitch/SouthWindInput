#include <gtest/gtest.h>
#include "southwind/pinyin/PinyinParser.h"

using sw::pinyin::PinyinParser;

TEST(PinyinParser, SegmentsNihao) {
  PinyinParser p;
  auto seg = p.Parse("nihao");
  ASSERT_EQ(seg.size(), 2u);
  EXPECT_EQ(seg[0].raw, "ni");
  EXPECT_EQ(seg[1].raw, "hao");
}

TEST(PinyinParser, SegmentsWoaibeijing) {
  PinyinParser p;
  auto seg = p.Parse("woaibeijing");
  ASSERT_EQ(seg.size(), 4u);
  EXPECT_EQ(seg[0].raw, "wo");
  EXPECT_EQ(seg[1].raw, "ai");
  EXPECT_EQ(seg[2].raw, "bei");
  EXPECT_EQ(seg[3].raw, "jing");
}

TEST(PinyinParser, PrefersLongestSyllable) {
  PinyinParser p;
  auto seg = p.Parse("jian");
  ASSERT_EQ(seg.size(), 1u);  // 整音节优先，不拆 ji+an
  EXPECT_EQ(seg[0].raw, "jian");
}

TEST(PinyinParser, LongestSyllableShuang) {
  PinyinParser p;
  auto seg = p.Parse("shuang");
  ASSERT_EQ(seg.size(), 1u);
  EXPECT_EQ(seg[0].raw, "shuang");
}

TEST(PinyinParser, EmptyInputReturnsEmpty) {
  PinyinParser p;
  EXPECT_TRUE(p.Parse("").empty());
}

TEST(PinyinParser, InvalidCharBecomesIncompleteBlock) {
  PinyinParser p;
  // 单字母 z 不是合法音节：作为「未完成音节块」保留（供候选引擎前缀匹配）
  auto seg = p.Parse("z");
  ASSERT_EQ(seg.size(), 1u);
  EXPECT_EQ(seg[0].raw, "z");
}

TEST(PinyinParser, TrailingIncompleteBlock) {
  PinyinParser p;
  // yib：yi 是合法音节，b 是未完成块（不能丢弃，否则 yiban 前缀匹配失效）
  auto seg = p.Parse("yib");
  ASSERT_EQ(seg.size(), 2u);
  EXPECT_EQ(seg[0].raw, "yi");
  EXPECT_EQ(seg[1].raw, "b");
}

TEST(PinyinParser, AmbiguityFlag) {
  PinyinParser p;
  auto seg = p.Parse("xian");  // xi+an 也可，应标记歧义
  ASSERT_EQ(seg.size(), 1u);
  EXPECT_EQ(seg[0].raw, "xian");
  EXPECT_TRUE(seg[0].ambiguous);
}
