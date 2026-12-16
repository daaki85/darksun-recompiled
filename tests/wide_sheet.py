"""Compare Loader-published sheet fields in matching native and wide inventory captures."""
import argparse
from PIL import Image


def compare(native, wide, languages=False, zero_psp=False):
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

    def width(sx, sy, w):  # (the runtime's field_width: to the last inked column)
        return next((x+1 for x in range(w-1, -1, -1)
                     if any(native.getpixel((sx+x, sy+y)) == source_ink for y in range(6))), 0)

    # Daaki's rows (2026-12-16): AC DEF REAC PSI, then THAC0 AGE and the Born lines; fields 40 apart
    age_x = 950 + width(236, 15, 65)*4 + 40
    field(236, 45, 67, age_x, 320)  # optional age
    for x in range(67):
        for y in range(6):
            if native.getpixel((236+x,45+y)) == source_ink:
                assert wide.getpixel((age_x+4*x,320+4*y)) == ((255,223,64) if x<26 else (248,244,221))
    reac_x = 1106 + width(275, 115, 45)*4 + 40
    field(275, 36, 45, reac_x, 282)
    psi_x = reac_x + width(275, 36, 45)*4 + 40
    row = 0
    for i in range(6):  # the rows written, closed up (a ranger's two)
        if any(native.getpixel((275+x, 55+7*i+y)) == source_ink for x in range(45) for y in range(6)):
            field(275, 55+7*i, 45, 1590, 446+8+(32 if languages else 36)*row)
            row += 1

    if zero_psp:
        assert all(rgb not in inks for rgb in wide.crop((psi_x,282,psi_x+320,311)).getdata())
        field(236,115,38,950,282)
    else:
        field(236, 101, 84, psi_x, 282)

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

    check_shadow((945, 200, 1868, 357), [4])  # attributes and modifiers
    check_shadow((945, 438, 1560, 641), [4])  # full save names and numbers
    check_shadow((1579, 443, 1880, 675), [4], optional=not languages)
    check_shadow((945, 712, 1890, 761), [4])  # weapon headings
    check_shadow((1332, 750, 1890, 897), [4])  # damage, APR and THAC0
    # Every guest T-number belongs to the corresponding displayed weapon.
    rows = [y for y in range(122, 165, 7) if native.getpixel((298, y)) == source_ink]
    # Each bracketed natural attack applies to both target sizes.
    def mask(x, y):
        return sum(1 << j for j in range(6) if native.getpixel((x, y+j)) == source_ink)

    star_mask = [10, 4, 10, 0]
    natural = [y for y in range(122, 165, 7)
             if [mask(x, y) for x in range(236, 242)] == [0, 4, 10, 17, 0, 0]]
    assert rows or natural, "No attacks on the native page"
    spacing, first = 36, 758 + 8 - (10 if len(rows) + len(natural) > 3 else 0)
    for i, y in enumerate(rows):
        field(304, y, 16, 1756, first+i*spacing)
    for i, y in enumerate(natural):
        close = next(x for x in range(243, 298)
                     if [mask(x+i, y) for i in range(6)] == [0, 17, 10, 4, 0, 0])
        dy = first + (len(rows)+i)*spacing
        start = 242
        # Native natural attacks may prefix the dice with an APR multiplier.
        # The wide board prints that prefix in the APR column.
        star = next((x for x in range(start, close-len(star_mask)+1)
                     if [mask(x+j, y) for j in range(len(star_mask))] == star_mask), None)
        if star is not None:
            field(start, y, star-start, 1672, dy)
            start = star+len(star_mask)
        for dx in (1334, 1334 + 4*(close-start+6)):  # FONT 100 slash is six texels wide
            field(start, y, close-start, dx, dy)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native")
    parser.add_argument("wide")
    parser.add_argument("--languages", action="store_true", help="expect a seventh skill row")
    parser.add_argument("--zero-psp", action="store_true")
    args = parser.parse_args()
    with Image.open(args.native) as native, Image.open(args.wide) as wide:
        compare(native.convert("RGB"), wide.convert("RGB"), args.languages, args.zero_psp)
