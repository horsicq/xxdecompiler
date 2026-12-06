# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows, lock):
    for row in rows:
        with lock:
            if last(row):
                break
            load(row)
    return done()
