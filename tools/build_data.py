#!/usr/bin/env python3
# Copyright (c) 2026 醬倉頡 作者 (Jiang Cangjie authors)
# Free software, released under the MIT License (see LICENSE). 免費軟體,任何人皆可免費使用。
"""把開源的倉頡碼表 / 詞頻資料轉成輸入法使用的精簡資料檔。

用法:
  python build_data.py <cangjie5.base.dict.yaml> <essay.txt> <cangjie3.ibus.txt> <輸出資料夾>

輸入:
  cangjie5.base.dict.yaml  https://github.com/rime/rime-cangjie       (五代碼表)
  essay.txt                https://github.com/rime/rime-essay         (詞頻)
  cangjie3.ibus.txt        https://github.com/mike-fabian/ibus-table-chinese
                           tables/cangjie/cangjie3.txt                 (三代碼表,倉頡之友 chinesecj.com)
輸出:
  cangjie5.txt  每行: 倉頡碼<TAB>字      (同碼的字,常用字在前)
  cangjie3.txt  每行: 倉頡碼<TAB>字
  phrases.txt   每行: 詞<TAB>詞頻         (含單字頻率,依 Unicode 碼點排序 — 引擎靠這個順序做二分搜尋)
"""
import os
import re
import sys

CODE_RE = re.compile(r'[a-y]{1,5}')


def is_cjk(ch):
    o = ord(ch)
    return (0x2E80 <= o <= 0x2FDF or 0x3400 <= o <= 0x4DBF or 0x4E00 <= o <= 0x9FFF or
            0xF900 <= o <= 0xFAFF or 0x20000 <= o <= 0x3FFFF)


def read_cangjie5(path):
    """rime-cangjie 的 yaml 碼表: 資料在 '...' 那行之後,格式 字<TAB>碼[<TAB>...]"""
    rows, started = [], False
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if not started:
            if line.strip() == '...':
                started = True
            continue
        if not line or line.startswith('#'):
            continue
        p = line.split('\t')
        if len(p) < 2:
            continue
        ch, code = p[0], p[1]
        if len(ch) != 1 or not CODE_RE.fullmatch(code) or code[0] == 'x':   # x 開頭是變體碼
            continue
        rows.append((code, ch, 0))
    return rows


def read_cangjie3(path):
    """ibus-table 格式: BEGIN_TABLE ... END_TABLE,每行 碼<TAB>字<TAB>權重"""
    rows, inside = [], False
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if line.startswith('BEGIN_TABLE'):
            inside = True
            continue
        if line.startswith('END_TABLE'):
            break
        if not inside or not line or line.startswith('#'):
            continue
        p = line.split('\t')
        if len(p) < 2:
            continue
        code, ch = p[0], p[1]
        w = int(p[2]) if len(p) > 2 and p[2].isdigit() else 0
        if len(ch) != 1 or not CODE_RE.fullmatch(code) or not is_cjk(ch):
            continue
        rows.append((code, ch, w))
    return rows


def write_table(rows, path, by_weight):
    seen, out = set(), []
    for i, (code, ch, w) in enumerate(rows):
        if (code, ch) in seen:
            continue
        seen.add((code, ch))
        out.append((code, -w if by_weight else 0, i, ch))
    out.sort()          # 先依碼,同碼依權重(高的在前),再依原始順序
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        for code, _, _, ch in out:
            f.write(f'{code}\t{ch}\n')
    return len({c for c, *_ in out}), len(out)


def main(base5, essay, ibus3, out):
    os.makedirs(out, exist_ok=True)
    t5 = read_cangjie5(base5)
    t3 = read_cangjie3(ibus3)
    codes5 = write_table(t5, os.path.join(out, 'cangjie5.txt'), by_weight=False)
    codes3 = write_table(t3, os.path.join(out, 'cangjie3.txt'), by_weight=True)
    chars = {ch for _, ch, _ in t5} | {ch for _, ch, _ in t3}

    words = {}
    for line in open(essay, encoding='utf-8'):
        p = line.rstrip('\n').split('\t')
        if len(p) < 2 or not p[1].isdigit():
            continue
        w, fr = p[0], int(p[1])
        if not (1 <= len(w) <= 6) or not all(c in chars for c in w):
            continue
        if len(w) >= 2 and fr < 50:        # 太冷門的詞不收,避免誤判
            continue
        words[w] = max(words.get(w, 0), fr)
    with open(os.path.join(out, 'phrases.txt'), 'w', encoding='utf-8', newline='\n') as f:
        for w in sorted(words):            # Unicode 碼點排序: 引擎二分搜尋需要
            f.write(f'{w}\t{words[w]}\n')
    print('cangjie5: %d codes / %d entries' % codes5)
    print('cangjie3: %d codes / %d entries' % codes3)
    print('phrases :', len(words))


if __name__ == '__main__':
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    main(*sys.argv[1:5])
