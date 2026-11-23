#!/usr/bin/env python3
"""Generate the app's pixel CJK fonts from the string literals it actually uses.

Reads every string literal in main/*.c (comments and log calls skipped), adds
printable ASCII, and runs lv_font_conv on the Fusion Pixel 12px font at the
four sizes the UI uses (12/24/36/48). The 12px source font is drawn on a 12px
grid, so integer multiples stay crisp with 1 bpp.

The full font file is not committed (7 MB); download it into assets/fonts/ first,
see assets/fonts/README.md. Usage: python3 tools/gen_fonts.py
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FONT = ROOT / "assets/fonts/fusion-pixel-12px-proportional-zh_hans.ttf"
OUT = ROOT / "main/gen"
SIZES = (12, 24, 36, 48)
SOURCES = sorted((ROOT / "main").glob("*.c"))
LOG_CALL = re.compile(r"\b(ESP_LOG[EWIDV]|printf|puts)\s*\(")
STRING = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
# 运行时拼出来的文字里可能出现、但字面量里没有的字。
EXTRA = "0123456789$.-:%+万"


def used_chars() -> str:
    chars: set[str] = set()
    for path in SOURCES:
        src = COMMENT.sub("", path.read_text(encoding="utf-8"))
        for line in src.splitlines():
            if LOG_CALL.search(line):
                continue
            for lit in STRING.findall(line):
                chars.update(ch for ch in lit if ord(ch) >= 0x80)
    chars.update(ch for ch in EXTRA if ord(ch) >= 0x80)
    return "".join(sorted(chars))


def patch_for_lvgl9(path: Path) -> None:
    """lv_font_conv 1.5.2 still emits the LVGL 8 glyph cache; LVGL 9 removed it."""
    src = path.read_text(encoding="utf-8")
    src = re.sub(r"#ifdef LV_LVGL_H_INCLUDE_SIMPLE\n#include \"lvgl.h\"\n#else\n#include \"lvgl/lvgl.h\"\n#endif",
                 '#include "lvgl.h"', src)
    src = src.replace("static  lv_font_fmt_txt_glyph_cache_t cache;\n", "")
    src = src.replace("#if LV_VERSION_CHECK(8, 0, 0)\n    .cache = &cache\n#endif\n", "")
    # 生成命令里带本机绝对路径，换成仓库相对路径。
    src = src.replace(str(ROOT) + "/", "")
    path.write_text(src, encoding="utf-8")


def main() -> int:
    if not FONT.exists():
        print(f"missing {FONT.relative_to(ROOT)}; see assets/fonts/README.md", file=sys.stderr)
        return 1
    symbols = used_chars()
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "font_symbols.txt").write_text(symbols + "\n", encoding="utf-8")
    for size in SIZES:
        name = f"zh_px_{size}"
        cmd = [
            "npx", "-y", "lv_font_conv@1.5.2",
            "--font", str(FONT), "--range", "0x20-0x7E", "--symbols", symbols,
            "--size", str(size), "--bpp", "1", "--format", "lvgl", "--no-compress",
            "--output", str(OUT / f"{name}.c"),
        ]
        subprocess.run(cmd, check=True)
        patch_for_lvgl9(OUT / f"{name}.c")
    print(f"fonts: {len(symbols)} CJK/other glyphs + ASCII, sizes {SIZES}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
