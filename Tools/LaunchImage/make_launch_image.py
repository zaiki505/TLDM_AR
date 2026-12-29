"""Draws the Android launch image, once per screen density.

Android enlarges a picture in plain res/drawable as if it was made for an old
160 dpi screen, so a 1080 px picture there is shown 3x too large on a 480 dpi
phone. Each density therefore gets its own file, all with the same size in dp.

The picture is UI/TldmSplashScreen.cpp without the words at the bottom. Both
place everything from the middle of the screen. Change both together.

    python Tools/LaunchImage/make_launch_image.py

Needs Pillow, and the pictures of Tools/Interface/make_pictures.py.
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
RES = ROOT / "Build/Android/res"
ICONS = ROOT / "Content/UI/Icons"
WATERLINE = 80             # dp below the middle

# folder, pixels per dp, picture size in dp. Larger than any phone, because the
# system centres the picture and leaves the rest of the screen black.
TARGETS = [
    ("drawable", 1.0, (800, 1280)),
    ("drawable-hdpi", 1.5, (800, 1280)),
    ("drawable-xhdpi", 2.0, (800, 1280)),
    ("drawable-xxhdpi", 3.0, (480, 1068)),
    ("drawable-xxxhdpi", 4.0, (480, 1068)),
]


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def draw(density, size_dp):
    w, h = (round(v * density) for v in size_dp)
    px = lambda dp: round(dp * density)
    water = h // 2 + px(WATERLINE)

    def shade(y, top, low, start, length):
        f = min(max((y - start) / length, 0), 1)
        return tuple(round(a + (b - a) * f) for a, b in zip(rgb(top), rgb(low)))

    column = Image.new("RGB", (1, h))
    for y in range(h):
        column.putpixel((0, y), shade(y, "C3D2DD", "E6ECF0", water - px(470), px(470)) if y < water
                        else shade(y, "1B4270", "10213D", water, px(210)))
    img = column.resize((w, h))

    name = Image.open(ICONS / "ui/name.png").getchannel("A").resize((px(360), px(300)), Image.LANCZOS)
    img.paste(rgb("10213D"), (w // 2 - px(180), h // 2 - px(338)), name)

    ship = Image.open(ICONS / "vehicles/patrol-vessel_navy-grey_side.png").convert("RGBA")
    ship = ship.resize((px(430), px(430 * ship.height / ship.width)), Image.LANCZOS)
    left, line = w // 2 - px(216), px(163)        # the waterline is 163 dp below the picture's top edge
    above = ship.crop((0, 0, ship.width, line))
    img.paste(above, (left, water - line), above)
    mirror = ship.transpose(Image.FLIP_TOP_BOTTOM).crop((0, px(76), ship.width, ship.height))
    img.paste(mirror, (left, water), mirror.getchannel("A").point(lambda v: round(v * .13)))
    return img


for folder, density, size_dp in TARGETS:
    out = RES / folder / "splashscreen_portrait.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    picture = draw(density, size_dp)
    picture.save(out, optimize=True)
    print(out.relative_to(ROOT), picture.size, out.stat().st_size)
