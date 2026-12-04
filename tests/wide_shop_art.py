"""Compare a wide shop capture to the native page supplying its controls."""
import argparse
from PIL import Image, ImageChops


def compare(native, wide, original_ravager=False, ravager=False, more=False, kit=False):
    assert native.size == (320, 200) and wide.size == (1920, 1080)
    if original_ravager:
        face = (238, 6, 73, 73)
        sell, next_page = (277, 159), (235, 159)
    else:
        face = (252, 11, 48, 46 if ravager else 47)
        sell, next_page = (255, 59), (255, 159)

    def same(label, x, y, w, h, top, scale):
        src = native.crop((x, y, x+w, y+h)).resize((w*scale, h*scale), Image.Resampling.NEAREST)
        left = 1100-src.width//2
        dst = wide.crop((left, top, left+src.width, top+src.height))
        assert ImageChops.difference(src, dst).getbbox() is None, label

    same("merchant frame and face", *face, 220, 3 if original_ravager else 4)
    same("SELL", *sell, 40, 12, 446, 4)
    if more:
        same("MORE", *next_page, 40, 12, 528, 4)
    strip = wide.crop((242, 805, 932, 895))
    colours = {rgb for _, rgb in strip.getcolors(strip.width*strip.height)}
    assert (248, 244, 221) in colours, "missing selected class"
    if kit:
        assert (255, 223, 64) in colours, "missing selected kit or feature"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native")
    parser.add_argument("wide")
    parser.add_argument("--ravager", action="store_true")
    parser.add_argument("--original-ravager", action="store_true")
    parser.add_argument("--more", action="store_true")
    parser.add_argument("--kit", action="store_true")
    args = parser.parse_args()
    with Image.open(args.native) as native, Image.open(args.wide) as wide:
        compare(native.convert("RGB"), wide.convert("RGB"), args.original_ravager,
                args.ravager, args.more, args.kit)
