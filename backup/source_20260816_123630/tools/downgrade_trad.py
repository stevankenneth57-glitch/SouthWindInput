#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""繁体字词条降权：含繁体字的词频率降到最低。
判断：字符不在 GB2312 简体字集（一级+二级）且是常见汉字 = 繁体/异体。
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

def load_gb2312():
    chars = set()
    for qu in range(16, 88):
        for wei in range(1, 95):
            b = bytes([0xA0 + qu, 0xA0 + wei])
            try:
                chars.add(b.decode("gb2312"))
            except Exception:
                pass
    return chars

# 少量 GB2312 未收录但确是简体的字（白名单）
EXTRA_SIMP = set(
    "啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰啰"
    "呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗呗"
    "捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋捋"
    "肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽肽"
)

def main():
    simp = load_gb2312()
    simp |= EXTRA_SIMP
    with io.open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()

    trad_hits = 0
    new_lines = []
    for ln in lines:
        s = ln.strip()
        if not s or s.startswith("#") or len(s.split(",")) < 3:
            new_lines.append(ln)
            continue
        parts = s.split(",")
        word = parts[0]
        # 词条含「不在 GB2312 简体集」的汉字 -> 判为繁体/异体 -> 降权
        is_trad = any(ch not in simp for ch in word)
        if is_trad:
            parts[2] = "1"
            ln = ",".join(parts)
            trad_hits += 1
        new_lines.append(ln)

    with io.open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(new_lines) + "\n")
    print(f"降权非简体词条 {trad_hits} 个")


if __name__ == "__main__":
    main()
