"""Time Shattered Lands' page redraws on the regression suite's opening walk."""
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile


def walk(player, game):
    route = ("20:key=ESC 24:key=ESC 28:key=ESC 32:key=ESC 41:click=160,76 "
             "90:click=160,40 100:click=160,160 115:click=160,170 130:click=170,150")
    with tempfile.TemporaryDirectory() as tmp:
        capture = Path(tmp, "trace")
        with capture.open("w") as out:
            subprocess.run([player, "--headless", "--game", game, "--seconds", "150",
                            "--input", route], env=dict(os.environ, DS_WIDE="1",
                            DS_WIDE_STATS="1", SDL_AUDIODRIVER="dummy"),
                           stdout=out, stderr=out, check=True, timeout=240)
        trace = capture.read_text(errors="replace")
        if sys.platform == "win32":
            trace += Path("dsun.log").read_text(errors="replace")
    for count in (4, 0):
        samples = sorted(int(v) / 1000 for v in
                         re.findall(rf"pages={count} us=(\d+) ok", trace))
        if not samples:
            raise SystemExit(f"No successful {count}-page samples")
        line = (f"SL walk, {count} new pages, {len(samples)} flips. "
                f"Redraw median {statistics.median(samples):.2f} ms, "
                f"p95 {samples[(95 * len(samples) - 1) // 100]:.2f} ms.")
        print(line)
        if os.environ.get("GITHUB_STEP_SUMMARY"):
            with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
                print("-", line, file=summary)


if __name__ == "__main__":
    walk(*sys.argv[1:])
