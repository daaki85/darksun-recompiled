"""Time Shattered Lands' page redraws on the regression suite's opening walk."""
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import sys
import tempfile


def walk(player, game):
    route = ("20:key=ESC 24:key=ESC 28:key=ESC 32:key=ESC 41:click=160,76 "
             "90:click=160,40 100:click=160,160 115:click=160,170 130:click=170,150")
    for enabled in ("0", "1"):
        with tempfile.TemporaryDirectory() as tmp:
            capture = Path(tmp, "trace")
            # A new game writes its working GFF files. Give both runs the same starting files.
            working_game = Path(tmp, "game")
            shutil.copytree(game, working_game)
            with capture.open("w") as out:
                result = subprocess.run([player, "--headless", "--game", str(working_game), "--seconds", "150",
                                "--input", route], env=dict(os.environ, DS_WIDE=enabled,
                                DS_WIDE_STATS="1", DS_CLOCK="1000000000", DS_QUIET="1", SDL_AUDIODRIVER="dummy"),
                               stdout=out, stderr=out, timeout=240)
            trace = capture.read_text(errors="replace")
            if sys.platform == "win32":
                trace += (Path(player).resolve().parent / "dsun.log").read_text(errors="replace")
            if result.returncode:
                raise SystemExit(f"Game exited with {result.returncode}\n" + trace[-3000:])
        # The interval ending at flip N includes the speculative draw at N-1.
        # The first flip after a screen change has no interval sample.
        if enabled == "1":
            previous = None
            pairs = []
            for line in trace.splitlines():
                interval = re.search(r"interval_us=(\d+)", line)
                draw = re.search(r"pages=\d+ us=(\d+) ok", line)
                if interval and previous is not None:
                    pairs.append((int(interval[1]), previous))
                    previous = None
                if draw:
                    previous = int(draw[1])
            if pairs:
                slow = sorted(pairs)[-max(1, (len(pairs)+19)//20):]
                print("Slowest 5% of wide flip intervals (interval ms / preceding guest redraw ms):",
                      [(round(total/1000, 2), round(cost/1000, 2)) for total, cost in slow])
        metrics = {"interval between map flips": r"interval_us=(\d+)"}
        if enabled == "1":
            metrics.update({"page fills": r"pages=[2-9] us=(\d+) ok",
                            "one-page refresh": r"pages=1 us=(\d+) ok",
                            "1080p CPU composition": r"\[wide-present\] us=(\d+)"})
        for name, pattern in metrics.items():
            samples = sorted(int(v) / 1000 for v in re.findall(pattern, trace))
            if not samples and name == "one-page refresh":
                # Pages with figures in them are redrawn with them, and the
                # opening walk always has figures in the outer map.
                print(f"SL walk DS_WIDE={enabled}, {name}: none (figures redraw their pages)")
                continue
            if not samples:
                raise SystemExit(f"No samples for {name}")
            line = (f"SL walk DS_WIDE={enabled}, {name}, {len(samples)} samples. "
                    f"Median {statistics.median(samples):.2f} ms, "
                    f"p95 {samples[(95 * len(samples) - 1) // 100]:.2f} ms.")
            print(line)
            if os.environ.get("GITHUB_ACTIONS"):
                print("::notice title=Shattered Lands walk::" + line)
            if os.environ.get("GITHUB_STEP_SUMMARY"):
                with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
                    print("-", line, file=summary)


if __name__ == "__main__":
    walk(*sys.argv[1:])
