"""Time real map flips. Keep the native centre comparison outside timed runs."""
import argparse
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

INTRO = " ".join(f"{t}:key=LSHIFT/500" for t in (4, 7, 10, 13, 16, 20))
LOAD = INTRO + " 25:click=159,110 29:click=127,46 32:click=252,47"
FIGHT = (INTRO + " 25:click=156,75 30:click=156,75 "
         "89:key=3 91:key=RET 94:key=RET 98:key=3 100:key=RET 103:key=RET "
         "108:key=3 111:key=RET 114:key=RET")
FLIP = re.compile(r"\[rav-flip\] at=(\d+) dt=(\d+) camera=(-?\d+),(-?\d+) fight=(\d+)")


def report(name, values):
    if not values:
        raise RuntimeError(f"No measured flips for {name}")
    samples = sorted(values)
    times = [samples[math.ceil(len(samples)*q)-1]/1000 for q in (0.5, 0.95, 0.99)]
    line = f"Ravager {name}, {len(samples)} samples, p50/p95/p99 ms " + " / ".join(f"{v:.2f}" for v in times)
    print(line, flush=True)
    if "GITHUB_STEP_SUMMARY" in os.environ:
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as f:
            print(line, file=f)


def run(args, case):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        game = root / "game"
        shutil.copytree(args.game, game)
        if case != "fight":
            for f in args.save.iterdir():
                if f.is_file():
                    shutil.copy2(f, game / f.name)
        actions = FIGHT if case == "fight" else LOAD
        if case != "fight":
            for i in range(122):
                actions += f" {42+i/2:g}:click=130,{(20,170)[(i//6)%2]}"
        seconds = 150 if case == "fight" else 105
        log = root / "output"
        env = dict(os.environ, DS_WIDE="0" if args.stock else "1", DS_WIDE_STATS="1", SDL_AUDIODRIVER="dummy", DS_QUIET="1")
        if case == "centre":
            env.update(DS_WIDE_CHECK_CENTRE="1", DS_WIDE_CHECK_RIM="1")
            seconds = 62
        display = args.display and case != "centre"
        if display:
            # The Linux player selects headless mode if both display variables are absent.
            # SDL's dummy video driver still creates a software window and presents its surface.
            env.setdefault("DISPLAY", ":0")
            env.update(DS_RAV_DISPLAY_STATS="1", SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software")
        command = [str(args.player), *([] if display else ["--headless"]), "--game", str(game), "--seconds", str(seconds),
                   "--input", actions]
        if args.build:
            command.extend(["--build", str(args.build)])
        with log.open("w") as f:
            subprocess.run(command, cwd=args.player.parent, env=env, stdout=f, stderr=subprocess.STDOUT,
                           timeout=seconds+90, check=True)
        output = log.read_text(errors="replace")
        if os.name == "nt" and not FLIP.search(output):
            output = (args.player.parent / "dsun.log").read_text(errors="replace")
        if "no function" in output or re.search(r"\[wide\].*us=\d+ (?!ok)", output):
            raise RuntimeError("Guest draw failed: " + "\n".join(x for x in output.splitlines()
                               if "no function" in x or ("[wide]" in x and not x.endswith("ok")))[:500])
        if case == "centre":
            results = re.findall(r"\[rav-centre\] size=(\S+) different=(\d+)", output)
            if not results or any(row != ("320x200", "0") for row in results):
                raise RuntimeError(f"Centre comparison failed ({len(results)} checks)")
            composites = re.findall(r"\[rav-composite\] world=(\d+) ui=(\d+) different=(\d+)", output)
            if len(composites) != len(results) or any(not int(w) or int(d) for w, _, d in composites):
                raise RuntimeError("Presented centre differs from stock")
            rim = re.findall(r"\[rav-rim\].*different=(\d+) native_draws=(\d+)", output)
            if not rim or any(int(diff) for diff, _ in rim) or not int(rim[-1][1]):
                raise RuntimeError(f"Native rim comparison failed ({len(rim)} pages)")
            print(f"Ravager rim matched {len(rim)} fresh guest pages over {rim[-1][1]} native draws", flush=True)
            print(f"Ravager centre matched all 64,000 stock pixels on {len(results)} flips", flush=True)
            return
        if not args.stock and "[wide]" not in output:
            raise RuntimeError("No wide frames")
        samples, scrolling, periods = [], [], []
        previous = None
        for at, elapsed, x, y, fight in (map(int, row) for row in FLIP.findall(output)):
            if case == "fight" and fight >= 2 or case == "town" and at >= 42_000_000 and not fight:
                samples.append(elapsed)
                periods.append((at-elapsed, at, previous is not None and previous != (x,y)))
                if previous and previous != (x,y):
                    scrolling.append(elapsed)
            previous = (x,y)
        label = "stock " if args.stock else "wide "
        if display:
            # Attribute each completed SDL presentation to the measured guest interval.
            present, moving = [], []
            j = 0
            for t, interval, wide in re.findall(r"\[rav-present\] at=(\d+) dt=(\d+) wide=(\d+)", output):
                t = int(t)
                while j < len(periods) and t > periods[j][1]:
                    j += 1
                if j == len(periods):
                    break
                if t < periods[j][0] or int(wide) != int(not args.stock):
                    continue
                present.append(int(interval))
                if periods[j][2]:
                    moving.append(int(interval))
            report(label + case + " SDL presents", present)
            if case == "town":
                report(label + "scrolling SDL presents", moving)
        report(label + case + " guest flips", samples)
        if case == "town":
            report(label + "scrolling guest flips", scrolling)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("player", "game", "save"):
        parser.add_argument(field, type=lambda text: Path(text).resolve())
    parser.add_argument("--build", type=lambda text: Path(text).resolve())
    parser.add_argument("--case", choices=("town","fight","centre"))
    parser.add_argument("--display", action="store_true", help="present a 1080p SDL software window")
    parser.add_argument("--stock", action="store_true", help="time DS_WIDE=0 through the same route")
    options = parser.parse_args()
    for route in ([options.case] if options.case else (["town","fight"] if options.stock else ["town","fight","centre"])):
        run(options, route)
