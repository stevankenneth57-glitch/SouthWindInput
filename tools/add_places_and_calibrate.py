#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""补全缺失国家/城市专名词条（freq 760 统一降权）+ 通用 emoji freq 校准
emoji freq = 同 pinyin 最高主词 freq - 5（保证主词排 emoji 前）
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# 缺失的国家/城市（word, pinyin）——freq 760（专名统一降权）
PLACES = [
    ("美国", "mei guo"), ("德国", "de guo"), ("法国", "fa guo"), ("英国", "ying guo"),
    ("俄罗斯", "e luo si"), ("澳大利亚", "ao da li ya"), ("马来西亚", "ma lai xi ya"),
    ("朝鲜", "chao xian"), ("韩国", "han guo"), ("印度尼西亚", "yin du ni xi ya"),
    ("菲律宾", "fei lv bin"), ("缅甸", "mian dian"), ("巴基斯坦", "ba ji si tan"),
    ("孟加拉国", "meng jia la guo"), ("斯里兰卡", "si li lan ka"), ("尼泊尔", "ni bo er"),
    ("广州", "guang zhou"), ("苏州", "su zhou"), ("武汉", "wu han"), ("郑州", "zheng zhou"),
    ("长沙", "chang sha"), ("东莞", "dong guan"), ("沈阳", "shen yang"), ("青岛", "qing dao"),
    ("大连", "da lian"), ("厦门", "xia men"), ("福州", "fu zhou"), ("济南", "ji nan"),
    ("昆明", "kun ming"), ("哈尔滨", "ha er bin"), ("合肥", "he fei"), ("南昌", "nan chang"),
    ("贵阳", "gui yang"), ("太原", "tai yuan"), ("长春", "chang chun"),
    ("石家庄", "shi jia zhuang"), ("南宁", "nan ning"), ("兰州", "lan zhou"),
    ("乌鲁木齐", "wu lu mu qi"), ("呼和浩特", "hu he hao te"), ("银川", "yin chuan"),
    ("西宁", "xi ning"), ("拉萨", "la sa"), ("海口", "hai kou"), ("三亚", "san ya"),
    ("宁波", "ning bo"), ("无锡", "wu xi"), ("佛山", "fo shan"), ("泉州", "quan zhou"),
]


def main():
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    existing = set()
    main_freq_by_py = {}  # pinyin -> 最高 freq（非 emoji）
    for ln in lines:
        parts = ln.split(',')
        if len(parts) < 3:
            continue
        w, py = parts[0], parts[1]
        try:
            fq = int(parts[2])
        except ValueError:
            continue
        existing.add((w, py))
        is_emoji = len(parts) >= 4 and parts[3] == 'emoji'
        if not is_emoji:
            if py not in main_freq_by_py or fq > main_freq_by_py[py]:
                main_freq_by_py[py] = fq

    # 1. 补专名词条
    added = 0
    for w, py in PLACES:
        if (w, py) not in existing:
            lines.append(f"{w},{py},760,common")
            existing.add((w, py))
            added += 1
            # 同步更新主词 freq 表（供 emoji 校准）
            if py not in main_freq_by_py or 760 > main_freq_by_py[py]:
                main_freq_by_py[py] = 760

    # 2. emoji freq 校准（同 pinyin 最高主词 - 5）
    fixed = 0
    new_lines = []
    for ln in lines:
        parts = ln.split(',')
        if len(parts) >= 4 and parts[3] == 'emoji':
            best = main_freq_by_py.get(parts[1], 0)
            new_f = max(600, best - 5) if best > 0 else 900
            if new_f != int(parts[2]):
                parts[2] = str(new_f)
                ln = ','.join(parts)
                fixed += 1
        new_lines.append(ln)

    with io.open(SRC, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(new_lines) + '\n')
    print(f"补专名 {added} 条，emoji 校准 {fixed} 条")


if __name__ == '__main__':
    main()
