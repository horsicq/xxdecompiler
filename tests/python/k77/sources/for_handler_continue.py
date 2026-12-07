# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Every normal path of the loop body returns; the handler continues explicitly."""


def f(names, load):
    for name in names:
        try:
            return load(name)
        except OSError:
            continue
    return None
