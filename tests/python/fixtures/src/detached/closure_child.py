# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# A closure child is verified when its enclosing function is structured (make
# is detached and add is recovered inside it). A closure that captures a local
# of a body that fell back is refused and kept as a fallback, because that
# binding cannot be reproduced detached (broken falls back, so bump is opaque).
try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    pass


def make(step):
    total = step

    def add(n):
        nonlocal total
        total += n
        return total

    return add


def broken(seed):
    try:
        import _also_missing_backend
    except ImportError:
        pass
    else:
        pass
    count = seed

    def bump(n):
        nonlocal count
        count += n
        return count

    return bump
