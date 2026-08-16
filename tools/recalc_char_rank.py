#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""单字排序修正 v4：直接用教育部《现代汉语常用词表》单字条目的真实频级
词表 56000 词中含 ~3100 个单字条目，其 rank 即真实字频（的/一/是/在/不/了…）
- 单字 freq = rank_to_freq(rank)（分段映射）
- 数字字（一二三…十百千万亿零两）额外 -100（搜狗：yi→以 已 一）
- 词表没有的单字（生僻字）：freq 保持原值（低）
"""
import io
import re

CIBIAO = r"C:\Users\Administrator\AppData\Local\Temp\xiandai_cibiao.txt"
SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

DIGITS = set('一二三四五六七八九十百千万亿零两')

def is_cjk(ch):
    return '\u4e00' <= ch <= '\u9fff'

def load_single_chars(path):
    """返回 {单字: (rank, word_freq)}——只取单字词条"""
    single = {}
    n = 0
    with io.open(path, encoding='utf-8') as f:
        for ln in f:
            parts = ln.rstrip('\n').split('\t')
            if len(parts) < 3:
                continue
            word = parts[0].strip()
            try:
                rank = int(parts[2])
            except ValueError:
                continue
            if len(word) == 1 and is_cjk(word[0]):
                n += 1
                if word not in single or rank < single[word][0]:
                    single[word] = (rank, rank)
    # 按 rank 排序编号（rank 字段可能不连续）
    ranked = sorted(single.values())
    out = {}
    for i, (rank, _) in enumerate(ranked):
        out[[w for w, v in single.items() if v[0] == rank][0]] = rank
    return single, n

def rank_to_freq(r):
    if r <= 10:
        return 999 - (r - 1) * 2
    if r <= 100:
        return 981 - (r - 10) * 2
    if r <= 500:
        return 801 - (r - 100) * 0.8
    if r <= 2000:
        return 481 - (r - 500) * 0.2
    return max(50, 181 - (r - 2000) * 0.05)

def main():
    single, n = load_single_chars(CIBIAO)
    print(f"词表单字条目: {n}")

    # 单字 rank 列表排序，重新编号 1..N（真实顺序）
    srt = sorted(single.items(), key=lambda x: x[1][0])  # by rank
    order = {w: i + 1 for i, (w, _) in enumerate(srt)}
    print(f"字频 top20: {''.join(w for w, _ in srt[:20])}")
    for w in ['是', '的', '了', '在', '你', '我', '以', '已', '只', '见', '一', '之', '时', '事', '世', '使', '好', '会', '回']:
        if w in order:
            print(f"  {w}: order {order[w]}")

    # 改词库单字
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    changed = []
    for i, ln in enumerate(lines):
        s = ln.strip()
        if not s or s.startswith('#') or len(s.split(',')) < 3:
            continue
        parts = s.split(',')
        word = parts[0]
        try:
            fq = int(parts[2])
        except ValueError:
            continue
        if len(word) == 1 and is_cjk(word[0]) and word in order:
            new_f = int(rank_to_freq(order[word]))
            if word in DIGITS:
                new_f -= 100
            new_f = max(1, min(999, new_f))
            if new_f != fq:
                parts[2] = str(new_f)
                lines[i] = ','.join(parts)
                changed.append((word, fq, new_f, order[word]))

    with io.open(SRC, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')

    print(f"调整 {len(changed)} 条单字")

if __name__ == '__main__':
    main()
