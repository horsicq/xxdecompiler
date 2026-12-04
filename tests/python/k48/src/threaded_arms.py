# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K48: nested tests threaded past the end jump of their if arm."""


def report(owner, error, message, log):
    if isinstance(error, OSError):
        if owner.debug():
            log("%r: %s", owner, message)
    else:
        owner.handle({"message": message})
    owner.close(error)


def walk(items, flag, other, run):
    for item in items:
        if item:
            if flag:
                run(1)
            elif other:
                run(2)
        else:
            run(3)
        run(4)
