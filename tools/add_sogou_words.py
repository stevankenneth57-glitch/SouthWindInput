#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""搜狗词汇优化落库：emoji 关联 + 颜文字 + 网络词/谐音梗（2026-08-16 实测数据）
emoji/颜文字 freq 设为主词 -5 左右（排第 2 候选）；网络词 freq 860-900
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# (word, pinyin, freq) —— 搜狗实测：高频词第 2 候选为 emoji
EMOJI = [
    ("👋", "ni hao", 975),          # 你好
    ("👋", "zai jian", 975),        # 再见
    ("🎮", "you xi", 975),          # 游戏
    ("🖥️", "dian nao", 975),        # 电脑
    ("📱", "shou ji", 975),         # 手机
    ("👩‍⚕️", "yi sheng", 975),      # 医生
    ("🦀🦀", "xie xie", 975),       # 谢谢（谐音梗）
    ("👬", "peng you", 975),        # 朋友
    ("😰", "ya li", 975),           # 压力
    ("🌟", "xi wang", 975),         # 希望
    ("👩‍🏫", "lao shi", 975),        # 老师
    ("🔛", "da kai", 975),          # 打开
    ("🧳", "xing li", 975),         # 行李
    ("㊗️", "gong xi", 975),         # 恭喜
    ("👜", "bao bao", 975),         # 包包
    ("💚", "lv", 970),              # 绿
    ("👌", "hao", 975),             # 好
    ("⌚️", "shi jian", 975),        # 时间
    ("🈷", "yue", 975),             # 月
    ("❤️", "ai", 975),              # 爱（补充）
    ("😄", "ha ha", 975),           # 哈哈
    ("🎉", "gong xi", 965),         # 恭喜（第二 emoji）
]

# 颜文字（搜狗实测：你好/谢谢/再见 候选含颜文字）
EMOTICON = [
    ("(*´▽｀)ノノ", "ni hao", 970),
    ("Thanks♪(･ω･)ﾉ", "xie xie", 970),
    ("ヾ(￣▽￣)Bye~Bye~", "zai jian", 970),
]

# 网络词/谐音梗/新词（拼音为全拼，简拼可命中）
NETWORDS = [
    ("永远的神", "yong yuan de shen", 900),   # yyds
    ("王者荣耀", "wang zhe rong yao", 900),
    ("麻麻", "ma ma", 880),                    # 妈妈 网络写法
    ("磕糖", "ke tang", 860),
    ("嗑糖", "ke tang", 850),
    ("内卷", "nei juan", 880),
    ("躺平", "tang ping", 880),
    ("摆烂", "bai lan", 880),
    ("破防", "po fang", 880),
    ("绝绝子", "jue jue zi", 860),
    ("好家伙", "hao jia huo", 880),
    ("沙雕", "sha diao", 860),
    ("集美", "ji mei", 860),
    ("栓Q", "shuan q", 850),
    ("芭比Q", "ba bi q", 850),
    ("duck不必", "duck bu bi", 840),
    ("YYDS", "yyds", 800),                     # 原文（简拼兜底）
    ("QAQ", "qaq", 800),
]

def main():
    with io.open(SRC, encoding='utf-8') as f:
        existing = set()
        lines = f.read().splitlines()
        for ln in lines:
            s = ln.strip()
            if not s or s.startswith('#'):
                continue
            parts = s.split(',')
            if len(parts) >= 3:
                existing.add((parts[0], parts[1]))

    added = 0
    new_lines = []
    for word, py, freq in EMOJI + EMOTICON + NETWORDS:
        if (word, py) in existing:
            continue
        new_lines.append(f"{word},{py},{freq},emoji")
        added += 1

    if new_lines:
        with io.open(SRC, 'a', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(new_lines) + '\n')

    print(f"新增 {added} 条（emoji {len(EMOJI)} + 颜文字 {len(EMOTICON)} + 网络词 {len(NETWORDS)}）")

if __name__ == '__main__':
    main()
