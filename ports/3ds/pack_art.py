"""Build the 3DS texture pack. Supply Rodin via --rodin-dir for local builds."""
import argparse
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw, ImageOps

root = Path(__file__).parent / "art"
parser = argparse.ArgumentParser()
parser.add_argument("--rodin-dir", type=Path)
args = parser.parse_args()
dest = Path("build/rodin") if args.rodin_dir else root
dest.mkdir(parents=True, exist_ok=True)
# Storefront ID prefixes and focal points for banner and shelf textures.
photos = [("4BG7", .57), ("LHRR", .42), ("Y5I2", .44),
          ("O2GX", .49), ("DA2X", .50), ("YKHC", .53)]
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
    for prefix, y in photos:
        image = ImageOps.exif_transpose(Image.open(next((root/"photos").glob(prefix+"*.jpg")))).convert("RGB")
        for shape in ((400,170),(80,80)):
            out.write(ImageOps.fit(image, shape, Image.Resampling.LANCZOS, centering=(.5,y)).tobytes())
