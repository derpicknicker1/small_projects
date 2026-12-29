#!/usr/bin/env python3
"""Erzeugt die Icon-Tabelle aus tools/icons.txt.

Aufruf: python3 -I tools/gen_icons.py <_variables.scss aus MaterialDesign-Webfont v7.4.47>
"""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
codes = dict(re.findall(r'"([a-z0-9-]+)": (F[0-9A-F]{4})\b', pathlib.Path(sys.argv[1]).read_text()))
names = sorted(set((root / "tools/icons.txt").read_text().split()))
missing = [n for n in names if n not in codes]
if missing:
    sys.exit(f"Unbekannte Icons: {', '.join(missing)}")

def utf8(code):
    return "".join(f"\\x{b:02X}" for b in chr(int(code, 16)).encode())

rows = "\n".join(f'    {{"{n}", "{utf8(codes[n])}"}},' for n in names)
(root / "config/components/cat_printer/icons.h").write_text(
    "#pragma once\n// Erzeugt von tools/gen_icons.py\n\nnamespace esphome::cat_printer {\n\n"
    "struct Icon {\n  const char *name;\n  const char *utf8;\n};\n\n"
    f"static constexpr Icon ICONS[] = {{\n{rows}\n}};\n\n}}  // namespace esphome::cat_printer\n"
)
glyphs = "".join(f'- "\\U{int(codes[n], 16):08X}"  # {n}\n' for n in names)
(root / "config/catprinter_icons.yaml").write_text("# Erzeugt von tools/gen_icons.py\n" + glyphs)
print(len(names), "Icons")
