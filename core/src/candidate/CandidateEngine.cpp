#include "southwind/candidate/CandidateEngine.h"

#include <algorithm>
#include <functional>

namespace sw::candidate {
namespace {

std::string FirstSyllable(const std::string& seq) {
  const auto sp = seq.find(' ');
  return sp == std::string::npos ? seq : seq.substr(0, sp);
}

}  // namespace

CandidateEngine::CandidateEngine(const dict::Dictionary& dict) : dict_(dict) {}

std::vector<Candidate> CandidateEngine::Query(const std::string& syllable_seq, size_t limit,
                                              size_t page, const FreqFn& freq) const {
  std::vector<Candidate> out;

  // 排序键：有效频率（freq 回调存在时用它加权）
  auto effFreq = [&](const std::string& word, int base) -> int {
    return freq ? freq(word, base) : base;
  };

  // 1) 整串精确匹配（组内按有效频率降序）
  auto exact = dict_.Lookup(syllable_seq);
  std::stable_sort(exact.begin(), exact.end(),
                   [&](const dict::WordEntry& a, const dict::WordEntry& b) {
                     return effFreq(a.word, a.frequency) > effFreq(b.word, b.frequency);
                   });
  for (const auto& e : exact) {
    out.push_back({e.word, e.pinyin, e.frequency});
  }

  // 2) 前缀匹配：匹配「完整音节 + 末音节前缀」。
  //    例：seq="yi b"（b 未完成）应匹配 "yi ban"/"yi bao"；seq="yi" 匹配所有 yi 开头。
  //    🚨 单音节完整输入（无空格）跳过：搜狗实测单音节候选以单字为主，不混入多字词
  //    （打 you 出 有/又/由，不出 由于/有些——词需打完整双音节 youyu/yoxie）
  //    做法：取第一个音节（完整）做词条 key 的前缀，再对每个词条的完整拼音串
  //    判断是否以 seq（作为字符串前缀）开头。limit=100 足够翻页（10 页）。
  if (!syllable_seq.empty() && syllable_seq.find(' ') != std::string::npos) {
    auto prefix = dict_.LookupPrefix(FirstSyllable(syllable_seq), 100);
    // 按有效频率降序（只排 100 条，成本低）
    std::stable_sort(prefix.begin(), prefix.end(),
                     [&](const dict::WordEntry& a, const dict::WordEntry& b) {
                       return effFreq(a.word, a.frequency) > effFreq(b.word, b.frequency);
                     });
    for (const auto& e : prefix) {
      // e.pinyin 是完整拼音串（如 "ni hao"）。匹配条件：
      //  a) e.pinyin 以 syllable_seq 开头（"yi b" 匹配 "yi ban"）
      //  b) syllable_seq 以 e.pinyin 开头且 e.pinyin 是完整音节（"ni hao" 匹配 "ni"，
      //     即部分消费：输入 ni hao 时「你」作为可部分上屏的候选）
      const bool a =
          e.pinyin.size() >= syllable_seq.size() &&
          e.pinyin.compare(0, syllable_seq.size(), syllable_seq) == 0;
      const bool b =
          syllable_seq.size() >= e.pinyin.size() &&
          syllable_seq.compare(0, e.pinyin.size(), e.pinyin) == 0;
      if (a || b) {
        const bool dup = std::any_of(out.begin(), out.end(),
                                     [&](const Candidate& c) { return c.word == e.word; });
        if (!dup) {
          out.push_back({e.word, e.pinyin, e.frequency});
        }
      }
    }
  }

  // 3) 简拼匹配（无空格输入）：首字母序列前缀（搜狗式联想）
  //    例：seq="nh" → 匹配 pinyin 首字母序列以 "nh" 开头的词条（你好/内耗/年华…）
  //    例：seq="l" → 匹配首字母 l 开头的词条（了/里/来… + 了解/联系/领导…）
  //    简拼候选排在全拼候选之后（全拼精确/前缀优先，简拼补足）
  if (!syllable_seq.empty() && syllable_seq.find(' ') == std::string::npos) {
    auto add_cands = [&](const std::vector<dict::WordEntry>& list) {
      for (const auto& e : list) {
        const bool dup = std::any_of(out.begin(), out.end(),
                                     [&](const Candidate& c) { return c.word == e.word; });
        if (!dup) {
          out.push_back({e.word, e.pinyin, e.frequency});
        }
      }
    };
    // 3a) 声母简拼（搜狗习惯）：sh/zh/ch 作为完整声母，匹配单字候选
    //     例：seq="sh" → 匹配声母 sh 的单字（是/时/上/说…，搜狗实测 sh→是 第一）
    //     单字优先于词（首字母匹配的词如 生活/社会 排在其后）
    std::string single_initial;
    if (syllable_seq.size() >= 2) {
      if (syllable_seq.rfind("sh", 0) == 0) single_initial = "s";
      else if (syllable_seq.rfind("zh", 0) == 0) single_initial = "z";
      else if (syllable_seq.rfind("ch", 0) == 0) single_initial = "c";
    }
    if (!single_initial.empty()) {
      auto singles = dict_.LookupInitialPrefix(single_initial, 100);
      // 只保留单字（UTF-8 汉字 = 3 字节）
      singles.erase(std::remove_if(singles.begin(), singles.end(),
                                   [](const dict::WordEntry& e) {
                                     return e.word.size() != 3;
                                   }),
                    singles.end());
      std::stable_sort(singles.begin(), singles.end(),
                       [&](const dict::WordEntry& a, const dict::WordEntry& b) {
                         return effFreq(a.word, a.frequency) > effFreq(b.word, b.frequency);
                       });
      add_cands(singles);
    }
    // 3b) 常规首字母简拼（词条首字母序列）
    auto initials = dict_.LookupInitialPrefix(syllable_seq, 100);
    std::stable_sort(initials.begin(), initials.end(),
                     [&](const dict::WordEntry& a, const dict::WordEntry& b) {
                       return effFreq(a.word, a.frequency) > effFreq(b.word, b.frequency);
                     });
    add_cands(initials);
  }

  // 4) 分页切片
  const size_t start = page * limit;
  if (start >= out.size()) {
    return {};
  }
  const size_t end = std::min(start + limit, out.size());
  return {out.begin() + static_cast<ptrdiff_t>(start), out.begin() + static_cast<ptrdiff_t>(end)};
}

}  // namespace sw::candidate
