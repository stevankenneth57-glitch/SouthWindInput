// 搜狗对比测试：验证南风当前排序/简拼行为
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
  CandidateEngine engine(*dict);
  sw::pinyin::PinyinParser parser;

  auto top = [&](const char* raw, int n) {
    auto parsed = parser.Parse(raw);
    std::string seq;
    for (size_t i = 0; i < parsed.size(); ++i) {
      if (i > 0) seq += ' ';
      seq += parsed[i].raw;
    }
    auto cands = engine.Query(seq, 1000, 0, nullptr);
    printf("[%s] seq='%s':", raw, seq.c_str());
    for (int i = 0; i < n && i < (int)cands.size(); ++i)
      printf(" %s(%d)", cands[i].word.c_str(), cands[i].frequency);
    printf("\n");
  };

  // 单字排序对比（搜狗：yi→以、zhi→只、jian→见、shi→是）
  top("yi", 3);
  top("zhi", 3);
  top("jian", 3);
  top("shi", 3);
  // 简拼对比（搜狗：ls→老师、xw→下午、sj→数据、yl→压力、nh→那还/你好）
  top("ls", 3);
  top("xw", 3);
  top("sj", 3);
  top("yl", 3);
  top("nh", 3);
  // 声母简拼（搜狗：sh→是）
  top("sh", 3);
  top("zh", 3);
  // 数字+简拼（搜狗：5g→5个）——Parser 对 5g 的处理
  top("5g", 3);
  // === 搜狗词汇优化验证 ===
  top("nihao", 4);   // 你好 👋 颜文字
  top("hao", 3);     // 好 👌
  top("xiexie", 4);  // 谢谢 🦀🦀 颜文字
  top("zaijian", 4); // 再见 👋 颜文字
  top("lv", 3);      // 绿 💚
  top("youxi", 3);   // 游戏 🎮
  top("shouji", 3);  // 手机 📱
  top("yyds", 3);    // 永远的神（简拼）
  top("qaq", 3);     // QAQ
  top("mama", 3);    // 妈妈 麻麻
  top("ketang", 3);  // 磕糖
  // === v2 验证：国旗/专名/带圈 ===
  top("zhongguo", 3);  // 中国 🇨🇳
  top("meiguo", 3);    // 美国 🇺🇸
  top("beijing", 3);   // 北京（背景前？）
  top("shanghai", 3);  // 上海
  top("zhong", 6);     // 中 🀄
  top("shi", 6);       // 是 ⑩
  // === 口语词验证（翻页选词根因）===
  top("zhegeci", 4);   // 这个词
  top("buzhidao", 3);  // 不知道
  top("weishenme", 3); // 为什么
  top("zenmeban", 3);  // 怎么办
  return 0;
}
