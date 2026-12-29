# Draw the app icon: a glass microscope slide with a drop of blood.
# Use:  uv run --no-project --with pillow python tools/make_icon.py
# It writes assets/blood-slides.ico. package.blood embeds that file in blood-slides.exe.
# Run it again only when you change the drawing.

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

# Draw large, then scale down. This makes smooth edges.
SIDE = 1024
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
OUT = Path(__file__).resolve().parent.parent / "assets" / "blood-slides.ico"


def layer():
    """Give an empty, transparent drawing surface."""
    return Image.new("RGBA", (SIDE, SIDE), (0, 0, 0, 0))


def slide():
    """Draw the glass plate, lying flat: glass, bright edge, frosted label end."""
    img = layer()
    draw = ImageDraw.Draw(img)
    box = (32, 292, 992, 732)
    draw.rounded_rectangle(box, radius=56, fill=(196, 226, 236, 235), outline=(255, 255, 255, 255), width=26)
    # The frosted end where a label goes.
    draw.rounded_rectangle((58, 318, 300, 706), radius=34, fill=(244, 248, 250, 255))
    for y in (424, 512, 600):
        draw.rounded_rectangle((108, y - 17, 252, y + 17), radius=17, fill=(128, 150, 164, 255))
    return img


def drop():
    """Draw the drop of blood on the glass, with a small highlight."""
    img = layer()
    draw = ImageDraw.Draw(img)
    draw.ellipse((452, 342, 832, 682), fill=(150, 12, 28, 255))
    draw.ellipse((486, 372, 798, 652), fill=(196, 22, 40, 255))
    draw.ellipse((540, 414, 640, 486), fill=(255, 138, 140, 230))
    return img


def icon():
    """Put the parts together and tilt the slide, so it fills a square."""
    flat = Image.alpha_composite(slide(), drop())
    tilted = flat.rotate(35, resample=Image.BICUBIC, center=(SIDE / 2, SIDE / 2))
    # A soft shadow keeps the pale glass visible on a light background.
    shadow = Image.new("RGBA", tilted.size, (0, 20, 30, 0))
    shadow.putalpha(tilted.getchannel("A").point(lambda a: a // 2).filter(ImageFilter.GaussianBlur(16)))
    return Image.alpha_composite(shadow, tilted)


def main():
    OUT.parent.mkdir(exist_ok=True)
    big = icon().resize((256, 256), Image.LANCZOS)
    big.save(OUT, sizes=[(s, s) for s in SIZES])
    print(f"wrote {OUT} ({OUT.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
