# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def guarded_break(test, ready, effect):
    try:
        while test():
            if ready():
                break
            effect()
        else:
            effect()
    except ValueError:
        return 7
    return 3


def managed_loop(manager, test, effect):
    with manager:
        while test():
            effect()

