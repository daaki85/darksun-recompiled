"""Check the entire name cell against FONT 100, even beyond the native viewport."""
import argparse
from pathlib import Path
import struct
import sys

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from gff import read


def check(image, font, name, row, four_attacks):
    left, right = 1002, 1290
    top = 758 + row * (34 if four_attacks else 42)
    glyphs = set()
    pos = 0
    for ch in name.encode("cp437"):
        offset, = struct.unpack_from("<H", font, 264 + 2*ch)
        width, = struct.unpack_from("<H", font, offset)
        for y in range(6):
            for x in range(width):
                if font[offset+2+(y+2)*width+x] == 254:
                    glyphs.add((pos+x, y))
        pos += width
    scale = min(4, (right-left-8) // (max(x for x, _ in glyphs)+2))
    expected = {(left+x*scale+i, top+3*(4-scale)+y*scale+j)
                for x, y in glyphs for i in range(scale) for j in range(scale)}
    actual = {(x, y) for x in range(left, right) for y in range(top, top+28)
              if image.getpixel((x, y)) == (248, 244, 221)}
    assert actual == expected, f"{name!r}: {len(actual ^ expected)} foreground pixels differ"
    return scale, right - max(x for x, _ in actual) - 1 - scale


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture")
    parser.add_argument("resource", help="the player's RESOURCE.GFF")
    parser.add_argument("names", nargs="+", help="expected names, one per row")
    parser.add_argument("--four-attacks", action="store_true")
    args = parser.parse_args()
    font = read(args.resource, "FONT", 100)
    image = Image.open(args.capture).convert("RGB")
    assert image.size == (1920, 1080)
    for row, name in enumerate(args.names):
        scale, gap = check(image, font, name, row, args.four_attacks)
        print(f"{name} at {scale}x with {gap}px clear after its shadow")
