#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""裁剪词库：只保留实用词条，缩小 bin 加快加载。
规则：
- freq >= 2 的词条全部保留（常用/高频）
- freq == 1 的词条：单字（GB2312 简体）保留，多字词仅保留「拼音命中高频音节」的
- 目标：73万 -> 30万以内，bin 从 29MB -> ~12MB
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

def main():
    simp = load_gb2312()
    with io.open(SRC, encoding="utf-8") as f:
        lines = f.read().splitlines()

    keep = []
    dropped = 0
    for ln in lines:
        s = ln.strip()
        if not s or s.startswith("#") or len(s.split(",")) < 3:
            keep.append(ln)
            continue
        parts = s.split(",")
        word, py, freq = parts[0], parts[1], int(parts[2])
        n_chars = len(word)
        if freq >= 2:
            keep.append(ln)
            continue
        # freq == 1：保留简体单字 + 2字以内词（生僻字多字词丢弃）
        if n_chars <= 2:
            if all(ch in simp for ch in word):
                keep.append(ln)
                continue
        dropped += 1

    with io.open(SRC, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(keep) + "\n")
    print(f"保留 {len(keep)} 行，丢弃 {dropped} 条低频生僻词")

if __name__ == "__main__":
    main()
