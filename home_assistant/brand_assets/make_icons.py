"""Generate brand icons for MY HOME Link integration.

Outputs the four files the home-assistant/brands repo expects at
custom_integrations/my_home_link/:
    icon.png       256x256
    icon@2x.png    512x512
    logo.png       256x256
    logo@2x.png    512x512
"""
from __future__ import annotations

from PIL import Image, ImageDraw, ImageFont
from pathlib import Path

OUT_DIR = Path(__file__).parent

BG = (24, 188, 156)          # teal
BG_DARK = (14, 142, 118)
FG = (255, 255, 255)
ACCENT = (255, 255, 255)


def rounded_mask(size: int, radius: int) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return mask


def gradient(size: int) -> Image.Image:
    img = Image.new("RGB", (size, size), BG)
    pix = img.load()
    for y in range(size):
        t = y / size
        r = int(BG[0] * (1 - t) + BG_DARK[0] * t)
        g = int(BG[1] * (1 - t) + BG_DARK[1] * t)
        b = int(BG[2] * (1 - t) + BG_DARK[2] * t)
        for x in range(size):
            pix[x, y] = (r, g, b)
    return img


def draw_house_link(size: int) -> Image.Image:
    bg = gradient(size)
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    img.paste(bg, (0, 0))
    d = ImageDraw.Draw(img)

    # House silhouette (triangle roof + square body)
    cx, cy = size // 2, size // 2
    s = int(size * 0.42)
    stroke = max(2, size // 32)
    # roof
    roof = [
        (cx - s, cy - int(s * 0.1)),
        (cx, cy - int(s * 0.75)),
        (cx + s, cy - int(s * 0.1)),
    ]
    d.polygon(roof, outline=FG, width=stroke)
    # body
    body = (cx - int(s * 0.75), cy - int(s * 0.1), cx + int(s * 0.75), cy + int(s * 0.6))
    d.rectangle(body, outline=FG, width=stroke)
    # door
    door_w = int(s * 0.22)
    door_h = int(s * 0.38)
    d.rectangle(
        (cx - door_w // 2, cy + int(s * 0.6) - door_h, cx + door_w // 2, cy + int(s * 0.6)),
        outline=FG,
        width=stroke,
    )

    # Chain link accent in top-right corner
    link_r = int(size * 0.14)
    lx = int(size * 0.78)
    ly = int(size * 0.26)
    d.ellipse(
        (lx - link_r, ly - link_r, lx + link_r, ly + link_r),
        outline=ACCENT,
        width=max(2, size // 36),
    )
    d.ellipse(
        (lx - link_r + int(size * 0.09), ly - link_r + int(size * 0.09),
         lx + link_r + int(size * 0.09), ly + link_r + int(size * 0.09)),
        outline=ACCENT,
        width=max(2, size // 36),
    )

    # Apply rounded corners
    mask = rounded_mask(size, int(size * 0.22))
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.paste(img, (0, 0), mask)
    return out


def main() -> None:
    for name, size in (("icon.png", 256), ("icon@2x.png", 512),
                       ("logo.png", 256), ("logo@2x.png", 512)):
        img = draw_house_link(size)
        img.save(OUT_DIR / name, "PNG")
        print(f"wrote {name} ({size}x{size})")


if __name__ == "__main__":
    main()
