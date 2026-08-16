#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""统计词库中每个汉字作为组成字的累计频次，预览单字提频效果。
只读分析：打印关键字的字频统计值，不修改词库。"""
import io, sys

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def is_cjk(ch):
    return '\u4e00' <= ch <= '\u9fff'

def main():
    char_freq = {}      # 字 -> 累计频次
    char_cnt = {}       # 字 -> 出现词条数
    n_entries = 0
    singles = []        # (word, freq) 单字条目
    with io.open(SRC, encoding='utf-8') as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            parts = line.split(',')
            if len(parts) < 3:
                continue
            word, py, freq = parts[0], parts[1], parts[2]
            try:
                fq = int(freq)
            except ValueError:
                continue
            n_entries += 1
            if len(word) == 1 and is_cjk(word[0]):
                singles.append((word, fq))
            for ch in word:
                if is_cjk(ch):
                    char_freq[ch] = char_freq.get(ch, 0) + fq
                    char_cnt[ch] = char_cnt.get(ch, 0) + 1

    print(f"总词条: {n_entries}, 单字条目: {len(singles)}, 去重汉字: {len(char_freq)}")

    # 关键字的字频
    for w in ['会', '回', '灰', '毁', '挥', '汇', '绘', '惠', '慧', '烩', '彖', '蟪', '荟', '的', '一', '你', '好']:
        print(f"{w}: 字频累计={char_freq.get(w, 0)}, 出现词条数={char_cnt.get(w, 0)}")

    # 单字条目 freq 分布
    import collections
    dist = collections.Counter()
    for w, fq in singles:
        if fq >= 900:
            dist['900+'] += 1
        elif fq >= 500:
            dist['500-899'] += 1
        elif fq >= 100:
            dist['100-499'] += 1
        elif fq >= 2:
            dist['2-99'] += 1
        else:
            dist['1'] += 1
    print("单字条目 freq 分布:", dict(dist))

    # 字频 top20 和低段样例
    top = sorted(char_freq.items(), key=lambda x: -x[1])[:15]
    print("字频 top15:", [(w, c) for w, c in top])

    # 归一化候选：new = min(999, max(orig, c / K))，看 K 取多少「会」能到 950 左右
    hui = char_freq.get('会', 0)
    for K in [50, 100, 200, 500, 1000]:
        print(f"K={K}: 会→{min(999, max(1, hui // K))}")

    # 生僻字在 K=100 时的新 freq
    for w in ['彖', '蟪', '荟', '蕙']:
        print(f"生僻字 {w}: K=100 时 → {min(999, max(1, char_freq.get(w, 0) // 100))}")

if __name__ == '__main__':
    main()
