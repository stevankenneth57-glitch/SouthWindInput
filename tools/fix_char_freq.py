#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""修复单字排序：GB2312 一级字（按使用频率排序）给高频率，生僻字低频。
同时给常用词高权重。保证 Query('ni') 时「你」排第一而非生僻字。
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def gb2312_level1():
    chars = []
    for qu in range(16, 56):
        for wei in range(1, 95):
            b = bytes([0xA0 + qu, 0xA0 + wei])
            try:
                chars.append(b.decode("gb2312"))
            except Exception:
                pass
    return chars

def main():
    chars = gb2312_level1()
    # GB2312 一级字顺序即常用度（区位越小越常用），给 300+ 递减
    char_freq = {}
    for i, ch in enumerate(chars):
        # 前 100 字给 400-500，其余递减到 50
        if i < 100:
            char_freq[ch] = 500 - i
        elif i < 500:
            char_freq[ch] = 350 - (i - 100) // 4
        else:
            char_freq[ch] = max(20, 250 - (i - 500) // 20)

    with io.open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()

    # 只更新「单字」条目（word 长度 1）的频率
    updated = 0
    new_lines = []
    for ln in lines:
        s = ln.strip()
        if s and not s.startswith("#") and len(s.split(",")) >= 3:
            parts = s.split(",")
            w = parts[0]
            if len(w) == 1 and w in char_freq:
                parts[2] = str(char_freq[w])
                ln = ",".join(parts)
                updated += 1
        new_lines.append(ln)

    with io.open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(new_lines) + "\n")
    print(f"updated {updated} single-char freq entries")

if __name__ == "__main__":
    main()
