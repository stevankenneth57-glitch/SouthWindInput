#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""用教育部《现代汉语常用词表》真实词频重新排序词库。
- 常用词表：词\t带声调拼音\t频级序号（越小越常用）
- 我们的词库：word,pinyin,frequency,type
- 词表中的词：frequency = 按频级映射（前 200 给 990+，越靠后越低）
- 词表中没有的词：保持原频率（生僻字低频）
- 单字：词表里有 3181 个单音节词，直接覆盖字频
"""
import io
import re

CIBIAO = r"C:\Users\Administrator\AppData\Local\Temp\xiandai_cibiao.txt"
SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

_TONE = str.maketrans({"ā": "a", "á": "a", "ǎ": "a", "à": "a",
                       "ē": "e", "é": "e", "ě": "e", "è": "e",
                       "ī": "i", "í": "i", "ǐ": "i", "ì": "i",
                       "ō": "o", "ó": "o", "ǒ": "o", "ò": "o",
                       "ū": "u", "ú": "u", "ǔ": "u", "ù": "u",
                       "ǖ": "v", "ǘ": "v", "ǚ": "v", "ǜ": "v",
                       "ü": "v"})

def strip_tone(s):
    # 处理 拼音+数字 格式（a1'ba4）和带声调符号格式
    s = s.translate(_TONE)
    # 去掉数字声调和 ' 分隔
    s = re.sub(r"[0-9]", "", s)
    s = s.replace("'", " ")
    s = s.replace("  ", " ").strip()
    return s

def load_cibiao(path):
    """返回 {word: freq}，freq 由频级映射（越小越常用 -> 越高）"""
    words = []
    with io.open(path, encoding="utf-8") as f:
        for ln in f:
            s = ln.rstrip("\n")
            parts = s.split("\t")
            if len(parts) < 3:
                continue
            word = parts[0].strip()
            py_raw = parts[1].strip()
            rank = int(parts[2])
            # 只保留纯中文词
            if not re.fullmatch(r"[\u4e00-\u9fff]{1,8}", word):
                continue
            py = strip_tone(py_raw)
            if not py:
                continue
            words.append((word, py, rank))
    # 频级 1 = 最常用。56008 个词，freq = 1000 - rank/56
    out = {}
    total = len(words)
    for word, py, rank in words:
        f = max(1, 1000 - rank * 1000 // total)
        if word not in out or f > out[word][0]:
            out[word] = (f, py)
    return out

def main():
    cibiao = load_cibiao(CIBIAO)
    print(f"cibiao words: {len(cibiao)}")

    with io.open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()

    new_lines = []
    updated = 0
    for ln in lines:
        s = ln.strip()
        if s and not s.startswith("#") and len(s.split(",")) >= 3:
            parts = s.split(",")
            w = parts[0]
            if w in cibiao:
                freq, py = cibiao[w]
                # 用词表的拼音（更准）
                parts[1] = py
                parts[2] = str(freq)
                ln = ",".join(parts)
                updated += 1
        new_lines.append(ln)

    with io.open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(new_lines) + "\n")
    print(f"updated {updated} entries with real freq")

if __name__ == "__main__":
    main()
