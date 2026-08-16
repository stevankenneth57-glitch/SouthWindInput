#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "southwind/convert/UConverter.h"
#include "southwind/convert/VConverter.h"
#include "southwind/freq/FreqTracker.h"

using sw::convert::UConverter;
using sw::convert::VConverter;

// ---- V 模式 ----

TEST(VConverter, PureNumberUpper) {
  EXPECT_EQ(VConverter::NumberToUpperCn(123), "壹佰贰拾叁");
  EXPECT_EQ(VConverter::NumberToUpperCn(10), "壹拾");
  EXPECT_EQ(VConverter::NumberToUpperCn(10000), "壹万");
  EXPECT_EQ(VConverter::NumberToUpperCn(10001), "壹万零壹");
  EXPECT_EQ(VConverter::NumberToUpperCn(0), "零");
}

TEST(VConverter, PureNumberConvert) {
  auto r = VConverter::Convert("123");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "壹佰贰拾叁");
  EXPECT_EQ(r[0].desc, "大写");
  // 朗读
  bool hasRead = false;
  for (auto& x : r)
    if (x.desc == "朗读") hasRead = true;
  EXPECT_TRUE(hasRead);
}

TEST(VConverter, MoneyConvert) {
  auto r = VConverter::Convert("123.45");
  ASSERT_FALSE(r.empty());
  // 搜狗习惯：口语大写第一（一百二十三元四角五分）
  EXPECT_EQ(r[0].word, "一百二十三元四角五分");
  EXPECT_EQ(r[0].desc, "人民币大写");
  // 财务大写第二
  EXPECT_EQ(r[1].word, "壹佰贰拾叁元肆角伍分");
}

TEST(VConverter, MoneyConvertWhole) {
  auto r = VConverter::Convert("100");
  ASSERT_FALSE(r.empty());
  // 100 会被当纯数字处理，但应仍给出大写
  EXPECT_EQ(r[0].word, "壹佰");
}

TEST(VConverter, DateConvert) {
  auto r = VConverter::Convert("2024-8-16");
  ASSERT_FALSE(r.empty());
  // 搜狗习惯：数字日期带星期第一（2024-8-16 = 星期五）
  EXPECT_EQ(r[0].word, "2024年8月16日(星期五)");
  EXPECT_EQ(r[0].desc, "数字日期");
  // 中文日期第二
  EXPECT_EQ(r[1].word, "二〇二四年八月十六日");
}

TEST(VConverter, DateConvertSlash) {
  auto r = VConverter::Convert("2024/8/16");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "2024年8月16日(星期五)");
  EXPECT_EQ(r[1].word, "二〇二四年八月十六日");
}

TEST(VConverter, Calc) {
  auto r = VConverter::Convert("12*3=");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "36");
  EXPECT_EQ(r[0].desc, "计算结果");
}

TEST(VConverter, CalcDecimals) {
  auto r = VConverter::Convert("3/5=");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "0.6");
}

TEST(VConverter, EmptyBody) {
  EXPECT_TRUE(VConverter::Convert("").empty());
  EXPECT_TRUE(VConverter::Convert("   ").empty());
}

// ---- U 模式 ----

TEST(UConverter, RadicalChar) {
  auto r = UConverter::Convert("fzhu");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "猪");
}

TEST(UConverter, StrokeQuery) {
  auto r = UConverter::Convert("1234");
  ASSERT_FALSE(r.empty());
  EXPECT_EQ(r[0].word, "丰");
}

TEST(UConverter, PurePinyinFallback) {
  // 纯拼音不匹配部首表 -> 空，交给拼音引擎
  EXPECT_TRUE(UConverter::Convert("zhu").empty());
}

// ---- 符号 ----

TEST(Symbols, Categories) {
  const auto& cats = sw::convert::SymbolCategories();
  ASSERT_FALSE(cats.empty());
  EXPECT_EQ(std::string(cats[0].name), "标点");
  EXPECT_NE(std::string(cats[0].symbols).find('，'), std::string::npos);
}

// ---- 快捷短语 ----

TEST(Phrases, NonEmpty) {
  const auto& p = sw::convert::QuickPhrases();
  ASSERT_FALSE(p.empty());
  EXPECT_FALSE(p[0].empty());
}

// ---- 动态词频 ----

namespace {
std::string TestFreqPath() {
  // 每次测试用独立临时路径，避免共享 DefaultPath 文件污染
  return "test_user_freq_" + std::to_string(static_cast<unsigned long long>(
                                 std::chrono::high_resolution_clock::now()
                                     .time_since_epoch()
                                     .count())) +
         ".json";
}
}  // namespace

TEST(FreqTracker, Effective) {
  sw::freq::FreqTracker ft(TestFreqPath());
  EXPECT_EQ(ft.UserFrequency("测试"), 0);
  ft.OnSelect("测试", "ce shi");
  ft.OnSelect("测试", "ce shi");
  EXPECT_EQ(ft.UserFrequency("测试"), 2);
  EXPECT_EQ(ft.EffectiveFrequency("测试", 500), 500 + 2 * 200);
}

TEST(FreqTracker, UserWordCompose) {
  sw::freq::FreqTracker ft(TestFreqPath());
  // 连续上屏「内网」+「通」-> 自造词「内网通」
  ft.OnSelect("内网", "nei wang");
  ft.OnSelect("通", "tong");
  const auto& uw = ft.UserWords();
  bool found = false;
  for (const auto& w : uw) {
    if (w.word == "内网通" && w.pinyin == "nei wang tong") found = true;
  }
  EXPECT_TRUE(found);
}

TEST(FreqTracker, PersistRoundtrip) {
  sw::freq::FreqTracker ft(TestFreqPath());
  ft.OnSelect("你好", "ni hao");
  EXPECT_GE(ft.UserFrequency("你好"), 1);
}
