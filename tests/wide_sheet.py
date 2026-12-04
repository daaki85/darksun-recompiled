"""Compare Loader-published sheet fields in matching native and wide inventory captures."""
import argparse
from PIL import Image


def compare(native, wide, languages=False):
    if native.size != (320, 200) or wide.size != (1920, 1080):
        raise ValueError("Expected 320x200 native and 1920x1080 wide inventory captures")
    source_ink = native.getpixel((236, 15))  # first stroke in THAC0
    inks = {(255, 223, 64), (248, 244, 221)}

    def field(sx, sy, width, dx, dy):
        for y in range(6):
            for x in range(width):
                expected = native.getpixel((sx+x, sy+y)) == source_ink
                actual = wide.getpixel((dx+4*x, dy+4*y)) in inks
                if expected != actual:
                    raise AssertionError(f"Different glyph at guest ({sx+x}, {sy+y})")

    field(236, 45, 67, 1610, 327)  # optional age
    for x in range(67):
        for y in range(6):
            if native.getpixel((236+x,45+y)) == source_ink:
                assert wide.getpixel((1610+4*x,327+4*y)) == ((255,223,64) if x<26 else (248,244,221))
    for i in range(6):
        field(275, 55+7*i, 45, 1590, 446+(32 if languages else 36)*i)  # includes empty skill rows

    caption = wide.crop((60, 244, 205, 294))
    caption_colours = dict((rgb, n) for n, rgb in caption.getcolors(10000))
    portrait_shadow = max(((32, 32, 56), (0, 0, 0)),
                          key=lambda rgb: caption_colours.get(rgb, 0))

    def check_shadow(box, scales, optional=False):
        area = wide.crop(box)
        pixels = area.load()
        foreground = {(x, y) for y in range(area.height) for x in range(area.width)
                      if pixels[x, y] in inks}
        shadow = {(x, y) for y in range(area.height) for x in range(area.width)
                  if pixels[x, y] == portrait_shadow}
        assert foreground or optional, f"Missing text in {box}"
        # The frame itself can contain the portrait shadow palette entry.
        assert any(shadow >= {(x+dx, y+dy) for x, y in foreground
                              for dx, dy in ((s, 0), (0, s), (s, s))} - foreground
                   for s in scales), f"Shadow differs from the sheet in {box}"

    check_shadow((995, 200, 1868, 357), [4])  # attributes and modifiers
    check_shadow((995, 430, 1560, 633), [4])  # full save names and numbers
    check_shadow((1579, 435, 1880, 667), [4], optional=not languages)
    check_shadow((995, 704, 1890, 753), [4])  # weapon headings
    check_shadow((1288, 754, 1890, 897), [4])  # damage, APR and THAC0
    # Every guest T-number belongs to the corresponding displayed weapon.
    rows = [y for y in range(122, 165, 7) if native.getpixel((298, y)) == source_ink]
    if not rows:
        raise AssertionError("No weapon THAC0 published in the native capture")
    # A terminal <damage> line is the separate bite. Its roll applies to
    # both sizes. The prefix is the native six-pixel FONT 100 "<" glyph.
    def mask(x, y):
        return sum(1 << j for j in range(6) if native.getpixel((x, y+j)) == source_ink)

    bites = [y for y in range(122, 165, 7)
             if [mask(x, y) for x in range(236, 242)] == [0, 4, 10, 17, 0, 0]]
    spacing = 34 if len(rows) + len(bites) > 3 else 42
    for i, y in enumerate(rows):
        field(304, y, 16, 1764, 758+i*spacing)
    for y in bites:
        close = next(x for x in range(243, 298)
                     if [mask(x+i, y) for i in range(6)] == [0, 17, 10, 4, 0, 0])
        dy = 758 + len(rows)*spacing
        for dx in (1290, 1484):
            field(242, y, close-242, dx, dy)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native")
    parser.add_argument("wide")
    parser.add_argument("--languages", action="store_true", help="expect a seventh skill row")
    args = parser.parse_args()
    with Image.open(args.native) as native, Image.open(args.wide) as wide:
        compare(native.convert("RGB"), wide.convert("RGB"), args.languages)
