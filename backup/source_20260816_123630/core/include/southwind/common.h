#pragma once

#include <string>
#include <vector>

namespace sw {

// 版本号
const char* Version();

// 拼音音节（切分结果）
struct PinyinSyllable {
  std::string raw;        // 音节文本，如 "ni"
  bool ambiguous = false; // 是否存在歧义切分（如 jian 可拆 ji+an）
};

// 候选词
struct Candidate {
  std::string word;    // 上屏文本，如 "你好"
  std::string pinyin;  // 对应拼音，如 "ni hao"
  int frequency = 0;   // 词频
};

}  // namespace sw
