#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --from <the old folder> --to <the other folder>

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).
A file the other folder has already is kept, and nothing in the old folder is changed. It exits with 1, saying
why, when a file can't be copied; the copy can be run again.
"""
import argparse
import os
import shutil
import sys

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal')
OWN_MAPS = ('areas/sl', 'areas/wotr')         # (the player's among the mod's own, which the other folder has)


def names(folder):
    try:
        return sorted(os.listdir(folder))
    except (FileNotFoundError, NotADirectoryError):
        return []


def theirs(old):
    """The player's files in the mod's folder OLD, as paths from it with forward slashes."""
    out = [name for name in names(old) if name == 'settings.json' or name.startswith('settings.json.bad')] + ['dos/RAVITEMS.GFF']
    def unreadable(error):                    # (os.walk passes over a folder it can't read)
        if not isinstance(error, FileNotFoundError):
            raise error
    for top in FOLDERS:
        for folder, dirs, files in os.walk(os.path.join(old, top), onerror=unreadable):
            dirs.sort()
            out += [os.path.relpath(os.path.join(folder, name), old).replace(os.sep, '/') for name in sorted(files)]
    out += [f'{top}/{name}' for top in OWN_MAPS for name in names(os.path.join(old, *top.split('/'))) if name.lower().endswith('.json')]
    return [rel for rel in out if os.path.isfile(os.path.join(old, *rel.split('/'))) and not rel.endswith(('.tmp', '.lock'))]


def carry(old, new):
    """Those files copied to the mod's folder NEW where it has none; how many. (Each whole or not at all.)"""
    copied = 0
    for rel in theirs(old):
        to = os.path.join(new, *rel.split('/'))
        if os.path.lexists(to):
            continue
        os.makedirs(os.path.dirname(to), exist_ok=True)
        try:
            shutil.copy2(os.path.join(old, *rel.split('/')), to + '.new')
            os.replace(to + '.new', to)
        except OSError:
            if os.path.exists(to + '.new'):
                os.remove(to + '.new')
            raise
        copied += 1
    return copied


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--from', dest='old', required=True)
    ap.add_argument('--to', dest='new', required=True)
    a = ap.parse_args(argv)
    try:
        os.makedirs(a.new, exist_ok=True)
        n = carry(a.old, a.new)
    except OSError as e:
        print(f'not copied: {e}', file=sys.stderr)
        return 1
    print(f'{n} files of the player\'s copied from {a.old} to {a.new}', file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
