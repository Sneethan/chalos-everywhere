"""Build the 3DS texture pack. Supply Rodin via --rodin-dir for local builds."""
import argparse
import math
import re
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw, ImageOps

root = Path(__file__).parent / "art"
parser = argparse.ArgumentParser()
parser.add_argument("--rodin-dir", type=Path)
args = parser.parse_args()
dest = Path("build/rodin") if args.rodin_dir else root
dest.mkdir(parents=True, exist_ok=True)
# Use the same manifest as the renderer. A missing photo never shifts another slot.
photos = {}
for line in (root.parent / "photos.def").read_text().splitlines():
    if not line or line.startswith("//"):
        continue
    slot, key, image_id, focal = re.fullmatch(
        r'PHOTO\((\d+), (\w+), "([A-Z0-9]+)", ([.0-9]+)\)', line).groups()
    path = root / "photos" / (image_id + ".jpg")
    if int(slot) in photos or not path.is_file():
        raise ValueError(f"Missing image or duplicate slot for {key}: {path}")
    photos[int(slot)] = path, float(focal)
if sorted(photos) != list(range(len(photos))):
    raise ValueError("Noncontiguous photo slots")

def button(key):
    """Centre on the visible ink, then antialias the whole cap at LCD size."""
    scale = 8
    width = 52 if key == "START" else 20
    path = args.rodin_dir / "FOT-RodinNTLG Pro B.otf" if args.rodin_dir else root / "rounded.ttf"
    font = ImageFont.truetype(str(path), 16 * scale)
    ink = Image.new("L", (96 * scale, 32 * scale))
    ImageDraw.Draw(ink).text((0, 0), key, font=font, fill=255)
    ink = ink.crop(ink.getbbox())
    height = 9 if key == "START" else 11
    extent = min(width - 9, round(ink.width * height / ink.height))
    ink = ink.resize((extent * scale, height * scale), Image.Resampling.LANCZOS)
    cap = Image.new("LA", (width * scale, 20 * scale))
    draw = ImageDraw.Draw(cap)
    for y in range(cap.height):
        shade = 87 - 32 * y // cap.height
        draw.line((0, y, cap.width, y), fill=(shade, 255), width=1)
    alpha = Image.new("L", cap.size)
    ImageDraw.Draw(alpha).rounded_rectangle((0, 0, cap.width-1, cap.height-1), 10 * scale, fill=255)
    cap.putalpha(alpha)
    cap.paste((255, 255), ((cap.width-ink.width)//2, (cap.height-ink.height)//2), ink)
    return cap.resize((width, 20), Image.Resampling.BOX).tobytes()


def logo():
    """Steam and a crimped empanada above a single measured wordmark."""
    scale = 4
    art = Image.new("RGBA", (320 * scale, 104 * scale))
    draw = ImageDraw.Draw(art)

    def coords(*values):
        return tuple(round(v * scale) for v in values)

    for offset in (-12, 0, 12):
        points = [coords(160 + offset + 1.5 * math.sin(i * math.pi / 8),
                         2 + i + (4 if offset else 0)) for i in range(16)]
        draw.line(points, "#ef9224", 2 * scale)

    # The small overlapping scallops form the folded pastry edge.
    for radius, color in ((6, "#cd690d"), (4.5, "#ffba38")):
        for i in range(13):
            angle = math.pi * i / 12
            x, y = 160 + 37 * math.cos(angle), 59 - 30 * math.sin(angle)
            draw.ellipse(coords(x-radius, y-radius, x+radius, y+radius), color)
    draw.pieslice(coords(123, 30, 197, 89), 180, 360, "#de7306")
    draw.pieslice(coords(125, 32, 195, 87), 180, 360, "#ffcc58")
    draw.arc(coords(129, 35, 191, 85), 207, 270, "#fff1af", 2 * scale)
    for x in (151, 160, 169):
        draw.line(coords(x-2, 52, x+2, 44), "#df7e12", 2 * scale)
    draw.rounded_rectangle(coords(118, 58, 202, 65), 3 * scale, "#ca640b")
    draw.rounded_rectangle(coords(120, 59, 200, 63), 2 * scale, "#ffa524")

    path = args.rodin_dir / "FOT-RodinNTLG Pro B.otf" if args.rodin_dir else root / "rounded.ttf"
    font = ImageFont.truetype(str(path), 28 * scale)
    left = (art.width - font.getlength("Chalos Everywhere")) / 2
    for word, color in (("Chalos ", "#464039"), ("Everywhere", "#d96b05")):
        draw.text((left, 95 * scale), word, font=font, anchor="ls", fill=color)
        left += font.getlength(word)
    return art.resize((320, 104), Image.Resampling.LANCZOS).tobytes()


with (dest / "ui.bin").open("wb") as out:
    for size, weight in ((12,"M"), (14,"DB"), (16,"DB"), (20,"B")):
        path = args.rodin_dir / f"FOT-RodinNTLG Pro {weight}.otf" if args.rodin_dir else root / "rounded.ttf"
        font = ImageFont.truetype(str(path), size)
        for code in range(32,127):
            glyph = Image.new("L", (32,32))
            ImageDraw.Draw(glyph).text((2,16+round(size*.37)), chr(code),
                                       font=font, fill=255, anchor="ls")
            out.write(bytes([round(font.getlength(chr(code)))]))
            out.write(glyph.tobytes())
    for slot in range(len(photos)):
        path, y = photos[slot]
        image = ImageOps.exif_transpose(Image.open(path)).convert("RGB")
        for shape in ((400,170),(80,80)):
            out.write(ImageOps.fit(image, shape, Image.Resampling.LANCZOS, centering=(.5,y)).tobytes())
    for key in ("A", "B", "X", "Y", "START"):
        out.write(button(key))
    out.write(logo())
