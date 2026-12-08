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


def run(args, case, walk_seconds=61):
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
            # Walking at the keyboard moves the lead actor. The alternating
            # mouse clicks also exercise scrolling independently of its position.
            sequence = [(42+i/2, f"key={('Right','Left')[(i//24)%2]}/160") for i in range(2 * walk_seconds)]
            sequence += [(43+5*i, f"click=130,{(20,170)[i%2]}") for i in range(walk_seconds // 5)]
            actions += "".join(f" {t:g}:{action}" for t,action in sorted(sequence))
        else:
            actions += "".join(f" {t}:key=TAB {t+1}:key=RET" for t in range(116,148,2))
        seconds = 150 if case == "fight" else 44 + walk_seconds
        log = root / "output"
        env = dict(os.environ, DS_WIDE="0" if args.stock else "1", DS_WIDE_STATS="1", SDL_AUDIODRIVER="dummy", DS_QUIET="1")
        if case == "fight" and args.display:
            # The stock game's Computer Control buttons let the enemy and party act.
            # Absolute-time inputs after combat starts could instead reopen a menu.
            env["DS_RAV_BATTLE_INPUT"] = ("2:key=C 5:click=47,53 7:click=98,53 "
                "9:click=47,112 11:click=98,112 13:key=ESC "
                + " ".join(f"{t}:key=Q {t+1}:key=E" for t in range(25,100,5)))
            seconds = 210
        if case == "centre":
            # The glide shows the map short of the game's camera for a moment after each step.
            env.update(DS_WIDE_CHECK_CENTRE="1", DS_WIDE_CHECK_RIM="1", DS_WIDE_GLIDE="0")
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
            results = re.findall(r"\[rav-centre\] source=(\d+) world=(\d+) ui=(\d+) different=(\d+)", output)
            invalid = [r for r in results if int(r[0]) or not int(r[1]) or int(r[3])]
            errors = re.findall(r"\[rav-centre-error\][^\n]*", output)
            if not results or invalid or errors:
                raise RuntimeError(f"Centre comparison failed across {len(results)} complete flips: "
                                   f"{invalid[:3]} {errors[:3]}")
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
        if display:
            frames = {}
            for at, dt, x, y, fight, seq, lx, ly in re.findall(
                FLIP.pattern + r" seq=(\d+) leader=(-?\d+),(-?\d+)", output
            ):
                active = int(fight) >= 2 if case == "fight" else int(at) >= 42_000_000 and not int(fight)
                if active:
                    frames[int(seq)] = ((x,y),(lx,ly))
            starts = {int(seq): (int(kind), int(t)) for seq, kind, t in
                      re.findall(r"\[rav-update\] seq=(\d+) kind=(\d+) begin=(\d+)", output)}
            work = {1: [], 2: [], 3: []}
            walking_work, scroll_work = [], []
            previous_frame = None
            first_present = []
            walking_present = []
            scrolling_present = []
            for at, wide, seq in re.findall(r"\[rav-present\] at=(\d+) dt=\d+ wide=(\d+) seq=(\d+)", output):
                seq = int(seq)
                if seq not in frames or int(wide) != int(not args.stock):
                    previous_frame = None
                    continue
                if previous_frame and seq == previous_frame[0]:
                    continue
                if previous_frame:
                    prior, prev_time = previous_frame
                    elapsed = int(at)-prev_time
                    first_present.append(elapsed)
                    if seq in starts:
                        kind, begin = starts[seq]
                        latency = int(at)-begin
                        work[kind].append(latency)
                        if kind == 1 and frames[seq][1] != frames[prior][1]:
                            walking_work.append(latency)
                        if kind in (1,3) and frames[seq][0] != frames[prior][0]:
                            scroll_work.append(latency)
                    if frames[seq][1] != frames[prior][1]:
                        walking_present.append(elapsed)
                    if frames[seq][0] != frames[prior][0]:
                        scrolling_present.append(elapsed)
                previous_frame = seq,int(at)
            if case == "fight":
                all_combat = work[1] + work[2] + work[3]
                report(label + "fight all updates through first present", all_combat)
                if len(all_combat) < 32:
                    raise RuntimeError(f"Only {len(all_combat)} distinct combat updates")
            for kind, name in ((1,"party update"), (2,"standalone redraw"), (3,"camera update")):
                if work[kind]:
                    report(label + case + " " + name + " through first present", work[kind])
            if walking_work:
                report(label + "walking party update through first present", walking_work)
            if scroll_work:
                report(label + "scrolling update through first present", scroll_work)
            report(label + case + " distinct frames presented", first_present)
            if case == "town":
                report(label + "walking distinct frames presented", walking_present)
                report(label + "scrolling distinct frames presented", scrolling_present)
        report(label + case + " guest flips", samples)
        if case == "town":
            report(label + "scrolling guest flips", scrolling)
            if display:
                return walking_work


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("player", "game", "save"):
        parser.add_argument(field, type=lambda text: Path(text).resolve())
    parser.add_argument("--build", type=lambda text: Path(text).resolve())
    parser.add_argument("--case", choices=("town","fight","centre"))
    parser.add_argument("--display", action="store_true", help="present a 1080p SDL software window")
    parser.add_argument("--stock", action="store_true", help="time DS_WIDE=0 through the same route")
    parser.add_argument("--min-walking-updates", type=int, default=0,
                        help="start with a ten-minute town walk, then repeat the saved route if coverage is short")
    options = parser.parse_args()
    if options.min_walking_updates and not (options.display and options.case == "town"):
        parser.error("--min-walking-updates needs --display --case town")
    for route in ([options.case] if options.case else (["town","fight"] if options.stock else ["town","fight","centre"])):
        if not options.min_walking_updates:
            run(options, route)
            continue
        samples = run(options, route, walk_seconds=600)
        # A timed click may leave the party against scenery. If that run
        # stalls, start again from the saved street. Keep every latency and
        # decide whether to continue using only the number of movements.
        for repeat in range(10):
            if len(samples) >= options.min_walking_updates:
                break
            samples.extend(run(options, route))
        if len(samples) < options.min_walking_updates:
            raise RuntimeError(f"Only {len(samples)} distinct walking updates")
        report("full route walking updates through first present", samples)
