# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows, lock):
    with lock:
        pass
    while rows:
        try:
            if skip(rows):
                continue
            return load(rows)
        except KeyError:
            break
    return None
