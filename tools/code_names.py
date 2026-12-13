"""The overlay modules' segment names, read from runtime/code_names.h.

The C header is the one place that holds them: the lifter and the image builder take DS_CODE_LO,
DS_CODE_N and DS_CODE_TOP from it, so the tools and the runtime cannot differ (the release's builder
ships the header beside tools/, stage_release_builder.sh).
"""
import os
import re

HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'runtime', 'code_names.h')


def read(path=HEADER):
    """{'DS_CODE_LO': 0xF010, ...}: the header's hexadecimal DS_CODE_ numbers."""
    with open(path, encoding='ascii') as f:
        return {name: int(value, 16)
                for name, value in re.findall(r'^#define (DS_CODE_\w+)\s+(0x[0-9A-Fa-f]+)u\s', f.read(), re.M)}


_names = read()
CODE_LO, CODE_N, CODE_TOP = _names['DS_CODE_LO'], _names['DS_CODE_N'], _names['DS_CODE_TOP']
