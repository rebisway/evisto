# Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

# Draws the splash screen as a picture: the icon, the name and the version, as in the middle of the animation of
# src/app/app_splash.cpp. Writes docs/images/splash.png, or FILE [WIDTH HEIGHT]. Needs Pillow.

import os
import re
import sys
from PIL import Image, ImageDraw, ImageFont
from make_icon import draw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "images", "splash.png")
    width, height = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (1920, 1080)
    with open(os.path.join(ROOT, "src", "common", "version.h"), encoding="utf-8") as f:
        version = re.search(r'EVISTO_VERSION "([^"]+)"', f.read()).group(1)
    unit = min(width, height) // 2              # side of the icon
    image = Image.new("RGB", (width, height), (27, 30, 38))
    icon = draw(unit)
    top = round(height / 2 - unit * 0.62)
    image.paste(icon, ((width - unit) // 2, top), icon)
    d = ImageDraw.Draw(image)
    for text, size, y, color in (("Evisto", 0.2, 1.0, (235, 235, 240)), (version, 0.055, 1.22, (140, 150, 172))):
        font = ImageFont.truetype(os.path.join(ROOT, "fonts", "Roboto-Medium.ttf"), round(unit * size))
        d.text((width / 2, top + unit * y), text, font=font, fill=color, anchor="ma")
    image.save(out, optimize=True)


if __name__ == "__main__":
    main()
