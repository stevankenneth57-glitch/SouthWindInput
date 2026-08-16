#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""补口语 3 字组合词（「这个词」类）：词库以书面语 2 字词为主，口语组合词大面积缺失
——无候选 → 用户感知「无法翻页选词」（翻页功能本身正常）
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# (word, pinyin, freq)——口语高频 880-920
WORDS = [
    # 「X个Y」组合
    ("这个词", "zhe ge ci", 920), ("那个词", "na ge ci", 890), ("一个词", "yi ge ci", 890),
    ("两个字", "liang ge zi", 880), ("三个字", "san ge zi", 880), ("几个人", "ji ge ren", 890),
    ("每个人", "mei ge ren", 880), ("这个人", "zhe ge ren", 900), ("那个人", "na ge ren", 890),
    ("一个人", "yi ge ren", 920), ("两个人", "liang ge ren", 900), ("三个人", "san ge ren", 880),
    ("几个词", "ji ge ci", 860), ("每个词", "mei ge ci", 860),
    ("这个地方", "zhe ge di fang", 880), ("那个地方", "na ge di fang", 880),
    ("这个问题", "zhe ge wen ti", 900), ("那个问题", "na ge wen ti", 880),
    ("这件事", "zhe jian shi", 900), ("那件事", "na jian shi", 880),
    ("这些话", "zhe xie hua", 860), ("那些话", "na xie hua", 850),
    # 疑问/口语组合
    ("什么时候", "shen me shi hou", 930), ("什么东西", "shen me dong xi", 900),
    ("什么地方", "shen me di fang", 890), ("怎么回事", "zen me hui shi", 900),
    ("怎么办", "zen me ban", 920), ("怎么啦", "zen me la", 880), ("怎么了", "zen me le", 910),
    # 否定/肯定组合
    ("不知道", "bu zhi dao", 940), ("有没有", "you mei you", 930),
    ("行不行", "xing bu xing", 890), ("好不好", "hao bu hao", 900),
    ("对不对", "dui bu dui", 890), ("会不会", "hui bu hui", 900),
    ("能不能", "neng bu neng", 900), ("是不是", "shi bu shi", 930),
    ("要不要", "yao bu yao", 910), ("可不可以", "ke bu ke yi", 900),
    # 常用口语
    ("干什么", "gan shen me", 920), ("为什么", "wei shen me", 940),
    ("怎么样", "zen me yang", 920), ("这样子", "zhe yang zi", 900),
    ("到时候", "dao shi hou", 910), ("来得及", "lai de ji", 880), ("来不及", "lai bu ji", 900),
    ("差不多", "cha bu duo", 900), ("没关系", "mei guan xi", 910), ("没问题", "mei wen ti", 920),
    ("不好意思", "bu hao yi si", 910), ("对不起", "dui bu qi", 920), ("没事儿", "mei shi er", 880),
    ("一不小心", "yi bu xiao xin", 880), ("一下子", "yi xia zi", 880),
    ("一会儿", "yi hui er", 910), ("一整天", "yi zheng tian", 850), ("一晚上", "yi wan shang", 850),
    ("一边儿", "yi bian er", 850), ("没问题", "mei wen ti", 920),
    # 指示/方位
    ("这边", "zhe bian", 890), ("那边", "na bian", 890), ("旁边", "pang bian", 890),
    ("这里", "zhe li", 920), ("那里", "na li", 900), ("哪里", "na li", 920),
    ("这儿", "zhe er", 880), ("那儿", "na er", 880), ("哪儿", "na er", 890),
    ("这些", "zhe xie", 920), ("那些", "na xie", 900), ("哪些", "na xie", 890),
    ("这么", "zhe me", 920), ("那么", "na me", 900), ("怎么", "zen me", 930),
    ("这样", "zhe yang", 930), ("那样", "na yang", 900), ("怎样", "zen yang", 880),
]


def main():
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    existing = set()
    for ln in lines:
        parts = ln.split(',')
        if len(parts) >= 2:
            existing.add((parts[0], parts[1]))

    added = 0
    out = []
    for w, py, freq in WORDS:
        if (w, py) in existing:
            continue
        out.append(f"{w},{py},{freq},common")
        added += 1

    if out:
        with io.open(SRC, 'a', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(out) + '\n')
    print(f"补口语词 {added} 条")


if __name__ == '__main__':
    main()
