#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""合并三大词库为南风输入法 CSV：
1. mapull/chinese-dictionary word.json（32 万现代汉语词，带声调拼音）
2. Rime 明月拼音（单字 + 生僻字）
3. 项目已有医院行业词
格式：word,pinyin,frequency,type
"""
import io
import json
import re

WORD_JSON = r"C:\Users\Administrator\AppData\Local\Temp\word.json"
RIME = r"C:\Users\Administrator\AppData\Local\Temp\luna_pinyin.dict.yaml"
OURS = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# 声调 → 去声调
_TONE = str.maketrans({"ā": "a", "á": "a", "ǎ": "a", "à": "a",
                       "ē": "e", "é": "e", "ě": "e", "è": "e",
                       "ī": "i", "í": "i", "ǐ": "i", "ì": "i",
                       "ō": "o", "ó": "o", "ǒ": "o", "ò": "o",
                       "ū": "u", "ú": "u", "ǔ": "u", "ù": "u",
                       "ǖ": "v", "ǘ": "v", "ǚ": "v", "ǜ": "v",
                       "ü": "v", "ń": "n", "ň": "n", "ǹ": "n"})

def strip_tone(s):
    return s.translate(_TONE).lower()

def load_mapull(path):
    """返回 [(word, pinyin_no_tone)]，只保留纯中文词（拼音段数和字数一致）"""
    with io.open(path, encoding="utf-8") as f:
        data = json.load(f)
    out = []
    for item in data:
        word = item.get("word", "").strip()
        pinyin = item.get("pinyin", "").strip()
        if not word or not pinyin:
            continue
        # 只保留中文词（2-8 字），跳过 ABC/AA制 这类（含非汉字）
        if not re.fullmatch(r"[\u4e00-\u9fff]{1,8}", word):
            continue
        segs = pinyin.split()
        if len(segs) != len(word):
            continue
        py = " ".join(strip_tone(s) for s in segs)
        # 校验拼音只含 a-z 空格
        if not all(c in "abcdefghijklmnopqrstuvwxyz " for c in py):
            continue
        out.append((word, py))
    return out

def load_rime(path):
    """返回 [(word, pinyin)]，单字 + 生僻词"""
    out = []
    with io.open(path, encoding="utf-8") as f:
        for ln in f:
            s = ln.rstrip("\n")
            if not s or s.startswith("#") or s.startswith("---") or s.startswith(("name:", "version:", "sort:", "use_")):
                continue
            if "\t" not in s:
                continue
            word, pinyin = s.split("\t", 1)
            word = word.strip()
            pinyin = pinyin.strip()
            if not word or not pinyin:
                continue
            if len(word) != len(pinyin.split()):
                continue
            out.append((word, pinyin))
    return out

def load_ours(path):
    """返回 industry 词条 + 现有 common 词（优先保留）"""
    industry, common = [], []
    with io.open(path, encoding="utf-8") as f:
        for ln in f:
            s = ln.strip()
            if not s or s.startswith("#") or len(s.split(",")) < 3:
                continue
            parts = s.split(",")
            if len(parts) >= 4 and parts[3] == "industry":
                industry.append(s)
            else:
                common.append(s)
    return industry, common

def main():
    mapull = load_mapull(WORD_JSON)
    rime = load_rime(RIME)
    industry, _ = load_ours(OURS)
    print(f"mapull: {len(mapull)}, rime: {len(rime)}, industry: {len(industry)}")

    seen = set()
    lines = [
        "# 南风输入法 基础词库（UTF-8）",
        "# 字段：word,pinyin,frequency,type",
        "# type: common=常用, industry=医院行业",
        "# 来源：mapull 现代汉语词典(32万) + Rime 明月拼音(生僻字) + 医院行业词",
    ]

    # 1) mapull 词（最常用，频率高，行序即权重）
    total = len(mapull)
    for i, (word, py) in enumerate(mapull):
        if word in seen:
            continue
        seen.add(word)
        # 频率：前 1000 词 900+，逐级递减
        if i < 500:
            f = 950 - i
        elif i < 5000:
            f = 400 - (i - 500) // 15
        elif i < 50000:
            f = 100 - (i - 5000) // 1000
        else:
            f = 1
        if f < 1:
            f = 1
        lines.append(f"{word},{py},{f},common")

    # 2) Rime 生僻字（未收录的补上，低频）
    for word, py in rime:
        if word in seen:
            continue
        seen.add(word)
        lines.append(f"{word},{py},1,common")

    # 3) 医院行业词
    for s in industry:
        w = s.split(",")[0]
        if w not in seen:
            lines.append(s)
            seen.add(w)

    out = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"
    with io.open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"wrote {len(lines)} lines, unique {len(seen)}")

if __name__ == "__main__":
    main()
