"""Draws the small pictures of the interface into Content/UI/Icons.

    python Tools/Interface/make_pictures.py

  ui/ramp       white, solid at the top and clear at the bottom. Tinted, it turns any fill into a gradient.
  ui/shadow     soft round shadow under an aircraft
  ui/ring       the helm's ring
  ui/arc        seven degrees of the same ring, at the top. The helm shows one turned copy per six degrees.
  ui/name       TLDM AR in large letters, for the launch page
  tools         icon of the Tools button
  hero/*        sky and pennant number behind the turntable, light and dark, one per vehicle

Needs Pillow.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
ICONS = ROOT / "Content/UI/Icons"
NUMBER = str(ROOT / "Content/UI/Fonts/Number.ttf")
S = 4  # drawn larger, then reduced for smooth edges


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def save(img, name):
    path = ICONS / (name + ".png")
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(path, optimize=True)
    print(path.relative_to(ROOT), img.size, path.stat().st_size)


def white(mask):
    img = Image.new("RGBA", mask.size, (255, 255, 255, 0))
    img.putalpha(mask)
    return img


ramp = Image.new("L", (4, 256))
for y in range(256):
    ramp.paste(255 - y, (0, y, 4, y + 1))
save(white(ramp), "ui/ramp")

shadow = Image.new("L", (256, 64), 0)
ImageDraw.Draw(shadow).ellipse((28, 18, 228, 46), fill=255)
save(white(shadow.filter(ImageFilter.GaussianBlur(9))), "ui/shadow")

# The helm is drawn on a field of 156: ring radius 58, 12 wide.
N = 312 * S
def ring(radius, width, start=0, end=360):
    m = Image.new("L", (N, N), 0)
    k, r = N / 156, (radius + width / 2) * N / 156
    ImageDraw.Draw(m).arc((N / 2 - r, N / 2 - r, N / 2 + r, N / 2 + r), start, end, fill=255, width=round(width * k))
    return m.resize((312, 312), Image.LANCZOS)
save(white(ring(58, 12)), "ui/ring")
save(white(ring(58, 12, -90 - 3.5, -90 + 3.5)), "ui/arc")

# 360 x 300 dp at 3 pixels per dp. Two lines of 150 dp, 14 dp from the left.
m = Image.new("L", (1080, 900), 0)
for i, word in enumerate(("TLDM", "AR")):
    ImageDraw.Draw(m).text((14 * 3, (150 * i + 150 * .87) * 3), word, font=ImageFont.truetype(NUMBER, 450), fill=255, anchor="ls")
save(white(m), "ui/name")

# Two lines with a knob each.
m = Image.new("L", (96 * S, 96 * S), 0)
d = ImageDraw.Draw(m)
k = 96 * S / 24
def line(x0, x1, y, w=2.2):
    d.rounded_rectangle(((x0 - w / 2) * k, (y - w / 2) * k, (x1 + w / 2) * k, (y + w / 2) * k), w / 2 * k, fill=255)
line(3, 12, 7); line(18, 21, 7); line(3, 6, 17); line(12, 21, 17)
for x, y in ((15, 7), (9, 17)):
    r = 2.7 + 1.1
    d.ellipse(((x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k), fill=255)
    r = 2.7 - 1.1
    d.ellipse(((x - r) * k, (y - r) * k, (x + r) * k, (y + r) * k), fill=0)
save(white(m.resize((96, 96), Image.LANCZOS)), "tools")

# The turntable's backdrop: a square 372 dp wide, 6 dp of it off the screen on each side.
H = 1024
DP = H / 372
NUMBERS = {"patrol-vessel": ("3143", 158), "westland-wasp": ("M499-07", 104), "twin-pioneer-fm1064": ("FM1064", 118)}
THEMES = {"light": ("C3D2DD", "E6ECF0", "DDE4E9"), "dark": ("1B3354", "3C5878", "0A1424")}
# Dark number on the light sky, light number on the dark sky.
NUMBER_INK = {"light": ("10213D", .82), "dark": ("FFFFFF", .4)}
for theme, stops in THEMES.items():
    top, low, page = map(rgb, stops)
    sky = Image.new("RGB", (1, H))
    for y in range(H):
        t = y / H
        a, b, f = (top, low, t / .8) if t < .8 else (low, page, (t - .8) / .2)
        sky.putpixel((0, y), tuple(round(p + (q - p) * f) for p, q in zip(a, b)))
    sky = sky.resize((H, H))
    for vehicle, (text, size) in NUMBERS.items():
        mask = Image.new("L", (H, H), 0)
        font = ImageFont.truetype(NUMBER, round(size * DP))
        ImageDraw.Draw(mask).text((H - (16 + 6) * DP, (52 + 158 * .87) * DP), text, font=font, fill=255, anchor="rs")
        ink, strength = NUMBER_INK[theme]
        mask = mask.point(lambda v, a=strength: round(v * a))
        save(Image.composite(Image.new("RGB", (H, H), rgb(ink)), sky, mask), f"hero/{vehicle}_{theme}")
