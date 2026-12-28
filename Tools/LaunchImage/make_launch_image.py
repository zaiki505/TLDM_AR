"""Draws the Android launch image, once per screen density.

Android enlarges a picture in plain res/drawable as if it was made for an old
160 dpi screen, so a 1080 px picture there is shown 3x too large on a 480 dpi
phone. Each density therefore gets its own file, all with the same size in dp.

The logo and titles copy the first frame of UI/TldmSplashScreen.cpp on a
360 dp wide phone. Change both together.

    python Tools/LaunchImage/make_launch_image.py <folder with Roboto-Bold.ttf and Roboto-Regular.ttf>

Needs Pillow.
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
RES = ROOT / "Build/Android/res"
FONTS = Path(sys.argv[1])

NAVY = (16, 33, 61)
BRASS = (176, 141, 87)

# One unit of the app's layout in dp: a 1080 px (360 dp) wide screen draws 1 unit
# as 1.3 px (ApplicationScale in DefaultEngine.ini).
UNIT = 1.3 / 3
SCREEN_HEIGHT_DP = 792     # typical tall phone, only used to place the logo

# folder, pixels per dp, picture size in dp. Larger than any phone, because the
# system centres the picture and leaves the rest of the screen black.
TARGETS = [
    ("drawable", 1.0, (800, 1280)),
    ("drawable-hdpi", 1.5, (800, 1280)),
    ("drawable-xhdpi", 2.0, (800, 1280)),
    ("drawable-xxhdpi", 3.0, (480, 1068)),
    ("drawable-xxxhdpi", 4.0, (480, 1068)),
]


def over(alpha):
    """White at the given opacity on the navy background."""
    return tuple(round(c + (255 - c) * alpha) for c in NAVY)


def draw(density, size_dp):
    w, h = (round(v * density) for v in size_dp)
    u = UNIT * density                      # one layout unit in pixels
    img = Image.new("RGB", (w, h), NAVY)

    title = ImageFont.truetype(str(FONTS / "Roboto-Bold.ttf"), round(64 * 96 / 72 * u))
    sub = ImageFont.truetype(str(FONTS / "Roboto-Regular.ttf"), round(24 * 96 / 72 * u))
    title_h, sub_h, dots_h = (sum(title.getmetrics()), sum(sub.getmetrics()), 26 * 96 / 72 * 1.172 * u)

    # The app centres logo + titles + dots on 45% of the screen height.
    group = (190 + 40 + 10 + 40) * u + title_h + sub_h + dots_h
    y = h / 2 - 0.05 * SCREEN_HEIGHT_DP * density - group / 2

    # Badge, drawn large and reduced for smooth corners.
    box = round(190 * u)
    mask = Image.new("L", (box * 4, box * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, box * 4 - 1, box * 4 - 1), 56 * u * 4, fill=255)
    mask = mask.resize((box, box), Image.LANCZOS)
    left, top = round((w - box) / 2), round(y)
    img.paste(over(0.08), (left, top), mask)
    anchor = Image.open(ROOT / "Content/UI/Icons/anchor.png").convert("RGBA").getchannel("A")
    img.paste(BRASS, (left, top), anchor.resize((box, box), Image.LANCZOS))

    pen = ImageDraw.Draw(img)
    y += (190 + 40) * u
    pen.text((w / 2, y), "TLDM AR", font=title, fill=(255, 255, 255), anchor="ma")
    y += title_h + 10 * u
    pen.text((w / 2, y), "Royal Malaysian Navy Museum", font=sub, fill=over(0.75), anchor="ma")
    return img


for folder, density, size_dp in TARGETS:
    out = RES / folder / "splashscreen_portrait.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    picture = draw(density, size_dp)
    picture.save(out, optimize=True)
    print(out.relative_to(ROOT), picture.size)
