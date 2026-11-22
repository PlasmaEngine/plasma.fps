"""Generates the editor icons of the FPS components.

Every icon is drawn once as a list of strokes on a 24 unit grid (white, 2 units wide, round caps and joins) and written
as the type icon (EditorIcons/TypeIcons/<Type>.svg) and, for components that are placed in a level without a mesh of
their own, as the viewport shape icon (Assets/Editor/ShapeIcons/<Type>.svg, .png and .dds).

    python Utilities/GenerateIcons.py [path to TexConv.exe]

Without TexConv the .dds files are left as they are. Needs Pillow.
"""
import math
import os
import subprocess
import sys

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TYPE_ICONS = os.path.join(ROOT, "EditorIcons", "TypeIcons")
SHAPE_ICONS = os.path.join(ROOT, "Assets", "Editor", "ShapeIcons")


def line(x1, y1, x2, y2):
    return ("poly", [(x1, y1), (x2, y2)], False)


def poly(*points, closed=False):
    return ("poly", list(points), closed)


def circle(cx, cy, r):
    return ("circle", cx, cy, r)


def rect(x, y, w, h, r=0.0):
    return ("rect", x, y, w, h, r)


PERSON = [circle(12, 5, 2.5), line(12, 8, 12, 15), line(8, 11, 16, 11), line(12, 15, 9, 21), line(12, 15, 15, 21)]

ICONS = {
    "plFpsCharacterComponent": PERSON,
    "plFpsCharacterAnimationComponent": [
        circle(14.5, 4.5, 2), line(13.5, 7.5, 11.5, 13), poly((11.5, 13), (14.5, 16), (13.5, 21)), poly((11.5, 13), (8.5, 16), (5.5, 17)),
        line(13, 9, 17, 11), line(13, 9, 9.5, 10.5), line(2.5, 6.5, 6, 6.5), line(2, 10.5, 4.5, 10.5)],
    "plFpsLadderComponent": [line(8, 3, 8, 21), line(16, 3, 16, 21), line(8, 7, 16, 7), line(8, 12, 16, 12), line(8, 17, 16, 17)],
    "plFpsHealthComponent": [rect(3, 3, 18, 18, 3), line(12, 8, 12, 16), line(8, 12, 16, 12)],
    "plFpsHitZoneComponent": [circle(12, 5.5, 2.5), poly((6, 21), (6, 14), (9, 10.5), (15, 10.5), (18, 14), (18, 21)), circle(12, 15.5, 2)],
    "plFpsAiShooterComponent": [rect(5, 8, 14, 11, 2), line(12, 8, 12, 4.5), circle(12, 3.5, 0.8), circle(9.5, 13, 1), circle(14.5, 13, 1), line(9.5, 16.5, 14.5, 16.5)],
    "plFpsSpawnPointComponent": [line(6, 21, 6, 3), poly((6, 4), (17, 7), (6, 11)), line(3, 21, 10, 21)],
    "plFpsGameModeComponent": [
        poly((7, 4), (17, 4), (17, 9), (15, 13), (9, 13), (7, 9), closed=True), line(12, 13, 12, 17), line(8, 20, 16, 20), line(12, 17, 12, 20),
        poly((7, 6), (4, 6), (4, 9), (7, 10)), poly((17, 6), (20, 6), (20, 9), (17, 10))],
    "plFpsHudComponent": [rect(3, 4, 18, 16, 2), line(12, 8, 12, 12), line(10, 10, 14, 10), line(6, 16.5, 11, 16.5), line(15, 16.5, 18, 16.5)],
    "plFpsMenuComponent": [rect(3, 4, 18, 16, 2), line(7, 9, 13, 9), line(7, 12.5, 17, 12.5), line(7, 16, 11, 16)],
    "plFpsDoorComponent": [poly((5, 21), (5, 3), (19, 3), (19, 21)), line(3, 21, 21, 21), circle(15.5, 12, 0.8)],
    "plFpsInteractableComponent": [rect(4, 4, 16, 16, 3), poly((14.5, 8.5), (9.5, 8.5), (9.5, 15.5), (14.5, 15.5)), line(9.5, 12, 13.5, 12)],
    "plFpsInventoryComponent": [rect(5, 8, 14, 13, 3), poly((9, 8), (9, 5), (15, 5), (15, 8)), rect(8.5, 13, 7, 4.5, 1)],
    "plFpsPickupComponent": [poly((4, 9.5), (12, 5.5), (20, 9.5), (20, 16.5), (12, 20.5), (4, 16.5), closed=True), poly((4, 9.5), (12, 13.5), (20, 9.5)), line(12, 13.5, 12, 20.5)],
    "plFpsPlayerComponent": [circle(12, 8, 4), poly((4, 21), (4, 19), (7, 15.5), (17, 15.5), (20, 19), (20, 21))],
    "plFpsViewmodelComponent": [poly((4, 8), (19, 8), (19, 11.5), (11.5, 11.5), (10.5, 18.5), (6, 18.5), (7, 11.5), (4, 11.5), closed=True), line(16, 8, 16, 6)],
    "plFpsProjectileComponent": [circle(16, 8, 3), line(4, 20, 10.5, 13.5), line(4, 14.5, 7, 11.5), line(9.5, 20, 12.5, 17)],
    "plFpsWeaponComponent": [poly((2.5, 9.5), (19.5, 9.5), (21.5, 8), (21.5, 11.5), (15.5, 11.5), (14, 13), (11, 13), (9.5, 18), (6.5, 18), (7.7, 13), (2.5, 13), closed=True), line(6, 9.5, 6, 7)],
    # a map with a flag: the level and the modes it runs
    "plFpsLevelComponent": [poly((3, 7), (9, 4), (15, 7), (21, 4), (21, 17), (15, 20), (9, 17), (3, 20), closed=True), line(12, 15, 12, 9), poly((12, 9.5), (15.5, 9.5), (14.5, 10.75), (15.5, 12), (12, 12))],
    # three waves rising
    "plFpsWaveSpawnerComponent": [poly((3, 18), (5.5, 16.5), (8, 18), (10.5, 16.5), (13, 18), (15.5, 16.5), (18, 18), (20.5, 16.5)),
                                  poly((5, 13), (7.3, 11.5), (9.6, 13), (11.9, 11.5), (14.2, 13), (16.5, 11.5), (18.8, 13)),
                                  poly((8, 8), (10, 6.8), (12, 8), (14, 6.8), (16, 8))],
}

