#!/usr/bin/env python3
"""The pictures of Z Warriors' name screen (the approved template, mods-zwarriors/previa_nome.py): the warrior's card,
the keyboard's panel, its keys, the action buttons, Shin's balloon and its tail (port/tbo/ui/zw_n_*.png).
Sizes and corners: include/menu/zw_sizes.h, sZwNArtSize."""
import pathlib
from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).resolve().parents[2] / "port/tbo/ui"
K = 4


def box(name, w, h, r, c0, c1, line, lw, shine=0):
    g = Image.new("RGBA", (1, 2))
    g.putdata([c0 + (c0[3] if len(c0) > 3 else 255,) if len(c0) == 3 else c0, c1 + (255,) if len(c1) == 3 else c1])
    g = g.resize((w * K, h * K), Image.BICUBIC)
    m = Image.new("L", (w * K, h * K), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, w * K - 1, h * K - 1), r * K, fill=255)
    out = Image.new("RGBA", (w * K, h * K))
    out.paste(g, (0, 0), m)
    d = ImageDraw.Draw(out)
    if shine:
        hl = Image.new("RGBA", out.size)
        ImageDraw.Draw(hl).rounded_rectangle((lw * K + 6 * K, lw * K + 4 * K, w * K - lw * K - 6 * K, h * K // 2), r * K // 2, fill=(255, 255, 255, shine))
        out.alpha_composite(hl)
    if line:
        d.rounded_rectangle((0, 0, w * K - 1, h * K - 1), r * K, outline=line, width=lw * K)
    out.resize((w, h), Image.LANCZOS).save(OUT / (name + ".png"))


box("zw_n_card", 300, 300, 60, (52, 62, 150), (26, 30, 84), (255, 210, 80, 255), 6)
box("zw_n_panel", 200, 200, 40, (18, 22, 64, 205), (18, 22, 64, 205), (130, 140, 255, 140), 3)
box("zw_n_key", 200, 136, 40, (76, 90, 196), (44, 52, 132), (150, 160, 255, 170), 3, 26)
box("zw_n_key_sel", 200, 136, 40, (255, 226, 120), (240, 146, 28), (255, 255, 255, 255), 5, 60)
for n, a, b in (("blue", (84, 98, 200), (50, 60, 150)), ("red", (222, 82, 92), (160, 40, 60)),
                ("purple", (112, 92, 222), (70, 50, 170)), ("green", (60, 200, 120), (20, 140, 80))):
    box("zw_n_" + n, 400, 100, 50, a, b, (255, 255, 255, 210), 3, 34)
box("zw_n_balloon", 300, 300, 70, (255, 255, 255), (255, 255, 255), (110, 80, 210, 255), 7)

im = Image.new("RGBA", (120 * K, 112 * K))
d = ImageDraw.Draw(im)
pts = [(0, 6 * K), (112 * K, 104 * K), (0, 80 * K)]
d.polygon(pts, fill=(255, 255, 255, 255))
d.line([(0, 6 * K), (112 * K, 104 * K), (0, 80 * K)], fill=(110, 80, 210, 255), width=7 * K, joint="curve")
d.rectangle((0, 10 * K, 9 * K, 76 * K), fill=(255, 255, 255, 255))
im.resize((120, 112), Image.LANCZOS).save(OUT / "zw_n_tail.png")
print("ok")
