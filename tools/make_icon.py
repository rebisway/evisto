# Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

# Draws the icon of the application: slides as discs around a wheel, the first one at the top highlighted.
# Writes icons/evisto-{16,32,48,256}.png and icons/evisto.ico. Needs Pillow.

import math
import os
from PIL import Image, ImageDraw

SS = 4                                          # supersampling, for smooth edges
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "icons")


def draw(size):
    s = size * SS
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # rounded square background
    d.rounded_rectangle((0, 0, s - 1, s - 1), radius=s * 0.22, fill=(27, 30, 38, 255))
    c = s / 2
    ring = s * 0.33                             # radius of the wheel
    disc = s * 0.085                            # radius of a slide
    count = 8
    d.ellipse((c - ring, c - ring, c + ring, c + ring), outline=(58, 64, 80, 255), width=max(1, int(s * 0.018)))
    for i in range(count):
        a = math.pi / 2 - i * 2 * math.pi / count   # first slide at the top, clockwise
        x, y = c + ring * math.cos(a), c - ring * math.sin(a)
        r = disc * (1.6 if i == 0 else 1.0)
        col = (90, 160, 255, 255) if i == 0 else (112, 124, 150, 255)
        d.ellipse((x - r, y - r, x + r, y + r), fill=col)
        if i == 0 and size >= 32:
            # lines of text on the current slide
            for k, w in enumerate((0.62, 0.8, 0.5)):
                ly = y - r * 0.32 + k * r * 0.32
                lw = r * w
                d.rounded_rectangle((x - lw, ly - r * 0.07, x + lw, ly + r * 0.07), radius=r * 0.07, fill=(235, 242, 255, 255))
    # centre: the title of the talk
    cr = s * 0.1
    d.ellipse((c - cr, c - cr, c + cr, c + cr), fill=(255, 200, 70, 255))
    return img.resize((size, size), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    images = {}
    for size in (16, 32, 48, 256):
        images[size] = draw(size)
        images[size].save(os.path.join(OUT, "evisto-%d.png" % size))
    images[256].save(os.path.join(OUT, "evisto.ico"), sizes=[(16, 16), (32, 32), (48, 48), (256, 256)],
                     append_images=[images[16], images[32], images[48]])


if __name__ == "__main__":
    main()
