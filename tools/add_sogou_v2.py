#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""搜狗词汇优化 v2 落库（2026-08-16 穷举实测数据）：
1. 国旗 emoji（20 国）+ 更多语义 emoji
2. 带圈数字/符号候选（⑩①⑨…）
3. 专名降权：城市/国家名 freq 下调（搜狗实测：背景>北京、没过>美国）
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# (word, pinyin, freq) —— 国旗/语义 emoji（freq=主词-5 动态处理）
FLAGS = [
    ("🇨🇳", "zhong guo", -5), ("🇯🇵", "ri ben", -5), ("🇰🇷", "han guo", -5),
    ("🇫🇷", "fa guo", -5), ("🇩🇪", "de guo", -5), ("🇬🇧", "ying guo", -5),
    ("🇷🇺", "e luo si", -5), ("🇮🇳", "yin du", -5), ("🇦🇺", "ao da li ya", -5),
    ("🇺🇸", "mei guo", -5), ("🇮🇹", "yi da li", -5), ("🇪🇸", "xi ban ya", -5),
    ("🇨🇦", "jia na da", -5), ("🇧🇷", "ba xi", -5), ("🇸🇬", "xin jia po", -5),
    ("🇲🇾", "ma lai xi ya", -5), ("🇹🇭", "tai guo", -5), ("🇻🇳", "yue nan", -5),
    ("🇹🇷", "tu er qi", -5), ("🇰🇵", "chao xian", -5),
]

# 语义 emoji（穷举实测：几乎每个常用音节都有 emoji 第 2-3 位）
SEMANTIC = [
    ("📖", "xue xi", -5), ("❓", "wen ti", -5), ("👪", "jia ting", -5),
    ("👭", "jie mei", -5), ("👬", "xiong di", -5), ("👩‍🎓", "xue sheng", -5),
    ("🏥", "yi yuan", -5), ("💉", "zhu she", -5), ("⬆️", "shang", -5),
    ("⬇️", "xia", -5), ("❄️", "leng", -5), ("🐮", "niu", -5),
    ("🐦", "niao", -5), ("🐍", "she", -5), ("🚹", "nan", -5),
    ("🚺", "nv", -5), ("🍜", "mian", -5), ("💰", "qian", -5),
    ("😚", "qin", -5), ("😒", "qie", -5), ("🤕", "teng", -5),
    ("⏹️", "ting", -5), ("🪣", "tong", -5), ("🔒", "suo", -5),
    ("🈚", "wu", -5), ("🆕", "xin", -5), ("🈶", "you", -5),
    ("☁️", "yun", -5), ("😎", "shuai", -5), ("🍋", "suan", -5),
    ("👄", "zui", -5), ("🀄", "zhong", -5), ("🥵", "re", -5),
    ("👎", "ruo", -5), ("😍", "se", -5), ("😳", "sha", -5),
    ("🐍", "she", -5), ("📚", "shu", -5), ("🏃‍♀️", "pao", -5),
    ("🐱", "mao", -5), ("🈵", "man", -5), ("🐉", "long", -5),
    ("😭", "ku", -5), ("🈳", "kong", -5), ("🉑", "ke", -5),
    ("👀", "kan", -5), ("🆚", "bi", -5), ("🙅‍♀️", "bu", -5),
    ("😔", "ai", -5), ("⬜", "bai", -5), ("🌿", "cao", -5),
    ("🤔", "kao", -5), ("😅", "ha", -5), ("🤗", "bao", -5),
]

# 带圈数字/符号候选（搜狗：shi 第5位 ⑩、yi 第5位 ①、jiu 第5位 ⑨）
CIRCLED = [
    ("①", "yi", 700), ("②", "er", 700), ("③", "san", 700), ("④", "si", 700),
    ("⑤", "wu", 700), ("⑥", "liu", 700), ("⑦", "qi", 700), ("⑧", "ba", 700),
    ("⑨", "jiu", 700), ("⑩", "shi", 700),
]

# 专名降权：城市/国家（搜狗实测：日常词优先于专名）
PLACE_DOWN = [
    "北京", "上海", "广州", "深圳", "成都", "武汉", "杭州", "南京", "天津", "重庆",
    "西安", "苏州", "郑州", "长沙", "东莞", "沈阳", "青岛", "大连", "厦门", "福州",
    "济南", "昆明", "哈尔滨", "合肥", "南昌", "贵阳", "太原", "长春", "石家庄", "南宁",
    "兰州", "乌鲁木齐", "呼和浩特", "银川", "西宁", "拉萨",
    "中国", "美国", "日本", "韩国", "法国", "德国", "英国", "俄罗斯", "印度", "澳大利亚",
    "意大利", "西班牙", "加拿大", "巴西", "新加坡", "马来西亚", "泰国", "越南", "土耳其", "朝鲜",
]


def main():
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    # 主词 freq 表（用于 emoji freq = 主词 - 5）
    main_freq = {}
    main_word = {}
    for ln in lines:
        parts = ln.split(',')
        if len(parts) < 3:
            continue
        w, py = parts[0], parts[1]
        try:
            fq = int(parts[2])
        except ValueError:
            continue
        if w not in main_freq or fq > main_freq[w]:
            main_freq[w] = fq
        main_word[(w, py)] = fq

    existing = set(main_word.keys())

    # 追加新词条
    added = []
    for word, py, freq in FLAGS + SEMANTIC:
        if (word, py) in existing:
            continue
        main = None
        # 找主词（同 pinyin 的最高 freq 词条）
        best = 0
        for (w2, py2), f2 in main_word.items():
            if py2 == py and f2 > best:
                best = f2
        f = max(600, best - 5) if best > 0 else 900
        added.append(f"{word},{py},{f},{'emoji' if ord(word[0]) > 0x2000 else 'common'}")
    for word, py, freq in CIRCLED:
        if (word, py) not in existing:
            added.append(f"{word},{py},{freq},symbol")

    # 专名降权
    down = 0
    new_lines = []
    for ln in lines:
        parts = ln.split(',')
        if len(parts) >= 3 and parts[0] in PLACE_DOWN:
            try:
                fq = int(parts[2])
            except ValueError:
                new_lines.append(ln)
                continue
            if fq > 760:  # 只降高 freq 的专名（日常词 800+ 之下）
                parts[2] = str(760)
                ln = ','.join(parts)
                down += 1
        new_lines.append(ln)

    if added:
        new_lines.extend(added)
    with io.open(SRC, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(new_lines) + '\n')

    print(f"追加 {len(added)} 条（国旗 {len(FLAGS)} + 语义 {len(SEMANTIC)} + 带圈 {len(CIRCLED)}）")
    print(f"专名降权 {down} 条")


if __name__ == '__main__':
    main()
