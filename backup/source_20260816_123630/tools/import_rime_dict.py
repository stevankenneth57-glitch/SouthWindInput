#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 Rime 明月拼音词库 (luna_pinyin.dict.yaml) 转成南风输入法 CSV。
格式：word,pinyin,frequency,type
- Rime 行序 = 权重（前面的常用），频率用 (总行数 - 行号) 模拟，前面词频高
- 保留项目已有词库的医院行业词（追加在其后）
"""
import io
import sys

RIME = r"C:\Users\Administrator\AppData\Local\Temp\luna_pinyin.dict.yaml"
OURS = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"
OUT = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def load_rime(path):
    entries = []
    with io.open(path, encoding="utf-8") as f:
        for ln in f:
            s = ln.rstrip("\n")
            if not s or s.startswith("#") or s.startswith("---") or s.startswith("name:") or \
               s.startswith("version:") or s.startswith("sort:") or s.startswith("use_"):
                continue
            if "\t" not in s:
                continue
            word, pinyin = s.split("\t", 1)
            word = word.strip()
            pinyin = pinyin.strip()
            if not word or not pinyin:
                continue
            # 校验：字数和拼音段数一致（Rime 可能有多音字空格分隔，去掉空格后比对）
            py_segs = pinyin.split()
            if len(word) != len(py_segs):
                # 跳过格式不一致的行（如带注释）
                continue
            entries.append((word, pinyin))
    return entries

def main():
    entries = load_rime(RIME)
    print(f"Rime entries: {len(entries)}")

    # 保留项目已有词库（医院行业词等），读现有词
    existing = set()
    with io.open(OURS, encoding="utf-8") as f:
        for ln in f:
            s = ln.strip()
            if s and not s.startswith("#") and len(s.split(",")) >= 3:
                existing.add(s.split(",")[0])

    # 转换：频率 = 从高到低（每行递减），type=common
    # Rime 权重分布：前 1000 常用词 500+，常用词 300-500，字 100-300，生僻 1-100
    total = len(entries)
    lines_out = [
        "# 南风输入法 基础词库（UTF-8）",
        "# 字段：word,pinyin,frequency,type",
        "# type: common=常用, industry=医院行业",
        "# 来源：Rime 明月拼音 (luna_pinyin.dict.yaml) 转换 + 医院行业词",
    ]
    freq = 1000
    count = 0
    seen = set()
    for i, (word, pinyin) in enumerate(entries):
        if word in seen:
            continue
        seen.add(word)
        # 行序越靠前越常用：频率按位置递减（前 5000 条保持较高权重）
        if i < 200:
            f = 1000 - i
        elif i < 5000:
            f = 500 - (i - 200) // 20
        else:
            f = max(1, 200 - (i - 5000) // 200)
        if f < 1:
            f = 1
        lines_out.append(f"{word},{pinyin},{f},common")
        count += 1

    # 追加医院行业词（已有词库中 type=industry 的）
    industry = []
    with io.open(OURS, encoding="utf-8") as f:
        for ln in f:
            s = ln.strip()
            if s and not s.startswith("#") and len(s.split(",")) >= 4 and s.split(",")[3] == "industry":
                industry.append(s)
    for s in industry:
        w = s.split(",")[0]
        if w not in seen:
            lines_out.append(s)
            seen.add(w)

    with io.open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines_out) + "\n")
    print(f"wrote {len(lines_out)} lines (incl header), unique words {count}")

if __name__ == "__main__":
    main()
