"""Compile fonts and RGBA textures for the native framebuffer renderer."""
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

root = Path(__file__).parent / "art"
icons = ("dumpling", "burrito", "sandwich", "hot_beverage", "shopping_cart",
         "office_building", "houses", "round_pushpin", "shopping_bags")
with (root / "ui.bin").open("wb") as out:
    for size in (12, 14, 18, 23):
        font = ImageFont.truetype(str(root / "rounded.ttf"), size)
        for code in range(32, 127):
            glyph = Image.new("L", (32, 32))
            ImageDraw.Draw(glyph).text((2, 16+round(size*.37)), chr(code),
                                       font=font, fill=255, anchor="ls")
            out.write(bytes([round(font.getlength(chr(code)))]))
            out.write(glyph.tobytes())
    for icon in icons:
        image = Image.open(root / (icon + ".png")).convert("RGBA")
        for size in (112, 48):
            out.write(image.resize((size, size), Image.Resampling.LANCZOS).tobytes())
