#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""修复 emoji 词条 freq：动态取「主词当前 freq - 5」（保证主词排 emoji 前）
搜狗实测：hao → 好(1) 👌(2)；emoji 永远在第 2 位，不能超过主词
"""
import io

SRC = r"C:\Users\Administrator\Documents\SouthWindInput\core\src\dictionary\basic_dict.csv"

# emoji/颜文字词条 -> 主词（用于取 freq）
MAIN = {
    "👋:ni hao": "你好", "👋:zai jian": "再见",
    "🎮:you xi": "游戏", "🖥️:dian nao": "电脑", "📱:shou ji": "手机",
    "👩‍⚕️:yi sheng": "医生", "🦀🦀:xie xie": "谢谢", "👬:peng you": "朋友",
    "😰:ya li": "压力", "🌟:xi wang": "希望", "👩‍🏫:lao shi": "老师",
    "🔛:da kai": "打开", "🧳:xing li": "行李", "㊗️:gong xi": "恭喜",
    "👜:bao bao": "包包", "💚:lv": "绿", "👌:hao": "好",
    "⌚️:shi jian": "时间", "🈷:yue": "月", "❤️:ai": "爱",
    "😄:ha ha": "哈哈", "🎉:gong xi": "恭喜",
    "(*´▽｀)ノノ:ni hao": "你好", "Thanks♪(･ω･)ﾉ:xie xie": "谢谢",
    "ヾ(￣▽￣)Bye~Bye~:zai jian": "再见",
}

def main():
    with io.open(SRC, encoding='utf-8') as f:
        lines = f.read().splitlines()

    # 主词当前 freq
    main_freq = {}
    for ln in lines:
        parts = ln.split(',')
        if len(parts) >= 3 and parts[0] in MAIN.values():
            try:
                fq = int(parts[2])
            except ValueError:
                continue
            if parts[0] not in main_freq or fq > main_freq[parts[0]]:
                main_freq[parts[0]] = fq

    fixed = 0
    new_lines = []
    for ln in lines:
        parts = ln.split(',')
        if len(parts) >= 4 and parts[3] == 'emoji':
            key = parts[0] + ":" + parts[1]
            if key in MAIN:
                main = MAIN[key]
                mf = main_freq.get(main)
                if mf is not None:
                    new_f = max(600, mf - 5)
                    if new_f != int(parts[2]):
                        parts[2] = str(new_f)
                        ln = ','.join(parts)
                        fixed += 1
        new_lines.append(ln)

    with io.open(SRC, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(new_lines) + '\n')
    print(f"修复 {fixed} 条 emoji freq（主词-5）")
    for k, v in MAIN.items():
        print(f"  {k} -> {main_freq.get(v, '?' )}")

if __name__ == '__main__':
    main()