# placed in a level and not visible by themselves
SHAPE = ["plFpsSpawnPointComponent", "plFpsGameModeComponent", "plFpsPickupComponent", "plFpsInteractableComponent", "plFpsLadderComponent", "plFpsPlayerComponent",
         "plFpsMenuComponent", "plFpsLevelComponent", "plFpsWaveSpawnerComponent"]


def fmt(v):
    return ("%.2f" % v).rstrip("0").rstrip(".")


def to_svg(strokes):
    parts = []
    for s in strokes:
        if s[0] == "poly":
            d = "M" + " L".join(f"{fmt(x)} {fmt(y)}" for x, y in s[1]) + (" Z" if s[2] else "")
            parts.append(f'<path d="{d}"/>')
        elif s[0] == "circle":
            parts.append(f'<circle cx="{fmt(s[1])}" cy="{fmt(s[2])}" r="{fmt(s[3])}"/>')
        elif s[0] == "rect":
            parts.append(f'<rect x="{fmt(s[1])}" y="{fmt(s[2])}" width="{fmt(s[3])}" height="{fmt(s[4])}" rx="{fmt(s[5])}"/>')
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#ffffff" '
            'stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' + "".join(parts) + "</svg>\n")


def rounded_rect_points(x, y, w, h, r):
    if r <= 0:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    pts = []
    for cx, cy, a0 in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        for i in range(9):
            a = math.radians(a0 + i * 90 / 8)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def to_png(strokes, size=256):
    scale = size * 4 / 24.0  # drawn four times too large, then filtered down
    image = Image.new("L", (size * 4, size * 4), 0)
    draw = ImageDraw.Draw(image)
    half = scale  # stroke width 2 units

    def stroke(points, closed):
        pts = [(x * scale, y * scale) for x, y in points]
        if closed:
            pts.append(pts[0])
        draw.line(pts, fill=255, width=int(round(half * 2)))
        for px, py in pts:  # round caps and joins
            draw.ellipse((px - half, py - half, px + half, py + half), fill=255)

    for s in strokes:
        if s[0] == "poly":
            stroke(s[1], s[2])
        elif s[0] == "circle":
            n = 48
            stroke([(s[1] + s[3] * math.cos(2 * math.pi * i / n), s[2] + s[3] * math.sin(2 * math.pi * i / n)) for i in range(n)], True)
        elif s[0] == "rect":
            stroke(rounded_rect_points(s[1], s[2], s[3], s[4], s[5]), True)

    alpha = image.resize((size, size), Image.LANCZOS)
    out = Image.new("RGBA", (size, size), (255, 255, 255, 0))
    out.putalpha(alpha)
    return out


def main():
    texconv = sys.argv[1] if len(sys.argv) > 1 else None
    os.makedirs(TYPE_ICONS, exist_ok=True)
    os.makedirs(SHAPE_ICONS, exist_ok=True)

    for name, strokes in ICONS.items():
        svg = to_svg(strokes)
        with open(os.path.join(TYPE_ICONS, name + ".svg"), "w", newline="\n") as f:
            f.write(svg)

        if name in SHAPE:
            with open(os.path.join(SHAPE_ICONS, name + ".svg"), "w", newline="\n") as f:
                f.write(svg)
            png = os.path.join(SHAPE_ICONS, name + ".png")
            to_png(strokes).save(png)
            if texconv:
                subprocess.run([texconv, "-out", os.path.join(SHAPE_ICONS, name + ".dds"), "-in", png, "-rgba", "in0", "-dilate", "true",
                                "-compression", "Medium", "-usage", "Color", "-mipmaps", "Kaiser"], check=True, capture_output=True)

    print(f"{len(ICONS)} type icons, {len(SHAPE)} shape icons")


if __name__ == "__main__":
    main()
