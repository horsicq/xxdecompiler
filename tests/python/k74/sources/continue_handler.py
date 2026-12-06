# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows):
    for row in rows:
        try:
            load(row)
        except KeyError:
            if skip(row):
                continue
            note(row)
        tail(row)
    return done()
