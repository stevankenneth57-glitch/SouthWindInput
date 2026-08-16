#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""补录遗漏的常用字（gu 系列等）+ 验证所有常见拼音都有候选。"""
import re
from pypinyin import pinyin, Style

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

EXTRA = list("顾古故谷骨鼓瓜挂关观官管馆惯灌冠光广逛归规贵跪鬼柜桂滚棍国果过")
# 其他可能漏的高频字
EXTRA += list("批碰破婆迫剖扑铺葡蒲朴普谱七期欺齐其奇骑棋旗企启起气汽泣恰千迁牵铅签前钱钳潜浅遣欠枪腔强墙抢悄敲乔桥巧切且怯亲侵秦琴勤青轻倾清情晴请庆穷丘秋求球区曲驱屈渠取去趣全权拳犬劝缺却雀确群")

def syl(ch):
    try:
        p = pinyin(ch, style=Style.NORMAL, heteronym=False)
        return p[0][0].strip().lower()
    except Exception:
        return ""

def main():
    with open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()
    seen = set()
    for ln in lines:
        s = ln.strip()
        if s and not s.startswith("#") and len(s.split(",")) >= 3:
            seen.add(s.split(",")[0])
    added = 0
    freq = 850
    for ch in EXTRA:
        if ch in seen:
            continue
        py = syl(ch)
        if not py or " " in py:
            continue
        lines.append(f"{ch},{py},{freq},common")
        seen.add(ch)
        added += 1
        freq -= 1
    with open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"added {added}")

    # 验证：抽查常见拼音是否有候选
    import collections
    syl_index = collections.defaultdict(list)
    for ln in lines:
        s = ln.strip()
        if not s or s.startswith("#") or len(s.split(",")) < 3:
            continue
        word, py = s.split(",")[0], s.split(",")[1]
        for seg in py.split(" "):
            if seg:
                syl_index[seg].append(word)
    for test in ["bi", "ti", "xi", "gu", "biao", "wen", "ti", "ran", "reng", "qian", "mian", "zai", "za", "qia", "neng", "zhe", "chang", "shou", "ji", "fa", "you", "yuan", "yue", "chu", "ru", "shu", "xue", "wei", "she", "jue"]:
        words = syl_index.get(test, [])
        print(f"{test}: {len(words)} -> {words[:5]}")

if __name__ == "__main__":
    main()
