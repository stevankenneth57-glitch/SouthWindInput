#include "southwind/pinyin/PinyinParser.h"

#include <algorithm>
#include <unordered_set>

namespace sw::pinyin {
namespace {

const std::unordered_set<std::string>& SyllableSet() {
  static const std::unordered_set<std::string> set = [] {
    std::unordered_set<std::string> s;
    static constexpr const char* const kSyllables[] = {
#include "syllables.inc"
    };
    for (const char* p : kSyllables) {
      s.emplace(p);
    }
    return s;
  }();
  return set;
}

constexpr size_t kMaxSyllableLen = 6;  // zhuang / chuang / shuang

}  // namespace

bool PinyinParser::IsValidSyllable(const std::string& s) {
  return SyllableSet().count(s) != 0;
}

bool PinyinParser::CanSplitIntoTwo(const std::string& syllable) {
  const size_t len = syllable.size();
  for (size_t k = 1; k < len; ++k) {
    if (SyllableSet().count(syllable.substr(0, k)) &&
        SyllableSet().count(syllable.substr(k))) {
      return true;
    }
  }
  return false;
}

std::vector<PinyinSyllable> PinyinParser::Parse(const std::string& raw) const {
  std::vector<PinyinSyllable> result;

  // v = u/ü 通用键（搜狗模糊音式）：非首位 v 统一归一化为 u。
  // lv→lu（绿/路通用）、nv→nu（女/努）、qv→qu（去）、lve→lue（略）、jv→ju…
  // 词库 pinyin 已统一为 u 写法（v 音节归零），输入侧做同样归一化即可双向通用。
  // 首位 v 是 V 模式触发键，保持不动（i 从 1 开始）
  std::string s = raw;
  for (size_t i = 1; i < s.size(); ++i) {
    if (s[i] == 'v') {
      s[i] = 'u';
    }
  }

  const size_t n = s.size();
  size_t i = 0;
  while (i < n) {
    // 贪心最长匹配：从当前位置尝试最长的合法音节
    size_t best = 0;
    const size_t max_len = std::min(kMaxSyllableLen, n - i);
    for (size_t len = max_len; len >= 1; --len) {
      if (SyllableSet().count(s.substr(i, len))) {
        best = len;
        break;
      }
    }
    if (best == 0) {
      // 当前位置无法构成完整合法音节：把剩余串整体作为「未完成音节块」保留
      // （如 yib 中的 b、yiban 中的 ban 在输入到一半时），不丢弃。
      // 由候选引擎对末尾块做前缀匹配。
      PinyinSyllable syl;
      syl.raw = s.substr(i);
      syl.ambiguous = false;
      result.push_back(std::move(syl));
      break;
    }
    PinyinSyllable syl;
    syl.raw = s.substr(i, best);
    syl.ambiguous = CanSplitIntoTwo(syl.raw);
    result.push_back(std::move(syl));
    i += best;
  }
  return result;
}

}  // namespace sw::pinyin
