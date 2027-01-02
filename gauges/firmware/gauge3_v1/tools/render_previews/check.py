#!/usr/bin/env python3
"""check.py OUT [look ...]  Contact sheets, and how close the firmware drawing is to the design pictures.
OUT = what `looks render` wrote. Design pictures: /home/claude/ui/looks/<folder>/png (or G3_DESIGN=...), optional.
Score = share of pixels that differ clearly after both pictures are softened a little, so a shift under one pixel does not count."""
import sys, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
out = sys.argv[1]; D = os.environ.get("G3_DESIGN", "/home/claude/ui"); FOLD = {"today": "cur", "old_iron": "looks/oldiron/png", "race_dash": "looks/race/png", "flight_deck": "looks/flight/png", "rising_fill": "looks/heat/png"}
ids = [l.split('"')[1] for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "states.h")) if l.startswith(' {"')]
mask = Image.new("L", (480, 480), 0); ImageDraw.Draw(mask).ellipse((0, 0, 479, 479), fill=255); W = 230; sm = mask.resize((W, W))
try: fnt = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 11)
except OSError: fnt = ImageFont.load_default()
def sheet(ims, path, cols=8):
    im = Image.new("RGB", (cols * (W + 8) + 8, ((len(ims) - 1) // cols + 1) * (W + 24) + 8), (44, 44, 46)); d = ImageDraw.Draw(im)
    for i, (n, p) in enumerate(ims):
        x, y = 8 + i % cols * (W + 8), 8 + i // cols * (W + 24); im.paste(p.resize((W, W), Image.LANCZOS), (x, y), sm); d.text((x, y + W + 3), n, fill=(210, 210, 210), font=fnt)
    im.save(path)
for look in sys.argv[2:] or sorted(x for x in os.listdir(out) if os.path.isdir(os.path.join(out, x))):
    ims = [(i, Image.open(f"{out}/{look}/{i}.ppm").convert("RGB")) for i in ids]; sheet(ims, f"{out}/{look}.png")
    folder = os.path.join(D, FOLD.get(look, f"looks/{look}/png")); rows = []; diff = []
    for i, im in ims:
        f = f"{folder}/{i}.png"
        if not os.path.exists(f): continue
        ref = Image.open(f).convert("RGB"); g = ImageFilter.GaussianBlur(1.6); d = ImageChops.difference(im.filter(g), ref.filter(g)).convert("L")
        d = ImageChops.multiply(d.point(lambda v: 255 if v > 48 else 0), mask); rows.append((sum(1 for v in d.tobytes() if v) / 1809.6, i))
        diff.append((i, Image.merge("RGB", (ref.convert("L"), im.convert("L"), im.convert("L")))))           # red = only in the picture, cyan = only in the firmware
    print(f"{look}: sheet {out}/{look}.png")
    if rows:
        sheet(diff, f"{out}/{look}_diff.png"); rows.sort(reverse=True)
        print(f"  against the pictures: mean {sum(r[0] for r in rows) / len(rows):.2f} % of the face differs; most: " + ", ".join(f"{n} {v:.1f}" for v, n in rows[:8]))
