# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I12: comprehensions below parents that stay fallbacks (pending exit changed
in the finally suite). Compile only."""


def drive_parts(paths, separator, alternate):
    drives = [split(path.replace(alternate, separator).lower()) for path in paths]
    pieces = {piece for piece in paths if piece}
    lookup = {name: index for index, name in enumerate(paths) if name != separator}
    nested = [[part for part in group if part and part != separator] for group in drives]
    try:
        yield drives, pieces, lookup, nested
    finally:
        if separator:
            return


def keyword_parts(items):
    joined = [item.format(width=4) for item in items]
    try:
        yield joined
    finally:
        if consume(items):
            return
