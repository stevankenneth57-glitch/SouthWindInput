#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""按字频重算单字条目 freq：常用单字顶到候选前排（解决「会」沉底问题）。
规则：freq_new = min(999, max(orig_freq, char_freq[word] // 100))，仅对 CJK 单字条目生效。
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def is_cjk(ch):
    return '\u4e00' <= ch <= '\u9fff'

def main():
    # 1. 读全部行
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    # 2. 统计字频（所有词条，含非单字条目）
    char_freq = {}
    entries = []  # (idx, word, freq)
    for i, ln in enumerate(lines):
        s = ln.strip()
        if not s or s.startswith('#') or len(s.split(',')) < 3:
            continue
        parts = s.split(',')
        word, freq = parts[0], parts[2]
        try:
            fq = int(freq)
        except ValueError:
            continue
        entries.append((i, word, fq))
        for ch in word:
            if is_cjk(ch):
                char_freq[ch] = char_freq.get(ch, 0) + fq

    # 3. 重算单字条目
    changed = []
    for i, word, fq in entries:
        if len(word) == 1 and is_cjk(word[0]):
            new_f = min(999, max(fq, char_freq.get(word, 0) // 100))
            if new_f != fq:
                parts = lines[i].split(',')
                parts[2] = str(new_f)
                lines[i] = ','.join(parts)
                changed.append((word, fq, new_f))

    # 4. 写回
    with io.open(SRC, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')

    print(f"调整单字条目 {len(changed)} 条")
    for w, o, n in changed[:15]:
        print(f"  {w}: {o} -> {n}")
    print("...")
    # 关键验证
    for w in ['会', '回', '灰', '彖', '蟪']:
        hit = [c for c in changed if c[0] == w]
        if hit:
            print(f"  {w}: {hit[0][1]} -> {hit[0][2]}")
        else:
            print(f"  {w}: 未调整（保持原值）")

if __name__ == '__main__':
    main()
