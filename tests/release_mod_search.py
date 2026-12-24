"""Start the release picker from an unrelated working directory and observe which Loader runs."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def install_loader(root):
    package = root / 'dsloader'
    package.mkdir(parents=True)
    (package / '__main__.py').write_text(
        "import json, sys\nfrom pathlib import Path\n"
        "Path('called.json').write_text(json.dumps(sys.argv[1:]))\n"
    )


def check(launcher, layout):
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        program = base / 'Café' / 'recompiled' / launcher.name           # (a letter outside ASCII: recompiled #346)
        program.parent.mkdir(parents=True)
        shutil.copy2(launcher, program)
        if os.name == 'nt':
            shutil.copy2(launcher.with_name('SDL2.dll'), program.parent)
        cwd = base / 'shortcut working folder'
        cwd.mkdir()
        slash = layout == 'last backslash'       # (dsun.ini's folder written with a separator at its end)
        game = base / 'Dark Sun' if slash else program.parent / 'game' / 'ds1'
        game.mkdir(parents=True)
        # Only the size is used to recognise the install before the Loader handoff.
        with (game / 'DSUN.EXE').open('wb') as fixture:
            fixture.truncate(611408)

        locations = {
            'beside': program.parent / 'obsidian-edition',
            'enclosing': program.parent.parent,
            'sibling': program.parent.parent / 'obsidian-edition',
            'remembered': base / 'custom mod location',
            'last backslash': program.parent / 'obsidian-edition',
        }
        root = locations[layout]
        install_loader(root)
        if layout == 'remembered':
            install_loader(locations['beside'])  # remembered location must take precedence
            program.with_name('dsun.ini').write_text(f'mod={root}\n')

        if slash:
            program.with_name('dsun.ini').write_text(f'ds1={game}{os.sep}\n')

        # With no usable video driver the picker takes its highlighted (first Obsidian) button.
        env = dict(os.environ, SDL_VIDEODRIVER='missing-test-driver', DISPLAY=':0')
        result = subprocess.run([program], cwd=cwd, env=env, capture_output=True, timeout=30)
        marker = root / 'called.json'
        if result.returncode or not marker.is_file():
            raise AssertionError(f'{layout}: the picker did not start the expected Loader in {root}')
        args = json.loads(marker.read_text())
        assert len(args) == 5, args
        command, game_option, game_path, program_option, program_path = args
        assert (command, game_option, program_option) == ('launch', '--game-dir', '--recompiled'), args
        assert game.samefile(game_path) and program.samefile(program_path), args
        print(f'{layout}: picker started the expected Loader')


if __name__ == '__main__':
    launcher = Path(sys.argv[1]).resolve()
    for layout in ('beside', 'enclosing', 'sibling', 'remembered', 'last backslash'):
        check(launcher, layout)
