# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 fixture (for_break): original examples; compiled, never executed."""


def first_readable(names, read, fallback):
    data = None
    for name in names:
        try:
            data = read(name)
            break
        except OSError:
            pass
    if not data:
        data = fallback
    return data


def connect_any(addresses, connect):
    link = None
    for address in addresses:
        try:
            link = connect(address)
            link.verify()
            break
        except OSError:
            continue
    return link


def probe(paths, opener, note):
    for path in paths:
        try:
            handle = opener(path)
            note(path)
            return handle
        except FileNotFoundError:
            pass
        except PermissionError:
            continue
    raise LookupError(paths)
