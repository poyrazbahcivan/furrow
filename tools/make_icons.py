#!/usr/bin/env python3
"""Render the ops console app icons (graphite square, three furrow bars, the last in cyan)."""
import cairo

def bar(c, x, y, w, h):
    r = h / 2
    c.new_sub_path()
    c.arc(x + w - r, y + r, r, -1.5708, 1.5708)
    c.arc(x + r, y + r, r, 1.5708, 4.7124)
    c.close_path()

def icon(path, size, maskable=False):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size)
    c = cairo.Context(s)
    c.scale(size / 64, size / 64)
    c.set_source_rgb(0x0c / 255, 0x0f / 255, 0x13 / 255)
    if maskable:
        c.paint()
        c.translate(32, 32); c.scale(0.72, 0.72); c.translate(-32, -32)   # keep inside the safe zone
    else:
        r = 12
        c.new_sub_path()
        for cx, cy, a in ((64 - r, r, -1.5708), (64 - r, 64 - r, 0), (r, 64 - r, 1.5708), (r, r, 3.1416)):
            c.arc(cx, cy, r, a, a + 1.5708)
        c.close_path(); c.fill()
    light = (0xe7 / 255, 0xeb / 255, 0xf0 / 255)
    for (x, y, w), col in zip(((12, 15, 40), (12, 28.5, 29), (12, 42, 15)), (light, light, (0x3f / 255, 0xd2 / 255, 0xf5 / 255))):
        c.set_source_rgb(*col); bar(c, x, y, w, 7); c.fill()
    s.write_to_png(path)

for p, n, m in (("site/ops/icons/icon-192.png", 192, False), ("site/ops/icons/icon-512.png", 512, False),
                ("site/ops/icons/icon-maskable-512.png", 512, True)):
    icon(p, n, m)
print("icons written")
