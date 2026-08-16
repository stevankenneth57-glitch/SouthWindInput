// 快速验证：v=ü 映射（Parser→Query 真实链路）+ 简拼/字频排序
#include "southwind/pinyin/PinyinParser.h"
#include "southwind/dictionary/InMemoryDictionary.h"
#include "southwind/candidate/CandidateEngine.h"
#include <cstdio>
#include <string>
#include <vector>

int main() {
  using namespace sw::dict;
  using namespace sw::candidate;

  auto dict = std::make_shared<InMemoryDictionary>("build/tsf/basic_dict.csv");
  if (!dict) {
    printf("dict load FAILED\n");
    return 1;
  }
  CandidateEngine engine(*dict);
  sw::pinyin::PinyinParser parser;

  auto dump = [&](const char* raw) {
    // 模拟 TSF 链路：Parser 切分（含 v=ü 映射）→ seq → Query
    auto parsed = parser.Parse(raw);
    std::string seq;
    for (size_t i = 0; i < parsed.size(); ++i) {
      if (i > 0) seq += ' ';
      seq += parsed[i].raw;
    }
    auto cands = engine.Query(seq, 12, 0, nullptr);
    printf("[%s] -> seq='%s' (%zu):", raw, seq.c_str(), cands.size());
    for (auto& c : cands) printf(" %s(%d)", c.word.c_str(), c.frequency);
    printf("\n");
  };

  dump("qv");      // v=ü: 去 应第一
  dump("jv");      // 居
  dump("xv");      // 需
  dump("lv");      // 绿 虑 吕 旅…
  dump("lue");     // lue→lve: 略 应在前
  dump("hui");     // 会 应第一
  dump("ls");      // 简拼: 历史 应在前
  return 0;
}
