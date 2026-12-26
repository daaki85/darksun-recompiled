"""Folders that hold a whole copy of a game, and ones that don't: one list for the mod's Loader and Dark Sun Recompiled.

Obsidian Edition needs both games, and either program may be the one that looks for the other game (the Loader's
bothgames.whole, Recompiled's holds_copy in runtime/main.c). Both must give the same answer, so both are tested on
these cases. The same file is in both repositories: obsidian-edition/tests/ in darksun-obsidian-edition and tests/unit/
in darksun-recompiled. Change the two together."""
import os
import struct

PROGRAM, RESOURCES = "DSUN.EXE", "RESOURCE.GFF"
OBJECTS = {False: "SEGOBJEX.GFF", True: "OBJEX.GFF"}  # (Shattered Lands', Wake of the Ravager's)
GOG_SIZE = {False: 611408, True: 634416}  # (GOG's DSUN.EXE of each)


def archive() -> bytes:
    """A GFF archive with nothing in it: its header, some room, and its table of contents at the end."""
    table = struct.pack("<IIH", 8, 8, 0)
    return struct.pack("<4s6I", b"GFFI", 0x30000, 28, 128, len(table), 0, 1) + bytes(100) + table


def _names(change):
    """The three files, each with its name put through CHANGE."""
    return lambda files: {change(name): data for name, data in files.items()}


def _without(which):
    return lambda files: {name: data for name, data in files.items() if name != which(files)}


def _holding(which, change):
    """The file WHICH gives holds CHANGE(what it held): None for a folder of that name."""
    return lambda files: {name: change(data) if name == which(files) else data for name, data in files.items()}


def _program(files):
    return PROGRAM


def _resources(files):
    return RESOURCES


def _objects(files):
    return next(name for name in files if name not in (PROGRAM, RESOURCES))


# (what the folder is, how its files differ from GOG's, whether it counts as the game)
CASES = [
    ("GOG's", dict, True),
    ("Steam's or a disc's, with another version's program", _holding(_program, lambda data: b"MZ, another version"), True),
    ("names in small letters", _names(str.lower), True),
    ("names with a capital and small letters", _names(str.capitalize), True),
    ("names in mixed case, Objex.GFF", _names(lambda name: name.split(".")[0].capitalize() + "." + name.split(".")[1]), True),
    ("names in mixed case, oBJEX.gFF", _names(lambda name: name.title().swapcase()), True),
]
for _what, _which in (("the program", _program), ("the resources", _resources), ("the objects", _objects)):
    CASES += [
        (f"{_what} missing", _without(_which), False),
        (f"{_what} empty", _holding(_which, lambda data: b""), False),
        (f"a folder in place of {_what}", _holding(_which, lambda data: None), False),
    ]
    if _which is not _program:
        CASES += [
            (f"{_what} half copied", _holding(_which, lambda data: data[:len(data) // 2]), False),
            (f"{_what} all zeros", _holding(_which, lambda data: bytes(len(data))), False),
        ]


def lay(folder, sequel: bool, change) -> str:
    """Make FOLDER with the game's files (SEQUEL: Wake of the Ravager's), as CHANGE, one of the CASES', leaves them."""
    files = {PROGRAM: bytes(GOG_SIZE[sequel]), RESOURCES: archive(), OBJECTS[sequel]: archive()}
    os.makedirs(folder)
    for name, data in change(files).items():
        path = os.path.join(folder, name)
        if data is None:
            os.mkdir(path)
            continue
        with open(path, "wb") as f:
            f.write(data)
    return str(folder)
