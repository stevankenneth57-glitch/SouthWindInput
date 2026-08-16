#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""合并 Rime 八股文词库 (essay.txt) 到南风输入法 CSV。
格式：词\t权重（权重越高越常用）
- 用 pypinyin 逐字生成拼音
- 权重映射频率：高权重词给高频（900+），低权重给低频
- 已存在的词若八股文权重更高则更新频率
"""
import io
import re

from pypinyin import pinyin, Style

ESSAY = r"C:\Users\Administrator\AppData\Local\Temp\essay.txt"
SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def syl(ch):
    try:
        return pinyin(ch, style=Style.NORMAL, heteronym=False)[0][0].strip().lower()
    except Exception:
        return ""

def load_essay(path):
    out = {}  # word -> weight
    with io.open(path, encoding="utf-8") as f:
        for ln in f:
            s = ln.rstrip("\n")
            if not s:
                continue
            parts = s.split()
            if len(parts) != 2 or not parts[1].isdigit():
                continue
            word = parts[0]
            weight = int(parts[1])
            if not re.fullmatch(r"[\u4e00-\u9fff]{1,8}", word):
                continue
            if weight > out.get(word, -1):
                out[word] = weight
    return out

def weight_to_freq(w):
    """八股文权重映射频率（0-151万）"""
    if w <= 0:
        return 1
    if w < 100:
        return 2
    if w < 1000:
        return 5
    if w < 10000:
        return 50 + w // 200
    if w < 100000:
        return 100 + w // 1000
    return min(1000, 300 + w // 2000)

def main():
    essay = load_essay(ESSAY)
    print(f"essay words: {len(essay)}")

    with io.open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()

    # 词索引（第一个出现位置）
    idx = {}
    for i, ln in enumerate(lines):
        s = ln.strip()
        if s and not s.startswith("#") and len(s.split(",")) >= 3:
            w = s.split(",")[0]
            if w not in idx:
                idx[w] = i

    added = 0
    updated = 0
    skipped_no_py = 0
    for word, weight in essay.items():
        if word in idx:
            # 已存在：若八股文频率更高则更新
            i = idx[word]
            parts = lines[i].split(",")
            cur = int(parts[2])
            new_f = weight_to_freq(weight)
            if new_f > cur and len(parts[0]) >= 2:  # 只提升多字词（单字以字频为准）
                parts[2] = str(new_f)
                lines[i] = ",".join(parts)
                updated += 1
            continue
        # 新增
        pys = [syl(c) for c in word]
        if any(not p for p in pys):
            skipped_no_py += 1
            continue
        py = " ".join(pys)
        lines.append(f"{word},{py},{weight_to_freq(weight)},common")
        idx[word] = len(lines) - 1
        added += 1

    with io.open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"added {added}, updated {updated}, skipped_no_py {skipped_no_py}, total {len(lines)}")

if __name__ == "__main__":
    main()
