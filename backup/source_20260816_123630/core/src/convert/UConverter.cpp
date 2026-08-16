#include "southwind/convert/UConverter.h"

#include <algorithm>
#include <cctype>
#include <map>

namespace sw::convert {
namespace {

// 部首读音表（简版：常见部首的读音首字母 + 说明）
struct Radical {
  const char* code;   // 如 "f" = 反犬旁
  const char* name;
};
const std::vector<Radical>& Radicals() {
  static const std::vector<Radical> kRadicals = {
      {"f", "反犬旁"}, {"m", "木字旁"}, {"s", "三点水"}, {"r", "日字旁"},
      {"y", "言字旁"}, {"k", "口字旁"}, {"t", "提手旁"}, {"c", "草字头"},
      {"z", "竹字头"}, {"n", "女字旁"}, {"h", "火字旁"}, {"j", "金字旁"},
      {"w", "王字旁"}, {"x", "心字底"}, {"b", "病字头"}, {"g", "广字头"},
  };
  return kRadicals;
}

// 常见拆字表：code+读音 -> 候选字。实际可扩展为词库文件。
const std::map<std::string, std::vector<std::pair<const char*, const char*>>>&
RadicalCharMap() {
  static const std::map<std::string, std::vector<std::pair<const char*, const char*>>> kMap = {
      {"fzhu", {{"猪", "反犬旁+者"}}},
      {"fquan", {{"犬", "反犬旁+犬"}}},
      {"fma", {{"马", "反犬旁+马"}}},
      {"mli", {{"梨", "木字旁+利"}}},
      {"mtao", {{"桃", "木字旁+兆"}}},
      {"mxing", {{"杏", "木字旁+口"}}},
      {"sfa", {{"法", "三点水+去"}}},
      {"sjiang", {{"江", "三点水+工"}}},
      {"shai", {{"海", "三点水+每"}}},
      {"rri", {{"日", "日字旁+日"}}},
      {"yyu", {{"语", "言字旁+吾"}}},
      {"kshi", {{"吃", "口字旁+乞"}}},
      {"thua", {{"花", "草字头+化"}}},
      {"zgu", {{"箍", "竹字头+箍"}}},
      {"nhao", {{"好", "女字旁+子"}}},
      {"jzhuo", {{"桌", "金字旁+卓"}}},
      {"bjia", {{"家", "宝盖头+豕"}}},
  };
  return kMap;
}

// 笔画数查询：1=横 2=竖 3=撇 4=捺/点 5=折
const std::map<std::string, std::vector<std::pair<const char*, const char*>>>&
StrokeMap() {
  static const std::map<std::string, std::vector<std::pair<const char*, const char*>>> kMap = {
      {"1234", {{"丰", "横竖撇捺"}, {"王", "横横竖横"}, {"井", "横横撇竖"}}},
      {"123", {{"王", "横横竖"}, {"三", "横横横"}}},
      {"12345", {{"正", "横竖横竖横"}, {"世", "横竖横竖折"}}},
      {"12", {{"十", "横竖"}}},
      {"134", {{"大", "横撇捺"}, {"人", "撇捺"}}},
  };
  return kMap;
}

std::string ToLower(const std::string& s) {
  std::string out = s;
  std::transform(out.begin(), out.end(), out.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

}  // namespace

std::vector<UConverter::Result> UConverter::Convert(const std::string& body) {
  std::vector<Result> out;
  const std::string b = ToLower(body);
  if (b.empty()) return out;

  // 笔画组合：全数字
  bool allDigit = true;
  for (char c : b) {
    if (c < '1' || c > '5') {
      allDigit = false;
      break;
    }
  }
  if (allDigit) {
    auto it = StrokeMap().find(b);
    if (it != StrokeMap().end()) {
      for (const auto& [w, desc] : it->second) {
        out.push_back({w, desc});
      }
      return out;
    }
    // 未知笔画组合：给出提示
    out.push_back({"…（未收录该笔画组合）", "笔画查询"});
    return out;
  }

  // 部首+读音：尝试匹配 radicalMap 的 key 前缀
  // 规则：b 可能是 "fzhu"（部首码+拼音）或 "zhu"（纯拼音）
  // 先试整体匹配
  auto it = RadicalCharMap().find(b);
  if (it != RadicalCharMap().end()) {
    for (const auto& [w, desc] : it->second) {
      out.push_back({w, desc});
    }
    return out;
  }

  // 尝试部首码 + 剩余读音
  for (const auto& r : Radicals()) {
    const std::string code = r.code;
    if (b.size() > code.size() && b.compare(0, code.size(), code) == 0) {
      std::string rest = b.substr(code.size());
      std::string key = code + rest;
      auto it2 = RadicalCharMap().find(key);
      if (it2 != RadicalCharMap().end()) {
        for (const auto& [w, desc] : it2->second) {
          out.push_back({w, desc});
        }
        return out;
      }
    }
  }

  // 纯拼音：直接查词库中该读音的字（由候选引擎负责），这里返回空表示交给拼音模式
  return out;
}

const std::vector<SymbolCategory>& SymbolCategories() {
  static const std::vector<SymbolCategory> kCats = {
      {"标点", "，。、！？；：""""""（ ）…—"},
      {"数学", "±×÷∑∞√≤≥≈≠°π"},
      {"箭头", "→←↑↓↔⇒⇔↗↘"},
      {"单位", "℃℉㎡㎥‰￥$€£°"},
      {"特殊", "★☆♥♪♫☀☁✿✔✘"},
  };
  return kCats;
}

const std::vector<std::string>& QuickPhrases() {
  static const std::vector<std::string> kPhrases = {
      "收到，谢谢！", "好的，马上处理。", "请稍等，我查一下。",
      "您好，请问有什么可以帮您？", "我这边先确认一下，稍后回复您。",
  };
  return kPhrases;
}

}  // namespace sw::convert
