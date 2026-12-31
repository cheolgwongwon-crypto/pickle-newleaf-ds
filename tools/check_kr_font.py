#!/usr/bin/env python3
"""check_kr_font.py - static check that every non-ASCII character inside the
game's C string literals is supported by the composable Johab engine.

Supported: modern Hangul syllables U+AC00..U+D7A3 (all 11,172 compose
dynamically in source/font_kr.h), the 14 standalone consonants
ㄱ ㄴ ㄷ ㄹ ㅁ ㅂ ㅅ ㅇ ㅈ ㅊ ㅋ ㅌ ㅍ ㅎ (U+3131, 3134, 3137, 3139, 3141,
3142, 3145, 3147, 3148, 314A, 314B, 314C, 314D, 314E — the 14 Pickles),
the legendary 15th double consonant ㅃ (U+3143, 빠밤이) and the middle dot
U+00B7 + hearts U+2665/U+2764.  ASCII 0x20..0x7E uses
the classic 5x7 font.  Any other non-ASCII code point (a stray full-width
comma, arrow, emoji, ...) would render as a '?' fallback, so it fails.

Exit 0 = all Korean UI characters are covered (zero missing tofu boxes).
"""
import re
import sys

SRC = ["source/world.c", "source/systems.c", "source/play.c", "source/cutscene.c",
       "source/render.c", "source/ui.c", "source/gfx.c", "source/main.c"]
# 0x3143 = ㅃ (빠밤이).  The typographic symbols below are drawn by gfx.c
# through the 5x7 ASCII alias table (cp_alias): ★ ▶ ▼ → ← ↑ ↓ ↔ ↕ … — – 「 」 ×
EXTRA_OK = {0x314C, 0x00B7, 0x2665, 0x2764, 0x3143,
            0x3131, 0x3134, 0x3137, 0x3139, 0x3141, 0x3142, 0x3145,
            0x3147, 0x3148, 0x314A, 0x314B, 0x314D, 0x314E,
            0x2605, 0x2606, 0x25B6, 0x25B8, 0x25C0, 0x25BC, 0x25B2,
            0x2190, 0x2191, 0x2192, 0x2193, 0x2194, 0x2195, 0x2026,
            0x2014, 0x2013, 0x300C, 0x300D, 0x00D7}
str_re = re.compile(r'"(?:\\.|[^"\\])*"')

bad = []
total_cp = 0
hangul_cp = set()
for path in SRC:
    try:
        text = open(path, encoding="utf-8").read()
    except FileNotFoundError:
        continue
    # strip comments so Korean comments do not count as UI text
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    for m in str_re.finditer(text):
        lit = m.group(0)[1:-1]
        # handle \xNN escapes by converting them to bytes then decoding utf-8
        try:
            val = lit.encode("utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8")
        except Exception:
            val = lit
        for ch in val:
            cp = ord(ch)
            if cp < 0x80:
                continue
            total_cp += 1
            if 0xAC00 <= cp <= 0xD7A3:
                hangul_cp.add(cp)
            elif cp in EXTRA_OK:
                pass
            else:
                bad.append((path, ch, hex(cp)))

print("check_kr_font: %d non-ASCII code points in UI strings, %d distinct Hangul syllables"
      % (total_cp, len(hangul_cp)))
if bad:
    for path, ch, hx in bad:
        print("UNSUPPORTED code point %s (%s) in %s" % (hx, ch, path))
    sys.exit(1)
if total_cp == 0:
    print("no Korean strings found (unexpected)")
    sys.exit(1)
print("check_kr_font ok: all Korean UI characters are covered by the Johab engine (zero tofu)")
