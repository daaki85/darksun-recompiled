"""Check the packaged launcher's first build and Shattered Lands title card."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from run import differs


def main():
    launcher, game = (Path(arg).resolve() for arg in sys.argv[1:])
    reference = Path(__file__).parent / 'ref' / 'intro-title.png'
    with tempfile.TemporaryDirectory() as directory:
        # Run outside the checkout so only the extracted builder can supply the module.
        # The stock 320x200 frames (the wide view saves 1920x1080 ones), as tests/run.py.
        args = [launcher, '--headless', '--game', game]
        subprocess.run([*args, '--build-only'], cwd=directory, check=True)
        subprocess.run([*args, '--seconds', '35', '--shots', directory], cwd=directory,
                       env=dict(os.environ, DS_WIDE='0', DS_CLOCK='1000000000'), timeout=90, check=True)
        for frame in sorted(Path(directory).glob('shot_*.bmp')):
            if differs(frame, reference, 24) <= 0.05:
                print(f'Shattered Lands title screen matched at {frame.stem}')
                return
        sys.exit('Shattered Lands title screen missing from the first 35 seconds')


if __name__ == '__main__':
    main()
