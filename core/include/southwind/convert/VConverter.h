#pragma once

#include <string>
#include <vector>

namespace sw::convert {

// V 模式转换器：v 开头的输入做数字/日期/算式转换。
// 与 TSF 解耦，纯 C++17，可直接单测。
class VConverter {
 public:
  struct Result {
    std::string word;     // 上屏文本
    std::string desc;     // 候选副标注（如"大写"/"人民币"）
  };

  // 输入为 v 开头（不含 v 本身，即去掉 v 后的剩余串）
  // 返回转换候选列表（可能为空 = 不是可转换的 V 模式输入）
  static std::vector<Result> Convert(const std::string& body);

  // 工具：数字转中文大写（如 123 -> 壹佰贰拾叁）
  static std::string NumberToUpperCn(long long n);

  // 工具：金额转人民币大写（如 123.45 -> 壹佰贰拾叁元肆角伍分）
  static std::string MoneyToUpperCn(double v);

  // 工具：金额转口语大写（搜狗 V 模式默认格式，如 12.5 -> 一十二元五角）
  static std::string MoneyToSpokenCn(double v);

  // 工具：日期数字转中文（如 2024-8-16 -> 二〇二四年八月十六日）
  static std::string DateToUpperCn(int y, int m, int d);
};

}  // namespace sw::convert
