#pragma once

#include <string>
#include <utility>
#include <vector>

namespace sw::convert {

// U 模式拆字：u 开头，用部首读音/笔画组合查询生僻字。
// 例：u f zhu -> 猪（f=反犬旁 + zhu）；u 1234 -> 笔画组合。
// 与 TSF 解耦，纯 C++17。
class UConverter {
 public:
  struct Result {
    std::string word;
    std::string desc;  // 说明（如 "反犬旁+者"）
  };

  // body 为去掉 u 后的串（如 "fzhu" / "1234" / "xi"）
  static std::vector<Result> Convert(const std::string& body);
};

// 符号分类表：输入 fh 后按分类浏览
struct SymbolCategory {
  const char* name;
  const char* symbols;
};
const std::vector<SymbolCategory>& SymbolCategories();

// 快捷短语：输入 jk 后列出常用短语
const std::vector<std::string>& QuickPhrases();

}  // namespace sw::convert
