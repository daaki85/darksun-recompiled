"""Check the guest's portrait lettering against a 1920x1080 wide inventory capture.

Pass native (320x200) and wide screenshots of the same party and selection.
The bottom character's HP can extend beyond the portrait's 48-pixel column.
"""
import argparse

from PIL import Image


def check(native, wide):
    if native.size != (320, 200) or wide.size != (1920, 1080):
        raise ValueError("Expected a 320x200 guest capture and a 1920x1080 wide capture")
    counts = []
    for top in (40, 88, 136, 184):
        count = 0
        for y in range(top, top + 12):
            for x in range(55 if top == 184 else 48):
                colour = native.getpixel((x, y))
                red, green, blue = colour
                if min(red, green) < 180 or 150 <= blue <= 185:
                    continue
                for dy in range(4):
                    for dx in range(4):
                        if wide.getpixel((22 + 4*x + dx, 86 + 4*y + dy)) != colour:
                            raise AssertionError(f"Portrait caption differs at guest ({x}, {y})")
                count += 1
        if not count:
            raise AssertionError(f"No caption ink at guest row {top}")
        counts.append(count)
    return counts


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native")
    parser.add_argument("wide")
    args = parser.parse_args()
    with Image.open(args.native) as native, Image.open(args.wide) as wide:
        print("Matching native caption texels per character",
              check(native.convert("RGB"), wide.convert("RGB")))
