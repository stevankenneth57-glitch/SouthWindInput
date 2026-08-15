#include "southwind/candidate/CandidateEngine.h"

#include <algorithm>

namespace sw::candidate {
namespace {

std::string FirstSyllable(const std::string& seq) {
  const auto sp = seq.find(' ');
  return sp == std::string::npos ? seq : seq.substr(0, sp);
}

}  // namespace

CandidateEngine::CandidateEngine(const dict::Dictionary& dict) : dict_(dict) {}

std::vector<Candidate> CandidateEngine::Query(const std::string& syllable_seq,
                                              size_t limit) const {
  std::vector<Candidate> out;

  // 1) 整串精确匹配（组内按词频降序）
  auto exact = dict_.Lookup(syllable_seq);
  std::stable_sort(exact.begin(), exact.end(),
                   [](const dict::WordEntry& a, const dict::WordEntry& b) {
                     return a.frequency > b.frequency;
                   });
  for (const auto& e : exact) {
    out.push_back({e.word, e.pinyin, e.frequency});
    if (out.size() >= limit) {
      return out;
    }
  }

  // 2) 首音节前缀匹配补足（组内按词频降序，按词去重）
  const std::string first = FirstSyllable(syllable_seq);
  if (!first.empty()) {
    auto prefix = dict_.LookupPrefix(first);
    std::stable_sort(prefix.begin(), prefix.end(),
                     [](const dict::WordEntry& a, const dict::WordEntry& b) {
                       return a.frequency > b.frequency;
                     });
    for (const auto& e : prefix) {
      const bool dup = std::any_of(out.begin(), out.end(),
                                   [&](const Candidate& c) { return c.word == e.word; });
      if (!dup) {
        out.push_back({e.word, e.pinyin, e.frequency});
        if (out.size() >= limit) {
          return out;
        }
      }
    }
  }
  return out;
}

}  // namespace sw::candidate
