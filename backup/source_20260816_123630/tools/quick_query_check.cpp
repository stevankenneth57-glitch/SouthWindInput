// 快速验证：查询 hui / l 的候选排序（字频提频效果检查）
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

  auto dump = [&](const char* seq) {
    auto cands = engine.Query(seq, 12, 0, nullptr);
    printf("[%s] (%zu):", seq, cands.size());
    for (auto& c : cands) printf(" %s(%d)", c.word.c_str(), c.frequency);
    printf("\n");
  };

  dump("hui");     // 会 应第一
  dump("ni hao");  // 你好 应第一
  dump("ce shi");  // 测试 应在前
  dump("nh");      // 简拼：你好/内耗/年华…
  dump("ls");      // 简拼：历史/路上/漏水…
  dump("l");       // 简拼+全拼混合：了/里/来 + 了解/联系…
  return 0;
}
