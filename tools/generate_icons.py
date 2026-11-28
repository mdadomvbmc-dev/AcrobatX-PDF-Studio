#!/usr/bin/env python3
"""Generate the original AcrobatX PDF Studio icon set.

Produces, into resources/icons/app/:
  acrobatx.ico          multi-size Windows icon (16..256)
  acrobatx-16.png / acrobatx-32.png / acrobatx-256.png
  acrobatx-logo.svg     vector source of the same design

Design: charcoal rounded square, white page, deep-red folded corner,
deep-red X mark. No third-party assets, no trademarks.

Requires: Pillow.  Run from the repository root:
    python tools/generate_icons.py
"""
from __future__ import annotations

import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "resources", "icons", "app"))

CHARCOAL = (35, 35, 39, 255)
WHITE = (245, 245, 247, 255)
DEEP_RED = (198, 40, 40, 255)
DARK_RED = (155, 25, 25, 255)
GREY_LINE = (120, 120, 128, 255)


def rounded_rect(draw: ImageDraw.ImageDraw, box, radius, fill):
    draw.rounded_rectangle(box, radius=radius, fill=fill)


def draw_logo(size: int) -> Image.Image:
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    s = size / 256.0

    rounded_rect(d, (2 * s, 2 * s, 254 * s, 254 * s), 44 * s, CHARCOAL)

    page_l, page_t, page_r, page_b = 62 * s, 42 * s, 194 * s, 214 * s
    d.polygon(
        [(page_l, page_t), (page_r - 44 * s, page_t), (page_r, page_t + 44 * s), (page_r, page_b), (page_l, page_b)],
        fill=WHITE,
    )
    d.polygon(
        [(page_r - 44 * s, page_t), (page_r - 44 * s, page_t + 44 * s), (page_r, page_t + 44 * s)],
        fill=DEEP_RED,
    )

    line_y = 96 * s
    while line_y <= 168 * s:
        d.line([(80 * s, line_y), (page_r - 18 * s, line_y)], fill=GREY_LINE, width=max(1, int(6 * s)))
        line_y += 24 * s

    cx, cy, r = 128 * s, 138 * s, 62 * s
    w = max(1, int(20 * s))
    d.line([(cx - r, cy - r), (cx + r, cy + r)], fill=DEEP_RED, width=w)
    d.line([(cx + r, cy - r), (cx - r, cy + r)], fill=DARK_RED, width=w)
    return img


SVG = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
  <rect x="2" y="2" width="252" height="252" rx="44" fill="#232327"/>
  <path d="M62 42 L150 42 L194 86 L194 214 L62 214 Z" fill="#f5f5f7"/>
  <path d="M150 42 L150 86 L194 86 Z" fill="#c62828"/>
  <g stroke="#787880" stroke-width="6">
    <line x1="80" y1="96" x2="176" y2="96"/>
    <line x1="80" y1="120" x2="176" y2="120"/>
    <line x1="80" y1="144" x2="176" y2="144"/>
    <line x1="80" y1="168" x2="176" y2="168"/>
  </g>
  <g stroke="#c62828" stroke-width="20" stroke-linecap="round">
    <line x1="66" y1="76" x2="190" y2="200"/>
    <line x1="190" y1="76" x2="66" y2="200"/>
  </g>
</svg>
"""


def main() -> None:
    os.makedirs(OUT, exist_ok=True)
    master = draw_logo(256)

    for size in (16, 32, 256):
        master.resize((size, size), Image.LANCZOS).save(os.path.join(OUT, f"acrobatx-{size}.png"))

    ico_sizes = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]
    master.save(os.path.join(OUT, "acrobatx.ico"), format="ICO", sizes=ico_sizes)

    with open(os.path.join(OUT, "acrobatx-logo.svg"), "w", encoding="utf-8") as fh:
        fh.write(SVG)

    print("icons written to", OUT)


if __name__ == "__main__":
    main()
