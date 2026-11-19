# Draws the Switch NRO icon (cpp/platform/icon.jpg): an original faceted gem on a dark gradient. It doesn't use the
# game's art, which the port must not redistribute. Needs Pillow.
#   python tools/make-icon.py [output.jpg]
import math
import sys

from PIL import Image, ImageDraw, ImageFilter

SIZE = 256
SCALE = 4  # drawn large, then scaled down for smooth edges
S = SIZE * SCALE


def lerp(a, b, t):
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def background():
    img = Image.new("RGB", (S, S))
    px = img.load()
    inner, outer = (52, 30, 92), (10, 8, 26)
    c = S / 2
    for y in range(S):
        for x in range(S):
            d = min(1.0, math.hypot(x - c, y - c * 0.9) / (S * 0.72))
            px[x, y] = lerp(inner, outer, d)
    return img


def gem(draw):
    # A round brilliant seen from above: an octagonal table, a ring of crown facets, then the girdle facets.
    c = S / 2
    r_out, r_mid, r_table = S * 0.40, S * 0.30, S * 0.17
    n = 8
    rot = math.pi / n

    def pt(r, k):
        a = rot + 2 * math.pi * k / n
        return (c + r * math.cos(a), c + r * math.sin(a))

    light = (math.cos(-2.3), math.sin(-2.3))  # light from the upper left
    base_dark, base_light = (10, 70, 110), (120, 235, 245)

    def shade(cx, cy, boost=0.0):
        dx, dy = cx - c, cy - c
        n_len = math.hypot(dx, dy) or 1
        t = 0.5 + 0.5 * (dx / n_len * light[0] + dy / n_len * light[1])
        return lerp(base_dark, base_light, max(0.0, min(1.0, t * 0.85 + boost)))

    for k in range(n):
        # girdle facets: two triangles per side between the outer ring and the mid ring
        a, b = pt(r_out, k), pt(r_out, k + 1)
        m0, m1 = pt(r_mid, k), pt(r_mid, k + 1)
        mid_out = pt(r_out * 0.97, k + 0.5)
        for tri in ((a, mid_out, m0), (mid_out, b, m1), (m0, mid_out, m1)):
            cx = sum(p[0] for p in tri) / 3
            cy = sum(p[1] for p in tri) / 3
            draw.polygon(tri, fill=shade(cx, cy), outline=(8, 30, 50))
    for k in range(n):
        # crown facets between the mid ring and the table
        m0, m1 = pt(r_mid, k), pt(r_mid, k + 1)
        t0, t1 = pt(r_table, k), pt(r_table, k + 1)
        quad = (m0, m1, t1, t0)
        cx = sum(p[0] for p in quad) / 4
        cy = sum(p[1] for p in quad) / 4
        draw.polygon(quad, fill=shade(cx, cy, 0.1), outline=(8, 30, 50))
    table = [pt(r_table, k) for k in range(n)]
    draw.polygon(table, fill=(150, 240, 250), outline=(8, 30, 50))


def sparkle(draw, x, y, r):
    w = r * 0.18
    draw.polygon([(x - r, y), (x - w, y - w), (x, y - r), (x + w, y - w), (x + r, y), (x + w, y + w), (x, y + r), (x - w, y + w)],
                 fill=(255, 255, 255))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "cpp/platform/icon.jpg"
    img = background()
    # soft glow behind the gem
    glow = Image.new("L", (S, S), 0)
    ImageDraw.Draw(glow).ellipse([S * 0.08, S * 0.08, S * 0.92, S * 0.92], fill=150)
    glow = glow.filter(ImageFilter.GaussianBlur(S * 0.06))
    img = Image.composite(Image.new("RGB", (S, S), (70, 170, 210)), img, glow)
    draw = ImageDraw.Draw(img)
    gem(draw)
    sparkle(draw, S * 0.33, S * 0.30, S * 0.07)
    sparkle(draw, S * 0.70, S * 0.66, S * 0.04)
    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    img.save(out, "JPEG", quality=92)  # the NRO icon must be a 256x256 JPEG


if __name__ == "__main__":
    main()
